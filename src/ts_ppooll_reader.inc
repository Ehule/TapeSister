/* A tile is immutable. Live capture alternates two short windows so the
   playback side is always a contiguous, completed recording. Stateful
   overdub and the four harmonizers instead use the continuous ring. */
static double pp_wrap(double p)
{return p-floor(p);}
static TsStereoFrame pp_read(const TsStereoFrame *data,unsigned count,double p)
{return voice_lerp(data,count,pp_wrap(p)*count);}
static float pp_fade(double phase,float edge)
{return (float)fmin(1,fmin(phase,1-phase)/fmax(.000001,edge));}
static TsStereoFrame pp_cloud_read(CanvasVoice *v,const TsStereoFrame *src,unsigned n,
                                   unsigned sr,float a,float b,float c,float d,float e,float f)
{
    int m=v->act==79;
    float density=m?e:d;
    if(!v->until){
        unsigned j=v->repeat++%VOICE_GRAINS;
        float duration=.009f+.31f*(m?a:b)*(m?a:b);
        if(m)duration*=1+b*act_random(v)*.87f;
        unsigned frames=(unsigned)fmaxf(4,duration*v->rate);
        v->grain[j]=(VoiceGrain){
            .read=n*((m?.5f:a)+.5f*act_random(v)*(m?d:f)),
            .step=exp2(4*c-2)*sr/v->rate,.size=frames,.left=frames,
            .pan=act_random(v)*(m?f:.36f)};
        v->until=(unsigned)fmaxf(1,frames/(1.1f+8*density));
    }
    v->until--;
    TsStereoFrame y={0};
    for(int i=0;i<VOICE_GRAINS;i++){
        VoiceGrain *g=v->grain+i;
        if(!g->left)continue;
        float amp=voice_sine(v,.5*g->left/g->size);
        amp*=amp/(1+3*density);
        TsStereoFrame s=voice_lerp(src,n,g->read);
        y.l+=s.l*amp*(1-g->pan);y.r+=s.r*amp*(1+g->pan);
        g->read+=g->step;g->left--;
    }
    if(!m){
        y.l=pp_lp(v->filter,y.l,pp_cut(e),v->rate);
        y.r=pp_lp(v->filter+1,y.r,pp_cut(e),v->rate);
    }
    return y;
}
static TsStereoFrame pp_overdub(CanvasVoice *v,TsStereoFrame x)
{
    unsigned length=(unsigned)((.035f+1.92f*v->b)*v->rate);
    unsigned at=v->head%length;
    if(v->valid<length){
        v->ring[v->valid++]=x;
        if(v->valid<length){
            if(!v->tiles)return x;
            TsVoiceBank *bank=v->tiles;
            return voice_lerp(bank->frames,bank->size[0],(v->valid-1)*(double)bank->rate[0]/v->rate);
        }
        at=0;
    }
    TsStereoFrame old=v->ring[at];
    float write=v->aux[0],keep=v->aux[1];
    v->ring[at]=(TsStereoFrame){pp_lerp(old.l,tanhf(keep*old.l+x.l),write),
                                pp_lerp(old.r,tanhf(keep*old.r+x.r),write)};
    v->head=(at+1)%length;
    double phase=pp_wrap(v->reader+v->a);
    TsStereoFrame y=pp_read(v->ring,length,phase);
    if(v->tiles){
        TsVoiceBank *bank=v->tiles;
        TsStereoFrame s=pp_read(bank->frames,bank->size[0],phase*length*bank->rate[0]/
                                                     (v->rate*(double)bank->size[0]));
        y.l+=s.l;y.r+=s.r;
    }
    v->reader=pp_wrap(v->reader+(v->aux[2]>.5f?-1:1)*exp2(4*v->c-2)/length);
    return y;
}
static TsStereoFrame pp_harmonize(CanvasVoice *v,TsStereoFrame x)
{
    float pitch[]={v->a,v->b,v->c,v->aux[0]};
    float span=v->rate*(.012f+.16f*v->aux[1]);
    if(v->tiles){
        TsVoiceBank *t=v->tiles;
        x=voice_lerp(t->frames,t->size[0],v->cursor);
        v->cursor=fmod(v->cursor+t->rate[0]/(double)v->rate,t->size[0]);
    }
    pp_write(v,1,0,x.l,x.r);
    TsStereoFrame y={0};
    for(int i=0;i<4;i++){
        float pan=(i-1.5f)*v->aux[2]*.59f;
        TsStereoFrame t=pp_shift(v,1,0,i,2,span,exp2f(4*pitch[i]-2));
        if(v->written>=span+3){y.l+=t.l*.31f*(1-pan);y.r+=t.r*.31f*(1+pan);}
    }
    v->written++;
    return y;
}
static TsStereoFrame pp_dub(CanvasVoice *v,TsStereoFrame x)
{
    TsVoiceBank *b=v->tiles;
    unsigned n=(unsigned)((.025f+1.96f*v->b)*v->rate);
    unsigned start=(unsigned)(v->a*v->rate*1.94f);
    if(v->start!=start){v->start=start;v->written=0;v->valid=0;}
    unsigned at=(unsigned)(v->written++%n);
    unsigned i=start+at;
    TsStereoFrame original={0};
    if(b)original=voice_lerp(b->frames,b->size[0],i*(double)b->rate[0]/v->rate);
    /* Each addressed frame acquires a private copy on first write. The
       source stays immutable even when running at a different rate. */
    if(at>=v->valid){
        v->valid=at+1;
        v->ring[at]=original;
    }
    TsStereoFrame y=v->ring[at];
    float write=v->c,level=2*v->aux[0],ret=v->aux[2];
    v->ring[at]=(TsStereoFrame){pp_lerp(y.l,tanhf(y.l*ret+level*x.l),write),
                                pp_lerp(y.r,tanhf(y.r*ret+level*x.r),write)};
    y=voice_lerp(v->ring,v->valid,v->reader);
    v->reader=fmod(v->reader+exp2(4*v->aux[1]-2),n);
    return (TsStereoFrame){y.l+level*x.l*write,y.r+level*x.r*write};
}
static TsStereoFrame pp_reader(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)key;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    int id=v->act;
    float clock=id==146 || id==160?b:id==166?a:d;
    int reset=v->fire || hit!=v->hit;
    int trigger=pp_trigger(v,hit,pp_rate(clock));
    if(reset){
        v->reader=v->cursor=0;v->until=v->repeat=0;
        memset(v->phase,0,sizeof v->phase);memset(v->grain,0,sizeof v->grain);
    }
    if(id==16)return pp_dub(v,x);
    if(id==91)return pp_harmonize(v,x);
    if(id==62)return pp_overdub(v,x);
    TsVoiceBank *bank=v->tiles;
    unsigned n,sr=v->rate;
    const TsStereoFrame *src;
    TsStereoFrame y={0};
    int first=!v->age;
    if(bank){
        if(id==160 && (first || trigger)){
            v->start=(unsigned)roundf(a*(bank->count-1));
            if(!first && .5f+.5f*act_random(v)<f)v->start=voice_random(v)%bank->count;
            v->cursor=0;
        }
        unsigned tile=id==160?v->start%bank->count:0;
        n=bank->size[tile];sr=bank->rate[tile];src=bank->frames+bank->start[tile];
    }else{
        n=(unsigned)fmax(16,sr*(id==166?.087:id==148?.18:.32));
        unsigned page=(v->written/n)&1;
        v->ring[page*n+v->written%n]=x;
        first=v->written==n;v->written++;
        if(v->written<=n)return y;
        src=v->ring+(1-page)*n;
    }
    double base=sr/(n*(double)v->rate);
    if(id==77 || id==79)return pp_cloud_read(v,src,n,sr,a,b,c,d,e,f);
    if(id==109){
        float gain[]={a,b,c,d};
        for(unsigned i=0;i<4;i++){
            int multi=bank && bank->count>1;
            unsigned j=multi?i%bank->count:0;
            double step=multi?bank->rate[j]/((double)bank->size[j]*v->rate):base*4;
            TsStereoFrame z=multi?pp_read(bank->frames+bank->start[j],bank->size[j],v->phase[i]):
                                  pp_read(src,n,(i+v->phase[i])*.25);
            v->phase[i]=pp_wrap(v->phase[i]+step*exp2(4*e-2+(i-1.5)*f*.6));
            y.l+=gain[i]*z.l*.46f;y.r+=gain[i]*z.r*.46f;
        }
        return y;
    }
    if(id==148){
        float sweep=c*.28f*pp_wave(v,2,c*3);
        for(int j=0;j<2;j++){
            float row=31*fminf(1,fmaxf(0,(j?b:a)+sweep));
            double p=pp_phase(v->phase+j,pp_hz(j?e:d),v->rate);
            int i=(int)row;
            TsStereoFrame s=pp_read(src,n,(i+p)/32),t=pp_read(src,n,((i+1)%32+p)/32);
            y.l+=pp_lerp(s.l,t.l,row-i)*(j?f:1-f);y.r+=pp_lerp(s.r,t.r,row-i)*(j?f:1-f);
        }
        return y;
    }
    if(id==166){
        for(int j=0;j<2;j++){
            double period=1/fmax(.15,pp_rate(a)*(1+(j?.79:-.79)*c));
            double window=fmin(1,period*sr/n);
            float speed=pp_follow(v->level+j,(4*b-2)*(1+(j?.8f:-.8f)*d),.18f*e,.18f*e,sr);
            double phase=v->phase[j];
            TsStereoFrame t=pp_read(src,n,window*phase);
            float fade=pp_fade(phase,f*.49f);
            if(j)y.r=t.r*fade;else y.l=t.l*fade;
            v->phase[j]=pp_wrap(phase+base*speed/window);
        }
        return y;
    }
    double start=a,span=fmax(.002,b),speed=4*c-2;
    float gain=1;
    if(id==92 || id==146 || id==169){
        unsigned steps=id==146?1+(unsigned)roundf(15*f):1+(unsigned)roundf(5*(id==92?e:c));
        if(first || trigger){
            float chance=.5f+.5f*act_random(v);
            v->repeat=first || reset?0:(v->repeat+1)%steps;
            if((id==146 && chance<c) || (id==92 && chance<f))v->repeat=voice_random(v)%steps;
            v->hold=id==169 && !first && chance>e;
            v->shuttle_flip=id==169 && .5f+.5f*act_random(v)<f;
            v->cursor=0;
        }
        if(id==146){span=1;speed=4*e-2;}
        if(id==169)speed=v->shuttle_flip?-1:1;
        span/=steps;start+=span*(v->repeat%steps);
        gain=v->hold?0:pp_fade(v->cursor,.018f);
    }else if(id==171){
        if(first || (trigger && .5f+.5f*act_random(v)<e)){
            v->prev=act_random(v);v->cursor=0;
        }
        start+=f*v->prev*.5;speed=exp2(4*c-2);
        gain=pp_fade(v->cursor,.074f);
    }else if(id==160){
        start=0;span=1;speed=exp2(4*c-2);
    }else if(id==140){
        float ramp=(float)fmin(1,fmin(v->cursor/fmax(.0001,d),(1-v->cursor)/fmax(.0001,e)));
        gain=powf(ramp,.25f+3*f);
    }else if(id==43){
        start+=v->prev;gain=pp_fade(v->cursor,.42f*f);
    }else if(id==168){
        start+=d*.23*pp_wave(v,0,.045f+1.6f*d);
    }
    y=pp_read(src,n,start+span*v->cursor);
    v->cursor+=base*speed/span;
    if(id==43 && (v->cursor<0 || v->cursor>=1)){
        unsigned chunks=1+(unsigned)roundf(31*e);
        v->prev=.5f+.5f*act_random(v)<d?(voice_random(v)%chunks)/(float)chunks:0;
    }
    v->cursor=pp_wrap(v->cursor);
    if(id==146 || id==160 || id==150){
        int update=v->age%(1+(unsigned)(32*d*d))==0;
        if(update){v->dc[0]=y.l;v->dc[1]=y.r;}
        y.l=v->dc[0];y.r=v->dc[1];
    }
    if(id==160){
        y.l=pp_lp(v->filter,y.l,pp_cut(e),v->rate);y.r=pp_lp(v->filter+1,y.r,pp_cut(e),v->rate);
    }else if(id==150){
        float quant=exp2f(14-12*d);
        y.l=pp_lp(v->filter,tanhf(roundf(y.l*quant)/quant*(1+10*e)),pp_cut(f),v->rate);
        y.r=pp_lp(v->filter+1,tanhf(roundf(y.r*quant)/quant*(1+10*e)),pp_cut(f),v->rate);
    }else if(id==168){
        float cutoff=pp_cut(.51f+.42f*pp_wave(v,1,.21f+2*d));
        y.l=pp_section(v->state1[0][0],tanhf(y.l*(1+14*e)),cutoff,f,1,v->rate);
        y.r=pp_section(v->state1[1][0],tanhf(y.r*(1+14*e)),cutoff,f,1,v->rate);
    }
    return (TsStereoFrame){y.l*gain,y.r*gain};
}
