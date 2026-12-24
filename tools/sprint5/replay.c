#include "s5_attitude.h"
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>
int main(void) {
    char line[256];
    S5Fusion f; S5Fusion_Init(&f);
    S5Sample s={0};
    uint32_t last=0,ts;
    unsigned count=0,valid=0;
    if(!fgets(line,sizeof line,stdin) ||
       strncmp(line,"host_ns,seq,ts_us,ax_mg,ay_mg,az_mg,gx_mdps,gy_mdps,gz_mdps",59)) return 2;
    puts("seq,ms,epoch,valid,m_roll,m_pitch,m_yaw,e_roll,e_pitch,e_yaw");
    while(fgets(line,sizeof line,stdin)) {
        int x[6]; char extra;
        if(sscanf(line,"%*19[0-9],%" SCNu32 ",%" SCNu32 ",%d,%d,%d,%d,%d,%d %c",
            &s.seq,&ts,x,x+1,x+2,x+3,x+4,x+5,&extra)!=8) return 2;
        uint32_t dt=ts-last;
        if(count && dt%1000) return 2;
        if(count++) s.ms+=dt/1000;
        last=ts;
        for(int i=0;i<3;i++) {
            s.accel[i]=x[i]*0.001f; s.gyro[i]=x[i+3]*0.001f;
        }
        S5Fusion_Push(&f,&s);
        int ok=f.out.valid && f.out.eskf_valid;
        valid+=ok;
        printf("%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%d",s.seq,s.ms,f.out.epoch,ok);
        for(int i=0;i<6;i++)
            printf(",%.6f",ok?(i<3?f.out.rpy[i]:f.out.eskf_rpy[i-3]):NAN);
        puts("");
    }
    fprintf(stderr,"%u/%u paired samples, %" PRIu32 " gaps\n",valid,count,f.out.gaps);
    return ferror(stdin) || !valid || f.out.eskf_errors || f.out.math_errors || f.out.gaps;
}
