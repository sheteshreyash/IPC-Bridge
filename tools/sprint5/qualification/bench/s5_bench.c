/* Bench only. One spi0.1 device. Never load alongside telem0_driver.
 * Write 1 to inject for a bounded ~12 s service pause, 2 to hold
 * one pending work item for 1 s. No transaction is issued for stale work.
 */
#include <linux/module.h>
#include <linux/jiffies.h>
#include <linux/spi/spi.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/kfifo.h>
#include <linux/wait.h>
#include <linux/poll.h>
#include <linux/workqueue.h>
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>

#include "../../../../shared/telem0_protocol.h"

#define DEVICE_NAME "telem0"
#define FIFO_PACKET_CAPACITY 64

struct telem0_dev
{
    struct spi_device *spi;
    struct miscdevice miscdev;

    struct mutex lock;
    struct kfifo fifo;
    wait_queue_head_t readq;

    struct delayed_work irq_work;
    bool delayed;
    unsigned long resume;
    telem0_packet_t *rx;
    u8 *tx;

    struct gpio_desc *ready_gpiod;
    int irq;
};

static bool telem0_fifo_ready(struct telem0_dev *dev)
{
    return kfifo_len(&dev->fifo) >= sizeof(telem0_packet_t);
}

/* Only the IRQ handler changes resume. The worker consumes delayed. */
static int inject;
module_param(inject, int, 0600);
static atomic_t edges = ATOMIC_INIT(0), skipped = ATOMIC_INIT(0);
static atomic_t merged = ATOMIC_INIT(0), discarded = ATOMIC_INIT(0);
static atomic_t calls = ATOMIC_INIT(0), failed = ATOMIC_INIT(0);
static atomic_t bad = ATOMIC_INIT(0), full = ATOMIC_INIT(0);
static atomic_t queued = ATOMIC_INIT(0);

static int stats_get(char *buffer, const struct kernel_param *kp)
{
    return scnprintf(buffer, PAGE_SIZE,
        "edges=%d paused=%d coalesced=%d stale_work=%d calls=%d failed=%d bad=%d full=%d queued=%d\n",
        atomic_read(&edges), atomic_read(&skipped), atomic_read(&merged),
        atomic_read(&discarded), atomic_read(&calls), atomic_read(&failed),
        atomic_read(&bad), atomic_read(&full), atomic_read(&queued));
}
static const struct kernel_param_ops stats_ops = { .get = stats_get };
module_param_cb(stats, &stats_ops, NULL, 0444);

static irqreturn_t telem0_irq_handler(int irq, void *dev_id)
{
    struct telem0_dev *dev = dev_id;
    int request = xchg(&inject, 0);
    atomic_inc(&edges);
    if (request == 1)
        dev->resume = jiffies + msecs_to_jiffies(12000);
    if (time_before(jiffies, dev->resume)) {
        atomic_inc(&skipped);
        return IRQ_HANDLED;
    }
    if (request == 2)
        WRITE_ONCE(dev->delayed, true);
    if (!schedule_delayed_work(&dev->irq_work,
             request == 2 ? msecs_to_jiffies(1000) : 0))
        atomic_inc(&merged);
    return IRQ_HANDLED;
}

static void telem0_spi_work(struct work_struct *work)
{
    struct telem0_dev *dev = container_of(to_delayed_work(work), struct telem0_dev, irq_work);
    telem0_packet_t pkt;

    struct spi_message msg;
    struct spi_transfer xfer = {
        .tx_buf = dev->tx,
        .rx_buf = dev->rx,
        .len = sizeof(pkt),
    };
    int ret;

    if (READ_ONCE(dev->delayed)) {
        WRITE_ONCE(dev->delayed, false);
        atomic_inc(&discarded);
        return;
    }
    atomic_inc(&calls);
    memset(dev->rx, 0, sizeof(pkt));

    spi_message_init(&msg);
    spi_message_add_tail(&xfer, &msg);

    ret = spi_sync(dev->spi, &msg);
    if (ret || msg.actual_length != sizeof(pkt))
    {
        atomic_inc(&failed);
        dev_err(&dev->spi->dev, "spi_sync failed: %d\n", ret);
        return;
    }

    pkt = *dev->rx;
    if (pkt.magic != TELEM0_PACKET_MAGIC)
    {
        atomic_inc(&bad);
        dev_warn_ratelimited(&dev->spi->dev,
                 "invalid packet magic: 0x%08x\n",
                 pkt.magic);
        return;
    }

    mutex_lock(&dev->lock);

    if (kfifo_avail(&dev->fifo) >= sizeof(pkt))
    {
        kfifo_in(&dev->fifo, &pkt, sizeof(pkt));
        mutex_unlock(&dev->lock);
        atomic_inc(&queued);
        wake_up_interruptible(&dev->readq);
        return;
    }

    mutex_unlock(&dev->lock);
    atomic_inc(&full);
    dev_warn_ratelimited(&dev->spi->dev, "fifo full, dropping packet\n");
}

