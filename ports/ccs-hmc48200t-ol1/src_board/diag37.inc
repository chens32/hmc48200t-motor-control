    // 'trace latest' snapshots one sample. Indexed reads require frozen data.
    if(strcmp(hmcDiagLine,"trace status")==0){
        uint16_t n,hit,post,frozen;
        uint32_t tick,trigger;
        bool irq=Interrupt_disableGlobal();
        tick=ring37.seq;trigger=ring37.trigger;n=ring37.count;
        hit=ring37.hit;post=ring37.post;frozen=ring37.frozen;
        if(!irq)Interrupt_enableGlobal();
        HMC48200T_diagPutString("OK cmd=trace_status");
        HMC48200T_diagPutKeyUnsigned("tick",tick);
        HMC48200T_diagPutKeyUnsigned("n",n);
        HMC48200T_diagPutKeyUnsigned("hit",hit);
        HMC48200T_diagPutKeyUnsigned("trigger",trigger);
        HMC48200T_diagPutKeyUnsigned("post_left",post);
        HMC48200T_diagPutKeyUnsigned("frozen",frozen);
        HMC48200T_diagPutString("\r\n");
        return;
    }
    if(strcmp(hmcDiagLine,"trace latest")==0 ||
       strncmp(hmcDiagLine,"trace sample ",13)==0){
        Sample37 x;
        uint16_t i=0U;
        bool irq,ok,latest=strcmp(hmcDiagLine,"trace latest")==0;
        if(!latest){
            if(strlen(hmcDiagLine)!=15U || hmcDiagLine[13]<'0' ||
                hmcDiagLine[13]>'6'||hmcDiagLine[14]<'0'||hmcDiagLine[14]>'9'){
                HMC48200T_diagError("trace_index");return;
            }
            i=10U*(hmcDiagLine[13]-'0')+(hmcDiagLine[14]-'0');
        }
        irq=Interrupt_disableGlobal();
        ok=ring37.count && (latest || (ring37.frozen && i<ring37.count));
        if(ok)x=ring37.a[(ring37.head+64U-(latest?1U:ring37.count-i))&63U];
        if(!irq)Interrupt_enableGlobal();
        if(!ok){HMC48200T_diagError("trace_unavailable");return;}
        HMC48200T_diagPutString("OK cmd=trace_sample");
#define U37(k,v) HMC48200T_diagPutKeyUnsigned(k,x.v)
#define I37(k,v) HMC48200T_diagPutKeySigned(k,x.v)
#define F37(k,v,g) HMC48200T_diagPutKeySigned(k,((x.v>=-1000.0f)&&(x.v<=1000.0f))?(int32_t)(x.v*(g)):-2147483647L)
        U37("tick",tick); U37("flags",flags); U37("owner",owner);
        U37("state",state); U37("prior_oc",consecutive); U37("latched",faults);
        I37("ppbu",u); I37("ppbv",v); I37("ppbw",w);
        F37("id_mA",id,1000.0f); F37("iq_mA",iq,1000.0f);
        F37("ibus_mA",ibus,1000.0f); F37("bus_mV",vbus,1000.0f);
        U37("est",est);F37("vd_mV",vd,1000.f);F37("vq_mV",vq,1000.f);
        F37("scale_uA",sf,1000000.0f);
#undef U37
#undef I37
#undef F37
        HMC48200T_diagPutString("\r\n");
        return;
    }
