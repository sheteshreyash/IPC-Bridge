#ifndef S5_FORMAT_H
#define S5_FORMAT_H
#include "s5_attitude.h"
#include <stdio.h>
static inline long att_milli(float x) {
    return (long)(x*1000.0f+(x>=0?0.5f:-0.5f));
}
static inline int format_att(char *line,size_t size,const S5Attitude *a,
                             unsigned v,unsigned long frame) {
        return snprintf(line,size,
            "S5_ATT,1,%lu,%lu,%lu,%lu,%u,%u,%ld,%ld,%ld,%ld,%ld,%ld,"
            "%ld,%ld,%ld,%u,%ld,%ld,%ld,%u,%u,%lu,%lu,%lu\r\n",
            frame,(unsigned long)a->seq,(unsigned long)a->ms,(unsigned long)a->epoch,
            v,(unsigned)(v && a->eskf_valid),
            att_milli(a->rpy[0]),att_milli(a->rpy[1]),att_milli(a->rpy[2]),
            att_milli(a->eskf_rpy[0]),att_milli(a->eskf_rpy[1]),att_milli(a->eskf_rpy[2]),
            att_milli(a->bias_dps[0]),att_milli(a->bias_dps[1]),att_milli(a->bias_dps[2]),
            (unsigned)(a->mag_valid && v),att_milli(a->mag[0]),att_milli(a->mag[1]),att_milli(a->mag[2]),
            (unsigned)(a->ea && a->eskf_valid && v),(unsigned)(a->em && a->eskf_valid && v),
            (unsigned long)a->rejected[0],(unsigned long)a->rejected[1],(unsigned long)a->eskf_errors);
 }
#endif