static int telem0_open(struct inode *inode, struct file *file)
{
    struct telem0_dev *dev = container_of(file->private_data,
                                          struct telem0_dev,
                                          miscdev);
    file->private_data = dev;
    return 0;
}

static ssize_t telem0_read(struct file *file,
                           char __user *buf,
                           size_t len,
                           loff_t *ppos)
{
    struct telem0_dev *dev = file->private_data;
    telem0_packet_t pkt;
    int ret;

    if (len < sizeof(pkt))
        return -EINVAL;

    if (wait_event_interruptible(dev->readq, telem0_fifo_ready(dev)))
        return -ERESTARTSYS;

    mutex_lock(&dev->lock);

    if (!telem0_fifo_ready(dev))
    {
        mutex_unlock(&dev->lock);
        return -EAGAIN;
    }

    ret = kfifo_out(&dev->fifo, &pkt, sizeof(pkt));

    mutex_unlock(&dev->lock);

    if (ret != sizeof(pkt))
        return -EIO;

    if (copy_to_user(buf, &pkt, sizeof(pkt)))
        return -EFAULT;

    return sizeof(pkt);
}

static unsigned int telem0_poll(struct file *file, poll_table *wait)
{
    struct telem0_dev *dev = file->private_data;
    unsigned int mask = 0;

    poll_wait(file, &dev->readq, wait);

    if (telem0_fifo_ready(dev))
        mask |= POLLIN | POLLRDNORM;

    return mask;
}

static const struct file_operations telem0_fops = {
    .owner = THIS_MODULE,
    .open = telem0_open,
    .read = telem0_read,
    .poll = telem0_poll,
    .llseek = no_llseek,
};

static int telem0_probe(struct spi_device *spi)
{
    struct telem0_dev *dev;
    int ret;

    dev = devm_kzalloc(&spi->dev, sizeof(*dev), GFP_KERNEL);
    if (!dev)
        return -ENOMEM;

    if (strcmp(dev_name(&spi->dev), "spi0.1"))
        return -ENODEV;
    dev->rx = devm_kzalloc(&spi->dev, sizeof(*dev->rx), GFP_KERNEL);
    dev->tx = devm_kzalloc(&spi->dev, sizeof(*dev->rx), GFP_KERNEL);
    if (!dev->rx || !dev->tx)
        return -ENOMEM;
    dev->resume = jiffies;
    dev->spi = spi;
    mutex_init(&dev->lock);
    init_waitqueue_head(&dev->readq);
    INIT_DELAYED_WORK(&dev->irq_work, telem0_spi_work);

    ret = kfifo_alloc(&dev->fifo,
                      FIFO_PACKET_CAPACITY * sizeof(telem0_packet_t),
                      GFP_KERNEL);
    if (ret)
        return ret;

    dev->miscdev.minor = MISC_DYNAMIC_MINOR;
    dev->miscdev.name = DEVICE_NAME;
    dev->miscdev.fops = &telem0_fops;

    spi_set_drvdata(spi, dev);

    dev->ready_gpiod = devm_gpiod_get_optional(&spi->dev, "ready", GPIOD_IN);
    if (IS_ERR(dev->ready_gpiod))
    {
        ret = PTR_ERR(dev->ready_gpiod);
        goto err_misc;
    }

    if (dev->ready_gpiod)
    {
        dev->irq = gpiod_to_irq(dev->ready_gpiod);
        if (dev->irq < 0)
        {
            ret = dev->irq;
            goto err_misc;
        }

        ret = devm_request_irq(&spi->dev,
                               dev->irq,
                               telem0_irq_handler,
                               IRQF_TRIGGER_RISING,
                               DEVICE_NAME,
                               dev);
        if (ret)
            goto err_misc;
    }
    else {
        ret = -ENODEV;
        goto err_misc;
    }

    ret = misc_register(&dev->miscdev);
    if (ret) {
        devm_free_irq(&spi->dev, dev->irq, dev);
        cancel_delayed_work_sync(&dev->irq_work);
        goto err_misc;
    }

    dev_info(&spi->dev, "telem0 probed successfully\n");
    return 0;

err_misc:
    kfifo_free(&dev->fifo);
    return ret;
}

static int telem0_remove(struct spi_device *spi)
{
    struct telem0_dev *dev = spi_get_drvdata(spi);

    devm_free_irq(&spi->dev, dev->irq, dev);
    cancel_delayed_work_sync(&dev->irq_work);
    misc_deregister(&dev->miscdev);
    kfifo_free(&dev->fifo);

    dev_info(&spi->dev, "telem0 removed\n");
    return 0;
}

static const struct of_device_id telem0_of_match[] = {
    {.compatible = "ipc-bridge,telem0"},
    {}};
MODULE_DEVICE_TABLE(of, telem0_of_match);

static struct spi_driver telem0_driver = {
    .driver = {
        .name = "telem0",
        .of_match_table = telem0_of_match,
    },
    .probe = telem0_probe,
    .remove = telem0_remove,
};

module_spi_driver(telem0_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Shreyash");
MODULE_DESCRIPTION("Sprint 5 bench-only CS1 fault injection");
