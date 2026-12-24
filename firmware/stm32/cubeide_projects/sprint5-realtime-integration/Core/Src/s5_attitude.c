#include "s5_attitude.h"
#define DEG2RAD 0.017453292519943295f
void S5Fusion_Init(S5Fusion *f) {
    *f=(S5Fusion){0};
    Attitude_Reset(&f->filter);
    f->out.eskf_valid=0;
}
/* Lost motion invalidates the relative reference. Reacquire only when still;
 * epoch tells consumers that a new relative zero has been established. */
void S5Fusion_Invalidate(S5Fusion *f) {
    Attitude_Reset(&f->filter);
    f->out.eskf_valid=0;
    SensorCal_WindowReset(&f->initial);
    f->stable_mag=0; f->have_prev=0;
    f->out.valid=f->out.accel_used=f->out.mag_used=f->out.mag_reference=0;
}
void S5Fusion_Push(S5Fusion *f, const S5Sample *s) {
    uint32_t dt=s->ms-f->prev_ms;
    if (f->have_prev && ((uint32_t)(s->seq-f->prev_seq)!=1U || dt<2U || dt>30U)) {
        f->out.gaps++;
        S5Fusion_Invalidate(f);
    }
    f->out.seq=s->seq; f->out.ms=s->ms;
    f->out.mag_valid=s->mag_valid;
    for(int i=0;i<3;i++) f->out.mag[i]=s->mag[i];
    f->out.valid=f->out.accel_used=f->out.mag_used=0;
    if (s->clipped) { f->out.clips++; S5Fusion_Invalidate(f); return; }
    const uint8_t previous=f->have_prev;
    f->prev_ms=s->ms; f->prev_seq=s->seq; f->have_prev=1;
    const float *m=s->mag_valid?s->mag:0;
    if (!f->filter.initialized) {
        if (!previous) return;
        (void)SensorCal_Push(&f->initial,s->accel,s->gyro,-1,1);
        if (f->initial.n>=50U && Attitude_Init(&f->filter,f->initial.a_mean)) {
            if (m) (void)Attitude_SetMagReference(&f->filter,m);
            f->out.epoch++; f->out.valid=1;
            Eskf_Init(&f->e,&f->filter);
            f->out.eskf_valid=1;
        }
    } else {
        float an=0,gn=0,w[3];
        for (int i=0;i<3;i++) { an+=s->accel[i]*s->accel[i]; gn+=s->gyro[i]*s->gyro[i]; w[i]=s->gyro[i]*DEG2RAD; }
        if (an>=0.95f*0.95f && an<=1.05f*1.05f && gn<1.0f) { if (f->stable_mag<50U) f->stable_mag++; }
        else f->stable_mag=0;
        if (!f->filter.mag_reference && f->stable_mag>=50U && m) (void)Attitude_SetMagReference(&f->filter,m);
        if (!Attitude_Update(&f->filter,s->accel,w,m,(float)dt*0.001f)) {
            f->out.math_errors++; S5Fusion_Invalidate(f); return;
        }
        if (f->out.eskf_valid && !Eskf_Step(&f->e,s->accel,w,m,dt*0.001f,
                f->stable_mag>=50U && !f->e.pose.mag_reference)) {
            f->out.eskf_errors++; f->out.eskf_valid=0;
        }
        f->out.valid=1; f->out.accel_used=f->filter.accel_used; f->out.mag_used=f->filter.mag_used;
    }
    if (f->out.eskf_valid) {
        float absolute[3];
        Attitude_GetEuler(&f->e.pose,absolute,f->out.eskf_rpy);
        for(int i=0;i<3;i++) f->out.bias_dps[i]=f->e.bias[i]/DEG2RAD;
        f->out.ea=f->e.pose.accel_used; f->out.em=f->e.pose.mag_used;
        for(int i=0;i<2;i++) f->out.rejected[i]=f->e.rejected[i];
    }
    f->out.mag_reference=f->filter.mag_reference;
    if (f->out.valid) { float absolute[3]; Attitude_GetEuler(&f->filter,absolute,f->out.rpy); }
}
