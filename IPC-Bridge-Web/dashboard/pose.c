/* Jetson-only adapter to the existing STM32 observer. No HAL, UART or magnetometer. */
#include "attitude_estimator.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
    AttitudeEstimator observer;
    unsigned goal_ms, still_ms, block_ms, samples;
    float first[3], mean[3], integrated_dps_ms[3];
    int locked;
} Pose;

Pose *pose_create(unsigned goal_ms)
{
    Pose *p = calloc(1, sizeof(*p));
    if (p) p->goal_ms = goal_ms;
    return p;
}

void pose_destroy(Pose *p) { free(p); }

static void restart_timer(Pose *p)
{
    p->samples = p->still_ms = p->block_ms = 0;
    for (int i = 0; i < 3; ++i) p->integrated_dps_ms[i] = 0;
}

static float norm2(const float v[3])
{
    return v[0]*v[0] + v[1]*v[1] + v[2]*v[2];
}

/* Heuristic for a quiet bench. It cannot distinguish all slow rotation from bias. */
static void observe_stillness(Pose *p, const float a[3], const float g[3], unsigned dt)
{
    float deviation[3];
    if (!p->samples) dt = 0;  /* No credit for time preceding the first sample. */
    for (int i = 0; i < 3; ++i) {
        if (!p->samples) p->first[i] = a[i];
        deviation[i] = a[i] - p->first[i];
        p->integrated_dps_ms[i] += g[i] * dt;
    }
    p->block_ms += dt;
    float limit = 0.12f * p->block_ms;
    if (norm2(a) < 0.94f*0.94f || norm2(a) > 1.06f*1.06f ||
        norm2(g) > 1.5f*1.5f || norm2(deviation) > 0.035f*0.035f ||
        (p->block_ms >= 1000 && norm2(p->integrated_dps_ms) > limit*limit)) {
        restart_timer(p);
        return;
    }
    if (p->block_ms >= 1000) {
        p->block_ms = 0;
        for (int i = 0; i < 3; ++i) p->integrated_dps_ms[i] = 0;
    }
    ++p->samples;
    p->still_ms += dt;
    for (int i = 0; i < 3; ++i) p->mean[i] += (a[i]-p->mean[i]) / p->samples;
    if (!p->observer.initialized && p->still_ms >= 1000)
        Attitude_Init(&p->observer, p->mean);
    if (p->observer.initialized && p->still_ms >= p->goal_ms) {
        p->observer.reference = p->observer.q;
        p->still_ms = p->goal_ms;
        p->locked = 1;  /* Never silently re-zero on the next stationary hold. */
    }
}

/* dt=0 starts a new segment. Return 0 waiting, 1 provisional, 2 locked. */
int pose_step(Pose *p, unsigned dt, const int32_t axes[6], float rpy[3], unsigned *quiet, float orientation[8])
{
    float a[3], g[3], rad[3], absolute[3];
    for (int i = 0; i < 3; ++i) {
        a[i] = axes[i] * 0.001f;
        g[i] = axes[i+3] * 0.001f;  /* MCU startup bias already removed */
        rad[i] = g[i] * 0.01745329252f;
    }
    if (dt < 2 || dt > 20 || (p->observer.initialized &&
        !Attitude_Update(&p->observer, a, rad, NULL, dt * 0.001f))) {
        Attitude_Reset(&p->observer);
        p->locked = 0;
        restart_timer(p);
    }
    if (!p->locked) observe_stillness(p, a, g, dt);
    *quiet = p->still_ms;
    if (!p->observer.initialized) return 0;
    Attitude_GetEuler(&p->observer, absolute, rpy);
    /* Preserve gravity alignment through a relative zero, including inverted starts. */
    const AttitudeQuat q = p->observer.q, ref = p->observer.reference;
    orientation[0] = q.w; orientation[1] = q.x; orientation[2] = q.y; orientation[3] = q.z;
    orientation[4] = ref.w; orientation[5] = ref.x;
    orientation[6] = ref.y; orientation[7] = ref.z;
    return p->locked ? 2 : 1;
}
