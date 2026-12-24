/* Build on a little-endian host using the repository's original packet.c. */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "packet.h"
#include "telem0_protocol.h"
#include "s5_dummy.h"
_Static_assert(sizeof(telem0_packet_t)==S5_BYTES && sizeof(TelemetryPacket_t)==S5_BYTES,"ABI");
_Static_assert(offsetof(telem0_packet_t, gz)==32 && offsetof(telem0_packet_t, ax)==12,"offsets");
int main(void)
{
    for (uint32_t i=0; i<100004; ++i) {
        uint32_t n=i<100000 ? i : UINT32_MAX-(i-100000);
        uint8_t buf[S5_BYTES];
        TelemetryPacket_t legacy;
        Packet_Build(&legacy,n,n*10000U);
        S5_Dummy(buf,n);
        assert(!memcmp(buf,&legacy,sizeof legacy));
        if (i<1000 && fwrite(buf,1,sizeof buf,stdout)!=sizeof buf) return 1;
    }
    return 0;
}
