#include "s5_attitude.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void near(float a,float b,float tol) { assert(fabsf(a-b)<tol); }
static void advance(S5Fusion *f,S5Sample *s) { s->seq++; s->ms+=10; S5Fusion_Push(f,s); }
static void settle(S5Fusion *f,S5Sample *s) { for(int i=0;i<52;i++) advance(f,s); assert(f->out.valid); }
int main(void) {
    S5Fusion f; S5Fusion_Init(&f);
    S5Sample s={.seq=UINT32_MAX-20U,.ms=UINT32_MAX-200U,.accel={0,0,-1},.mag={40,0,10},.mag_valid=1};
    settle(&f,&s); assert(f.out.epoch==1 && f.out.gaps==0 && f.out.mag_reference);
    for(int i=0;i<3;i++) near(f.out.rpy[i],0,0.05f);
    /* Rotation about local sensor Z; turn mag off to isolate gyro integration. */
    s.mag_valid=0; s.gyro[2]=90;
    for(int i=0;i<100;i++) advance(&f,&s);
    near(f.out.rpy[2],90,0.1f); assert(f.out.valid && !f.out.mag_used);
    /* Missing queue sequence invalidates reference, no silent integration. */
    s.seq++; advance(&f,&s); assert(!f.out.valid && f.out.gaps==1);
    s.gyro[2]=0; settle(&f,&s); assert(f.out.epoch==2);
    for(int i=0;i<3;i++) near(f.out.rpy[i],0,0.05f);
    /* Timing gap, clipping, timeout invalidation. */
    s.ms+=40; advance(&f,&s); assert(!f.out.valid && f.out.gaps==2);
    settle(&f,&s); assert(f.out.epoch==3);
    s.clipped=1; advance(&f,&s); assert(!f.out.valid && f.out.clips==1);
    s.clipped=0; settle(&f,&s); assert(f.out.epoch==4);
    S5Fusion_Invalidate(&f); assert(!f.out.valid && f.out.epoch==4);
    /* Moving startup does not set reference. */
    s.gyro[0]=100; for(int i=0;i<100;i++) advance(&f,&s); assert(!f.out.valid);
    s.gyro[0]=0; settle(&f,&s); assert(f.out.epoch==5);
    puts("PASS: upside-down reference, counter wrap, gyro yaw, missing sample, timing gap, clipping, timeout invalidation, motion rejection, re-reference");
    return 0;
}
