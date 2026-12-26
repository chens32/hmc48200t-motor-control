#ifndef HMC_TRACE37_H
#define HMC_TRACE37_H
#include <stdint.h>
/* 20 kHz single ISR writer. No control outputs, no UART in the ISR.
   Freeze on first threshold crossing or a fast-path interruption. */
enum { T37_VALID=1, T37_REQUEST=2, T37_ABORT=4, T37_DRIVER=8 };
typedef struct {
    uint32_t tick, faults;
    int16_t u,v,w;
    uint16_t flags,owner,state,consecutive,est;
    float id,iq,ibus,vbus,sf,vd,vq;
} Sample37;
typedef struct {
    Sample37 a[64];
    uint32_t seq,trigger;
    uint16_t head,count,hit,post,frozen;
} Ring37;
extern volatile Ring37 ring37;
extern volatile float scale38;
extern volatile int16_t ppb37[3];
void init37(void);
static inline int over37(int16_t x){return x>=32 || x<=-32;}
static inline void commit37(volatile Ring37 *r,volatile Sample37 *s)
{
    s->tick=++r->seq;
    r->head=(r->head+1U)&63U;
    if(r->count<64U) ++r->count;
    if(r->hit){
        if(--r->post==0U)r->frozen=1U;
    }else if((s->flags&T37_ABORT) ||
       ((s->flags&T37_VALID) && (over37(s->u)||over37(s->v)||over37(s->w)))){
        r->hit=1U; r->trigger=s->tick; r->post=16U;
    }
}
#endif
