/* Insert sources and resonators. State is private to one voice. */
static TsStereoFrame voice_ring(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key)
{
    v->pos+=(18+1982*v->a*v->a)/v->rate;v->pos-=floor(v->pos);
    float mod=(1-v->b)*voice_sine(v,v->pos);
    float a[2]={x.l*(mod+v->b*key.l),x.r*(mod+v->b*key.r)};
    for(int k=0;k<2;k++){
        float z=fmaxf(-8,fminf(8,a[k]));
        v->dc[k]+=(z-v->dc[k])*fminf(.5f,75.3982f/v->rate);
        if(fabsf(v->dc[k])<1e-20f)v->dc[k]=0;
        a[k]=tanhf((z-v->dc[k])*(1+4*v->c));
    }
    return (TsStereoFrame){a[0],a[1]};
}
static TsStereoFrame voice_string(CanvasVoice *v,TsStereoFrame x,unsigned hit)
{
    if(v->initialized && v->excite && v->hit!=hit)v->burst=v->rate/180;
    v->initialized=1;v->hit=hit;
    float excitation=0;
    if(v->burst){
        float envelope=v->burst/(float)(v->rate/180);
        excitation=.42f*envelope*(voice_random(v)/8388608.f-1);
        --v->burst;
    }
    float delay=fmaxf(2,v->rate/(30*exp2f(v->a*5)));
    TsStereoFrame r=voice_lerp(v->ring,v->size,v->head-delay);
    float a[2]={r.l,r.r};
    for(int k=0;k<2;k++){
        v->string_tail[k]+=(a[k]-v->string_tail[k])*(.97f-.87f*v->c);
        if(fabsf(v->string_tail[k])<1e-20f)v->string_tail[k]=0;
        float z=(k?x.r:x.l)*.6f+excitation+v->string_tail[k]*(.58f+.408f*v->b);
        a[k]=tanhf(z);
    }
    v->ring[v->head]=(TsStereoFrame){a[0],a[1]};
    v->head=(v->head+1)%v->size;
    return (TsStereoFrame){r.l,r.r};
}
/* Swap both readers' signed rates at an upward crossing. A refractory
   interval limits the exchange rate independently of the read speeds. */
static TsStereoFrame voice_shuttle(CanvasVoice *v,TsStereoFrame x)
{
    const TsVoiceBank *bank=v->tiles;
    const TsStereoFrame *data=bank?bank->frames:v->ring;
    unsigned length=bank?bank->size[0]:v->size;
    double step=bank?bank->rate[0]/(double)v->rate:1;
    if(!bank){
        v->ring[v->head]=x;v->head=(v->head+1)%v->size;
        if(v->age<v->size)v->age++;
        if(v->age<v->size)return x;
    }
    TsStereoFrame y[2];
    float speed[2]={4*v->a-2,4*v->b-2};
    for(unsigned i=0;i<2;i++){
        double pos=v->shuttle[i];
        y[i]=voice_lerp(data,length,pos*length);
        pos+=step*speed[i^v->shuttle_flip]/length;
        v->shuttle[i]=pos-floor(pos);
    }
    if(v->cooldown)v->cooldown--;
    else if(v->c>.001f && v->prev<=0 && y[0].l>0){
        v->shuttle_flip^=1;
        v->cooldown=(unsigned)((.04f+1.96f*(1-v->c)*(1-v->c))*v->rate);
    }
    v->prev=y[0].l;
    return (TsStereoFrame){.72f*y[0].l+.28f*y[1].l,.28f*y[0].r+.72f*y[1].r};
}
/* Two independent spectral shapes, one bank of harmonics. Hold stops only
   envelope updates. The detectors keep following the input for release. */
static TsStereoFrame voice_morph(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key)
{
    float attack=1.f/(.006f*v->rate),release=1.f/(v->rate*(.02f+2*v->b*v->b));
    float root=55*exp2f(3*v->c);
    TsStereoFrame y={0};
    for(int i=0;i<8;i++){
        for(int side=0;side<2;side++){
            TsStereoFrame in=side?key:x;
            float env=0;
            for(int ch=0;ch<2;ch++){
                float a=fmaxf(-4,fminf(4,ch?in.r:in.l))*v->bp[i];
                float *p=&v->state1[side][i][ch],*q=&v->state2[side][i][ch],s=a+*p;
                *p=*q-v->p1[i]*s;*q=-a-v->p2[i]*s;
                if(fabsf(*p)+fabsf(*q)<1e-20f)*p=*q=0;
                env+=.5f*fabsf(s);
            }
            float *e=&v->spectrum[side][i];
            if(!(v->hold&(1u<<side)))*e+=(env-*e)*(env>*e?attack:release);
            if(*e<1e-20f)*e=0;
        }
        float level=v->spectrum[0][i]*(1-v->a)+v->spectrum[1][i]*v->a;
        v->phase[i]+=fminf(.45f,root*(i+1)/v->rate);v->phase[i]-=floor(v->phase[i]);
        float t=level*voice_sine(v,v->phase[i])*.68f;
        y.l+=t*(i%2?.65f:1);y.r+=t*(i%2?1:.65f);
    }
    return y;
}
