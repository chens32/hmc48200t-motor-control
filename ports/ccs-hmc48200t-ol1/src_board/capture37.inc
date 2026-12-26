#pragma DATA_SECTION(ring37,".trace37")
volatile Ring37 ring37;
volatile float scale38;
volatile int16_t ppb37[3];
void init37(void){
    memset((void *)&ring37,0,sizeof(ring37));
}
#pragma CODE_SECTION(record37, ".TI.ramfunc")
static void record37(MOTOR_Vars_t *m,uint16_t flags,uint16_t owner,
                     uint16_t state,uint16_t previous,float id,float iq,uint16_t est,float vd,float vq)
{
    volatile Sample37 *s;
    scale38=m->adcData.current_sf;
    if(ring37.frozen)return;
    s=&ring37.a[ring37.head];
    s->u=ppb37[0];s->v=ppb37[1];s->w=ppb37[2];
    s->sf=m->adcData.current_sf;
    s->flags=flags;s->owner=owner;s->state=state;
    s->consecutive=previous; s->faults=hmc48200tSafety.latchedFaults;
    s->id=id;s->iq=iq;s->ibus=m->adcData.Ibus_A;s->vbus=m->adcData.VdcBus_V;
    s->est=est;s->vd=vd;s->vq=vq;
    commit37(&ring37,s);
}
