/* Stereo signal paths for ppooll acts. Coefficients and oscillator states
   live with the card. No patch interpreter or global noise source. */
static float act_random(CanvasVoice *v)
{return voice_random(v)/8388608.f-1.f;}
static float act_svf(CanvasVoice *v,int channel,float in,float cutoff,float resonance,int mode)
{
    float g=tanf(3.14159265f*fminf(.43f,cutoff/v->rate)),k=2-1.91f*resonance;
    float *s=v->state1[channel][0];
    float bp=(s[0]+g*(in-s[1]))/(1+g*(g+k)),lp=s[1]+g*bp;
    s[0]=2*bp-s[0];s[1]=2*lp-s[1];
    if(fabsf(s[0])+fabsf(s[1])<1e-20f)s[0]=s[1]=0;
    float hp=in-k*bp-lp;
    return mode==1?bp:mode==2?hp:mode==3?hp+lp:lp;
}
static float act_cheby(float x,float order)
{
    int n=(int)order;
    float a=1,b=x;
    for(int i=1;i<n;i++){float z=2*x*b-a;a=b;b=z;}
    return b+(order-n)*(2*x*b-a-b);
}
static TsStereoFrame act_frame(CanvasVoice *v,int type,TsStereoFrame x)
{
    float a=v->a,b=v->b,c=v->c,rate=v->rate,out[2]={0};
    if(type==TS_MATRIX_FX_PRDELAY || type==TS_MATRIX_FX_CHORUS){
        int chorus=type==TS_MATRIX_FX_CHORUS;
        v->pos+=(.07+5*a*a)/rate;v->pos-=floor(v->pos);
        double l=chorus?.014+.011*b*voice_sine(v,v->pos):.001+1.95*a*a;
        double r=chorus?.014+.011*b*voice_sine(v,v->pos+.33):.001+1.95*b*b;
        float left=voice_lerp(v->ring,v->size,v->head-l*rate).l;
        float right=voice_lerp(v->ring,v->size,v->head-r*rate).r;
        v->ring[v->head]=(TsStereoFrame){tanhf(x.l+.96f*c*right),tanhf(x.r+.96f*c*left)};
        v->head=(v->head+1)%v->size;
        return (TsStereoFrame){left,right};
    }
    float peak=fmaxf(fabsf(x.l),fabsf(x.r));
    if(type==TS_MATRIX_FX_LIMI || type==TS_MATRIX_FX_LPG){
        float decay=type==TS_MATRIX_FX_LIMI?b:a;
        v->prev=fmaxf(peak,v->prev*(1-1/(rate*(.005f+decay*decay))));
        if(v->prev<1e-20f)v->prev=0;
        if(type==TS_MATRIX_FX_LIMI){
            float gain=fminf(1,exp2f(5*a-5)/fmaxf(v->prev,1e-8f))*exp2f(4*c-2);
            return (TsStereoFrame){x.l*gain,x.r*gain};
        }
    }
    if(type==TS_MATRIX_FX_DEGRADE){
        if(!v->until){
            float steps=exp2f(roundf(15-14*a)),clip=exp2f(-4*c);
            v->level[0]=roundf(fmaxf(-1,fminf(1,x.l/clip))*steps)/steps;
            v->level[1]=roundf(fmaxf(-1,fminf(1,x.r/clip))*steps)/steps;
            v->until=1+(unsigned)(b*b*99);
        }
        v->until--;return (TsStereoFrame){v->level[0],v->level[1]};
    }
    if(type==TS_MATRIX_FX_BROWN || type==TS_MATRIX_FX_NOIZE){
        v->pos+=fmin(1,(4+exp2f(15*a))/rate);
        if(v->pos>=1 || !v->initialized){
            v->initialized=1;v->pos-=floor(v->pos);
            for(int i=0;i<2;i++){
                v->level[i]=v->level_target[i];
                float w=act_random(v);
                v->level_target[i]=type==TS_MATRIX_FX_BROWN?
                    fmaxf(-1,fminf(1,v->level[i]+w*(.005f+b*b))):w;
            }
        }
    }
    for(int i=0;i<2;i++){
        float t=i?x.r:x.l;
        switch(type){
        case TS_MATRIX_FX_DRIVE:{
            float bias=b*2-1;
            float s=tanhf(t*exp2f(6*a)+bias)-tanhf(bias);
            v->filter[i]+=(s-v->filter[i])*(.015f+.98f*c*c);
            out[i]=v->filter[i];break;
        }
        case TS_MATRIX_FX_CHEBY:{
            float order=2+6*a;
            float s=act_cheby(tanhf(t*(1+8*b)),order)-act_cheby(0,order);
            /* Reject the DC produced by even harmonics. */
            v->dc[i]+=(s-v->dc[i])*(31.f/rate);
            out[i]=t*(1-c)+.5f*c*(s-v->dc[i]);break;
        }
        case TS_MATRIX_FX_SVF:
            out[i]=tanhf(act_svf(v,i,t,22*exp2f(10*a),b,(int)roundf(c*3)));break;
        case TS_MATRIX_FX_LPG:{
            float env=fminf(1,2*v->prev);
            out[i]=act_svf(v,i,t,32+13500*env*env+3000*b*b,.36f,0)*(1-c+env*c);break;
        }
        case TS_MATRIX_FX_BROWN:
            v->dc[i]+=(v->level_target[i]-v->dc[i])*(.1f+100*c*c)/rate;
            out[i]=.33f*(v->level_target[i]-v->dc[i]);break;
        case TS_MATRIX_FX_NOIZE:{
            float s=v->level[i]+(v->level_target[i]-v->level[i])*v->pos;
            out[i]=.35f*tanhf(act_svf(v,i,s,25*exp2f(10*b),c,0));break;
        }
        case TS_MATRIX_FX_CRACKLE:{
            float s=voice_random(v)<(6+1900*a*a)*16777216.f/rate?act_random(v)*b:0;
            v->filter[i]=s+v->filter[i]*(.98f-.88f*c);
            out[i]=tanhf(v->filter[i]);break;
        }
        }
        if(fabsf(v->filter[i])<1e-20f)v->filter[i]=0;
    }
    return (TsStereoFrame){out[0],out[1]};
}
