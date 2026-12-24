#ifndef S5_DUMMY_H
#define S5_DUMMY_H
#include <stdint.h>
enum { S5_BYTES = 36 };
/* Sprint 3 packet.c and producer.c, little endian on all hosts. */
static inline void S5_Dummy(uint8_t out[S5_BYTES], uint32_t n)
{
    const uint32_t fields[] = {
        0x54454c4dU, n, n*10000U,
        (n*7U)%2000U-1000U, (n*11U)%2000U-1000U, (n*13U)%2000U-1000U,
        (n*3U)%500U-250U, (n*5U)%500U-250U, (n*9U)%500U-250U
    };
    _Static_assert(sizeof fields == S5_BYTES, "field count");
    for (unsigned i=0; i<9; ++i)
        for (unsigned j=0; j<4; ++j)
            out[4*i+j]=(uint8_t)(fields[i]>>(8*j));
}
#endif
