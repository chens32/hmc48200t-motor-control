#ifndef HMC_STARTUP37_H
#define HMC_STARTUP37_H
#include "angle35.h"
typedef struct { Phase35 residual; uint32_t seq; uint16_t good; } Cross37;
static inline float smooth37(float x){
    return x<=0.f?0.f:x>=1.f?1.f:x*x*(3.f-2.f*x);
}
static inline float align37(uint16_t tick,int direction){
    return -direction*0.523598776f*(1.f-smooth37(((float)tick-2000.f)/6000.f));
}
static inline float idAlign37(uint16_t tick){return 1.5f*smooth37(tick/2000.f);}
static inline float idStart37(uint32_t ms){return 1.5f+.5f*smooth37(ms*.002f);}
static inline float idBlend37(uint16_t q){return 2.f*(1.f-smooth37(q*.001f));}
/* Reconstructed duty is NOT an independent shaft or phase voltage sensor.
   This check can veto a transfer; it cannot authorize one by itself. */
static inline uint16_t check37(Cross37 *z,int valid,float bus,float a,float b,float c,
                        float ix,float iy,float rs,float l,float hz,float angle){
    int bad=phaseCheck35(&z->residual,++z->seq,valid && bus>=21.f && bus<=28.f,
        (2.f*a-b-c)*bus/3.f,(b-c)*bus*.577350269f,ix,iy,rs,l,hz,angle);
    if(!bad){ if(z->good<3U)++z->good; }
    else if(z->residual.n==0U)z->good=0U;
    return z->good;
}
#endif
