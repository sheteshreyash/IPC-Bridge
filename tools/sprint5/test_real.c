#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "telem0_protocol.h"
#include "s5_real.h"
_Static_assert(sizeof(telem0_packet_t)==36 && offsetof(telem0_packet_t,seq)==4 &&
    offsetof(telem0_packet_t,ts_us)==8 && offsetof(telem0_packet_t,ax)==12 &&
    offsetof(telem0_packet_t,gx)==24 && offsetof(telem0_packet_t,gz)==32,"ABI mismatch");
int main(void) {
    float a[]={0,0,-1},g[]={-.25f,0,.5f};
    S5Measurement m;
    uint8_t b[36];
    a[0]=NAN; assert(!S5_Convert(&m,0,0,a,g));
    a[0]=3; assert(!S5_Convert(&m,0,0,a,g));
    a[0]=0;
    for (int i=-3;i<999;i++) {
        uint32_t n=(uint32_t)i;
        assert(S5_Convert(&m,n+1,n*10U,a,g));
        S5_Real(b,n,&m);
        telem0_packet_t ref={TELEM0_PACKET_MAGIC,n,n*10000U,0,0,-1000,-250,0,500};
        assert(!memcmp(b,&ref,sizeof b));
        assert(fwrite(b,1,36,stdout)==36);
    }
}
