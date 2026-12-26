/* Non-actuating phase cross-check. Only completed 5 ms buckets are scored.
 * Returns 1 = veto, 0 = residual angle consistent, not permission to drive.
 * xy are stationary alpha,beta; v is previous-interval average, i is endpoint.
 * Requires a separately validated voltage source for independent evidence. */
#ifndef ANGLE35_H
#define ANGLE35_H
#include <math.h>
#include <stdint.h>
#include <string.h>
typedef struct {
    float sx,sy,x0,y0,x1,y1,angle,error,volts;
    uint32_t last;
    int16_t dir;
    uint16_t n,initialized,valid;
} Phase35;
#if defined(__TMS320C28XX__)
#pragma CODE_SECTION(phaseCheck35,".TI.ramfunc")
#endif
static int phaseCheck35(Phase35 *s,uint32_t seq,int valid,float vx,float vy,
                        float ix,float iy,float rs,float l,float hz,float candidate){
    const float pi=3.14159265359f,dt=.00005f,win=.005f;
    int dir=hz<0?-1:1;
    float x,y;
    s->valid=0;
    if(!valid || !isfinite(vx)||!isfinite(vy)||!isfinite(ix)||!isfinite(iy)||
       !isfinite(rs)||!isfinite(l)||!isfinite(hz)||!isfinite(candidate)||
       fabsf(vx)>28||fabsf(vy)>28||ix*ix+iy*iy>=25||fabsf(candidate)>8*pi||
       fabsf(hz)<12||fabsf(hz)>35||rs<=0||rs>1||l<=0||l>.01f||
       (s->initialized&&(seq-s->last!=1U||dir!=s->dir))){
        memset(s,0,sizeof *s);return 1;
    }
    s->last=seq;
    if(!s->initialized){
        s->initialized=1;s->dir=dir;s->x0=s->x1=ix;s->y0=s->y1=iy;
        return 1;
    }
    s->sx+=vx-.5f*rs*(ix+s->x1);s->sy+=vy-.5f*rs*(iy+s->y1);
    s->x1=ix;s->y1=iy;
    if(++s->n<100)return 1;
    x=(dt*s->sx-l*(ix-s->x0))/win;y=(dt*s->sy-l*(iy-s->y0))/win;
    s->n=0;s->sx=s->sy=0;s->x0=ix;s->y0=iy;
    s->volts=sqrtf(x*x+y*y);
    if(!isfinite(s->volts)||s->volts<.45f||s->volts>16)return 1;
    /* Fundamental emf leads by signed pi/2. Correct from midpoint to endpoint.
       This approximation requires near-constant speed over the bucket. */
    {
        float mid=candidate-pi*hz*win;
        float dot=dir*(y*cosf(mid)-x*sinf(mid));
        s->valid=isfinite(dot);
        return !s->valid || !(dot >= 0.866025404f*s->volts);
    }
}
#endif
