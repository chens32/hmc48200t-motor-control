#ifndef HMC_SENSE_38
#define HMC_SENSE_38
#include <stdint.h>
/* Two independent, settled windows. Never learn or correct offsets during PWM. */
typedef struct {int32_t first[3],last[3],post[3];uint16_t failed,changed;int16_t low[3],high[3];uint16_t pre[3];} Zero38;
static inline void collect38(Zero38 *z,uint16_t k,volatile int16_t *sample){
    uint16_t i;
    for(i=0;i<3;i++){
        int16_t x=sample[i];
        if(x<1800 || x>2300)z->failed=1;
        // The first and last windows can have perfectly matched means
        // despite occasional spikes, or alternating large signed errors.
        if(k==27904U || x<z->low[i])z->low[i]=x;
        if(k==27904U || x>z->high[i])z->high[i]=x;
        if(k<29952U)z->first[i]+=x;else z->last[i]+=x;
    }
}
static inline uint16_t center38(Zero38 *z,uint16_t i){
    int32_t d=z->first[i]-z->last[i];
    int32_t mid=(z->first[i]+z->last[i]+2048L)/4096L;
    int32_t pos=(int32_t)z->high[i]-mid,neg=mid-(int32_t)z->low[i];
    if(d>4096L || d< -4096L)z->failed=1;
    z->pre[i]=(uint16_t)(pos>neg?pos:neg);
    if(z->pre[i]>16U)z->failed=1;
    return (uint16_t)mid;
}
static inline void verify38(Zero38 *z,volatile int16_t *sample){
    uint16_t i;
    for(i=0;i<3;i++){
        if(sample[i]<-16 || sample[i]>16)z->failed=1;
        if(sample[i]!=0)z->changed|=(uint16_t)(1U<<i);
        z->post[i]+=sample[i];
    }
}
static inline int pass38(Zero38 *z){
    uint16_t i;
    for(i=0;i<3;i++)if(z->post[i]>256L || z->post[i]<-256L)return 0;
    // Inconclusive is NOT a pass: a stuck ADC code is indistinguishable
    // from a perfectly quiet zero. Require at least some raw variation in
    // either the 4096-point window or the offset-adjusted 256-point check.
    // Variation alone is not evidence of correct current gain or polarity.
    for(i=0;i<3;i++)if(!z->pre[i] && !(z->changed&(1U<<i)))return 0;
    return !z->failed;
}
/* Independent veto on persistent signed KCL residual. Do NOT force the
   phases to sum to zero, or use this sum to clip a raw OC measurement. */
typedef struct {int32_t sum;uint16_t n,bad;} Balance38;
static inline int imbalance38(Balance38 *q,int run,int16_t a,int16_t b,int16_t c){
    if(!run){q->sum=0;q->n=q->bad=0;return 0;}
    q->sum+=(int32_t)a+b+c;
    if(++q->n==128U){
        if(q->sum>448L || q->sum< -448L){if(q->bad<2)q->bad++;}
        else q->bad=0;
        q->n=0;q->sum=0;
    }
    return q->bad>=2;
}
/* Evidence loss veto only, never supplies a reconstructed current.
 * Runs on raw, offset-adjusted PPB codes; 20 kHz sample rate. */
typedef struct {int16_t last[3]; uint16_t same[3],noResponse;} Flat39;
static inline int frozen39(Flat39 *q,int rotating,int commanded,volatile int16_t *x)
{
    uint16_t i,all=1U,one=0U;
    int live=commanded || x[0]>1 || x[0]<-1 ||
             x[1]>1 || x[1]<-1 || x[2]>1 || x[2]<-1;
    if(commanded && x[0]==0 && x[1]==0 && x[2]==0){
        if(++q->noResponse>=30U)return 1;
    }else q->noResponse=0U;
    if(!rotating){
        q->same[0]=q->same[1]=q->same[2]=0U;
        return 0;
    }
    for(i=0U;i<3U;i++){
        int16_t v=x[i];
        if(q->same[i] && v==q->last[i]){
            if(q->same[i]<2000U)++q->same[i];
            if(q->same[i]>=2000U)one=1U;
        }else{
            q->last[i]=v;
            q->same[i]=1U;
        }
        if(q->same[i]<128U)all=0U;
    }
    // No single-channel inference at the quantization floor. A completely
    // unchanged vector for 100 ms at >=15 eHz remains disqualifying.
    return ((all || one) && live) ||
           (q->same[0]>=2000U && q->same[1]>=2000U && q->same[2]>=2000U);
}


#endif
