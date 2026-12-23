static void pp_spectral_plot(CanvasVoice *v)
{
    PpSpectrum *s=v->spectral;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    if(v->act==113){
        if(s->frames%(1+(int)(12*(1-e))))return;
        for(int j=0;j<TS_ACT_ROWS;j++){
            float t=(j+.5f)/TS_ACT_ROWS;
            float p=pp_lerp(c,d,pp_lerp(t,(exp2f(t*8)-1)/255,b));
            int k=(int)(p*(PP_HALF-1));
            float z=s->plot[k]*exp2f(7*a);
            s->image[s->column][j]=(uint8_t)(255*powf(fminf(1,z),.28f+1.4f*f));
        }
        s->column=(s->column+1)%TS_ACT_PIXELS;
    }
    float peak=0,sum=0,weighted=0,logs=0,bins=0;
    int at=0;
    for(int j=0;j<TS_ACT_PIXELS;j++){
        float t=j/(float)(TS_ACT_PIXELS-1);
        int k=(int)((PP_HALF-1)*(v->act==4?pp_lerp(c,d,t):t*t));
        float mag=s->plot[k];
        float val=v->act==4?powf(fminf(1,mag*exp2f(7*a)),.28f+1.4f*e):sqrtf(fminf(1,mag*4));
        v->trace[j]=pp_lerp(val,v->trace[j],v->act==4?b*.985f:.58f);
        if(mag>peak){peak=mag;at=k;}
        sum+=mag;weighted+=mag*k;bins++;logs+=logf(1e-10f+mag);
    }
    s->meter[0]=at*(float)v->rate/PP_FFT;
    s->meter[1]=sum>0?weighted/sum*v->rate/PP_FFT:0;
    s->meter[2]=sum>1e-6f?fminf(1,expf(logs/bins)/(sum/bins)):0;
}
static void pp_spectral_hop(CanvasVoice *v)
{
    PpSpectrum *s=v->spectral;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    int id=v->act,analyze=id==4 || id==113;
    int record=id==94 && (a>=.5f || !s->available);
    float tau=6.28318530718f;
    int lock=id==93 && a>.5f;
    unsigned length=(unsigned)fminf(s->available,1+b*(PP_HISTORY-1));
    if(length)s->reader=fmod(s->reader+length,length);
    if(id==41 && !(s->frames%18))v->prev=act_random(v);
    for(int ch=0;ch<2;ch++){
        for(int j=0;j<PP_FFT;j++){
            TsStereoFrame x=s->input[(s->cursor+j)%PP_FFT];
            float z=ch?x.r:x.l;
            s->bin[j]=(NsComplex){s->window[j]*z,0};
        }
        pp_transform(s,0);
        memset(s->dest,0,sizeof s->dest);
        float detune=(ch?1:-1)*c*1.6f;
        float ratio=exp2f((48*a-24+2*b-1+detune+v->prev*d*12)/12);
        float dot=a+.37f*voice_sine(v,s->frames*(.003+.082*c)+(ch?d:0));
        for(int k=0;k<PP_HALF;k++){
            NsComplex z=s->bin[k];
            float mag=sqrtf(z.re*z.re+z.im*z.im),u=k/(float)PP_HALF;
            float weight=id==4?(ch?f:1-f):.5f;
            if(!ch)s->plot[k]=0;
            s->plot[k]+=weight*mag*(4.f/PP_FFT);
            if(analyze)continue;
            float scale=1;
            if(id==13){
                /* Sample the logarithmic image row in pitch order. */
                float hz=k*(float)v->rate/PP_FFT;
                float pos=log2f(fmaxf(32,hz)/32)/9;
                pos=fminf(1,fmaxf(0,a+(pos-.5f)*2*b));
                int index=(int)(47*pos);
                float light=pp_lerp(s->photo[index],s->photo[index<47?index+1:47],47*pos-index);
                float bright=pp_lerp(light,1-light,e);
                float target=s->has_photo?(bright>=c?bright:0):1;
                float *held=&s->mask[ch][k];
                *held=s->frames?pp_lerp(target,*held,.986f*d):target;
                scale=pp_lerp(1,*held,f);
            }else if(id==20){
                float distance=(u-dot)/(.012f+.6f*b);
                scale=pp_lerp(1,1.7f/(1+distance*distance),f);
            }else if(id==35){
                int q=(k+(int)roundf(256*a-128)+PP_HALF)%PP_HALF;
                if(b>.5f)q=PP_HALF-1-q;
                NsComplex ref=s->bin[q];
                float mask=fminf(1,sqrtf(ref.re*ref.re+ref.im*ref.im)*.13f);
                float *last=&s->mask[ch][k];
                *last=fmaxf(mask,*last*(.45f+.55f*e));
                scale=pp_lerp(.13f,*last*3.5f*c+.03f,d);
            }else{
                float phi=atan2f(z.im,z.re),nominal=tau*PP_HOP*k/PP_FFT;
                float delta=nominal+remainderf(phi-s->prior[ch][k]-nominal,tau);
                s->prior[ch][k]=phi;
                PpPeak p={mag,delta};
                if(id==93){
                    s->history[s->write][ch][k]=p;
                    unsigned back=s->available?(unsigned)(d*(s->available-1)):0;
                    PpPeak ref=s->history[(s->write+PP_HISTORY-back)%PP_HISTORY][ch][k];
                    PpPeak *held=&s->held[ch][k];
                    if(!lock || !s->latched || s->capture || !s->frames){
                        held->magnitude=pp_lerp(ref.magnitude,held->magnitude,b*.94f);
                        held->advance=ref.advance;
                    }
                    p.magnitude=pp_lerp(p.magnitude,held->magnitude,f);
                    p.advance=pp_lerp(p.advance,held->advance,f);
                    if(p.magnitude<c*c*3)p.magnitude=0;
                }else if(id==94){
                    if(record)s->history[s->write][ch][k]=p;
                    if(length)p=s->history[(s->write+PP_HISTORY-length+(unsigned)s->reader)%PP_HISTORY][ch][k];
                    p.magnitude*=2*(u<.04f?d:u<.25f?e:f);
                }
                float r=id==41?ratio:1;
                float dest=k*r;
                if(dest>=PP_HALF || (id==41 && (u<e || u>f)))continue;
                float *phase=&s->phase[ch][k];
                *phase=s->frames?remainderf(*phase+r*p.advance,tau):phi;
                float real=p.magnitude*voice_sine(v,*phase/tau+.25f);
                float imag=p.magnitude*voice_sine(v,*phase/tau);
                int j=(int)dest;float part=dest-j;
                s->dest[j].re+=real*(1-part);s->dest[j].im+=imag*(1-part);
                if(j+1<PP_HALF){s->dest[j+1].re+=real*part;s->dest[j+1].im+=imag*part;}
                continue;
            }
            s->dest[k]=(NsComplex){z.re*scale,z.im*scale};
        }
        if(analyze)continue;
        s->bin[0]=(NsComplex){s->dest[0].re,0};s->bin[PP_HALF]=(NsComplex){0};
        for(int k=1;k<PP_HALF;k++){
            s->bin[k]=s->dest[k];
            s->bin[PP_FFT-k]=(NsComplex){s->dest[k].re,-s->dest[k].im};
        }
        pp_transform(s,1);
        for(int j=0;j<PP_FFT;j++){
            float value=s->bin[j].re*s->window[j]*(2.f/(3*PP_FFT));
            TsStereoFrame *out=&s->output[(s->cursor+j)%PP_FFT];
            if(ch)out->r+=value;else out->l+=value;
        }
    }
    if(id==94 && length){
        double speed=4*c-2;
        s->reader=fmod(s->reader+speed-record+4*length,length);
    }
    if(record || id==93){
        s->write=(s->write+1)%PP_HISTORY;
        if(s->available<PP_HISTORY)s->available++;
    }
    s->latched=lock;s->capture=0;
    pp_spectral_plot(v);s->frames++;
}
static TsStereoFrame pp_spectra(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)key;
    PpSpectrum *s=v->spectral;
    if(v->act==105){
        float z=pp_lerp(x.l,x.r,v->c);
        if(v->age%(1+(unsigned)(80*v->b*v->b))==0){
            if(!v->trace_cursor && v->aux[1]>.5f && !(z>0 && v->prev<=0)){
                v->prev=z;return x;
            }
            float *at=v->trace+v->trace_cursor;
            *at=pp_lerp(z*exp2f(8*v->a-2)+2*v->aux[0]-1,*at,.97f*v->aux[2]);
            v->trace_cursor=(v->trace_cursor+1)%TS_ACT_PIXELS;v->prev=z;
        }
        return x;
    }
    if(v->act==93 && pp_trigger(v,hit,pp_rate(v->aux[1])))s->capture=1;
    TsStereoFrame y=s->output[s->cursor];
    s->output[s->cursor]=(TsStereoFrame){0};
    if(v->act==35){
        x.l+=v->aux[2]*act_random(v)*.18f;x.r+=v->aux[2]*act_random(v)*.18f;
    }else if(v->act==20){
        float steps=exp2f(14-12*v->aux[1]);
        x.l=roundf(x.l*steps)/steps;x.r=roundf(x.r*steps)/steps;
    }
    s->input[s->cursor]=x;s->cursor=(s->cursor+1)%PP_FFT;
    if(!(s->cursor%PP_HOP))pp_spectral_hop(v);
    if(v->act==4 || v->act==113)return x;
    return (TsStereoFrame){fmaxf(-3,fminf(3,y.l)),fmaxf(-3,fminf(3,y.r))};
}
