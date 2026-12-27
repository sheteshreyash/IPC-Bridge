#ifndef S5_REAL_H
#define S5_REAL_H
#include <stdint.h>
#include <math.h>
enum { S5_BYTES=36 };
typedef struct {
    uint32_t source, ms;
    int32_t mg[3], mdps[3];
} S5Measurement;

/* Values follow the same rounding as the UART. Ties go away from zero. */
static inline int S5_Convert(S5Measurement *m, uint32_t source, uint32_t ms,
                             const float a[3], const float g[3])
{
    m->source=source;
    m->ms=ms;
    for (unsigned i=0;i<3;i++) {
        if (!isfinite(a[i]) || !isfinite(g[i]) ||
            fabsf(a[i])>2.0f || fabsf(g[i])>550.0f) return 0;
        m->mg[i]=(int32_t)(a[i]*1000.0f+(a[i]>=0?0.5f:-0.5f));
        m->mdps[i]=(int32_t)(g[i]*1000.0f+(g[i]>=0?0.5f:-0.5f));
    }
    return 1;
}

static inline void S5_Real(uint8_t out[S5_BYTES], uint32_t seq, const S5Measurement *m)
{
    const uint32_t w[]={0x54454c4dU,seq,m->ms*1000U,
        (uint32_t)m->mg[0],(uint32_t)m->mg[1],(uint32_t)m->mg[2],
        (uint32_t)m->mdps[0],(uint32_t)m->mdps[1],(uint32_t)m->mdps[2]};
    _Static_assert(sizeof w==S5_BYTES,"36-byte ABI");
    for (unsigned i=0;i<9;i++)
        for (unsigned j=0;j<4;j++) out[4*i+j]=(uint8_t)(w[i]>>(8*j));
}
#endif
