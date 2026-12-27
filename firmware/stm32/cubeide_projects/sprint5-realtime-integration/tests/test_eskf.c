#include "s5_attitude.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void check(S5Fusion *f) {
    assert(f->out.eskf_valid && f->out.valid);
    AttitudeQuat q=f->e.pose.q;
    assert(fabsf(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z-1)<1e-5f);
    double L[6][6]={0};
    for(int i=0;i<6;i++) for(int j=0;j<=i;j++) {
        double x=f->e.p[i][j];
        assert(x==f->e.p[j][i]);
        for(int k=0;k<j;k++) x-=L[i][k]*L[j][k];
        if(i==j) { assert(x>0); L[i][j]=sqrt(x); }
        else L[i][j]=x/L[j][j];
    }
}
static void push(S5Fusion *f,S5Sample *s) {
    s->seq++; s->ms+=10; S5Fusion_Push(f,s);
}
int main(void) {
    for(int sign=-1;sign<=1;sign+=2) {
        S5Fusion f; S5Fusion_Init(&f);
        S5Sample s={.accel={0,0,sign},.seq=UINT32_MAX-100,.ms=UINT32_MAX-1100};
        for(int i=0;i<60;i++) push(&f,&s);
        s.gyro[2]=90;
        for(int i=0;i<100;i++) { push(&f,&s); check(&f); }
        assert(fabsf(f.out.eskf_rpy[2]-90)<0.05f);
        s.seq++; push(&f,&s); assert(!f.out.eskf_valid);
        s.gyro[2]=0; s.mag_valid=1; s.mag[0]=40;
        for(int i=0;i<130;i++) push(&f,&s);
        check(&f); assert(f.out.em);
        s.mag[0]=-40; s.accel[2]=2; push(&f,&s);
        assert(!f.out.em && !f.out.ea);
        s.mag_valid=0; s.accel[2]=sign; s.gyro[0]=0.3f;
        double m=0,e=0;
        for(int i=0;i<6000;i++) {
            s.ms+=(i%2?1U:UINT32_MAX);
            push(&f,&s); check(&f);
            m+=f.out.rpy[0]*f.out.rpy[0];
            e+=f.out.eskf_rpy[0]*f.out.eskf_rpy[0];
        }
        printf("z=%d 60s roll RMSE deg Mahony %.5f ESKF %.5f residual estimate %.5f dps\n",
               sign,sqrt(m/6000),sqrt(e/6000),f.out.bias_dps[0]);
        assert(fabsf(f.out.bias_dps[0]-0.3f)<0.03f);
        s.clipped=1; push(&f,&s); assert(!f.out.eskf_valid);
    }
    puts("PASS ESKF covariance, bias, rotation, rejection, wrap and gaps");
}
