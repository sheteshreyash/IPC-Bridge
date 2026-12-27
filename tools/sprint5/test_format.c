#include "s5_format.h"
#include <assert.h>
int main(void) {
    char buf[384];
    S5Attitude a={.ms=UINT32_MAX-99,.eskf_valid=1,.eskf_rpy={-1.25f},
                  .mag_valid=1,.mag={0,0,40}};
    for(unsigned i=0;i<2;i++) {
        int n=format_att(buf,sizeof buf,&a,1,2*i);
        assert(n>0 && (size_t)n<sizeof buf);
        fputs(buf,stdout);
        a.ms+=250;
    }
}
