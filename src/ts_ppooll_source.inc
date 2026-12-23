/* ppooll source cards. Frequency controls are normalized logarithmically.
   The percussion clock can stop completely while hit/strike remains live. */
static float pp_blep_saw(double p,float dt)
{
    float y=(float)(2*p-1);
    if(p<dt){float t=p/dt;y-=(2*t-t*t-1);}
    else if(p>1-dt){float t=(p-1)/dt;y-=(2*t+t*t+1);}
    return y;
}
static float pp_saw(CanvasVoice *v,int i,float hz)
{
    float step=fminf(.45f,fmaxf(.000001f,hz/v->rate));
    return pp_blep_saw(pp_phase(&v->phase[i],step*v->rate,v->rate),step);
}
static TsStereoFrame pp_source(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)key;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2],rate=v->rate;
    float hz=pp_hz(a),l=0,r=0;
    if(v->fire){memset(v->phase,0,sizeof v->phase);v->repeat=0;}
    switch(v->act){
    case 25:{
        int signal=(int)roundf(4*b);
        if(pp_trigger(v,hit,pp_rate(d)))v->burst=0;
        float s=pp_wave(v,0,hz);
        if(signal==1)s=(float)(1-4*fabs(v->phase[0]-.5));
        if(signal==2){
            s=0;
            for(int i=0;i<6;i++){
                if(!(v->age%((unsigned)1<<i)))v->level[i]=act_random(v);
                s+=v->level[i]*.27f;
            }
        }
        if(signal==3)s=act_random(v);
        if(signal==4)s*=expf(-(float)v->burst++/(rate*(.001f+.09f*e)));
        l=s*c*sqrtf(1-f);r=s*c*sqrtf(f);break;
    }
    case 130:{
        static const float ratio[]={1,16.f/15,9.f/8,6.f/5,5.f/4,4.f/3,45.f/32,1.5f,8.f/5,5.f/3,9.f/5,15.f/8};
        unsigned n=(unsigned)roundf(24*b);
        if(pp_trigger(v,hit,0) || v->repeat!=n+1){v->burst=0;v->repeat=n+1;}
        float pitch=hz*pp_lerp(exp2f(n/12.f),ratio[n%12]*(1u<<(n/12)),c);
        float t=v->burst++/rate;
        float env=fminf(1,t*220)*expf(-t/(.05f+3*f*f));
        float saw=pp_saw(v,0,pitch);
        if(!v->age)v->phase[2]=.41;
        float s=saw+.37f*(pp_saw(v,1,pitch*.5f)-pp_saw(v,2,pitch*.501f));
        float cutoff=pp_cut(d)*(.23f+.77f*env);
        l=r=env*act_svf(v,0,s,cutoff,e*.87f,0);break;
    }
    case 12:{ /* Rungler. A clocks an eight-bit register sampled from B. */
        float feedback=v->repeat/255.f-.5f;
        double old=v->phase[0];
        float left=pp_saw(v,0,hz*exp2f(4*feedback*c));
        float right=pp_wave(v,1,pp_hz(b)*exp2f(5*feedback*f));
        if(v->phase[0]<old){
            unsigned bit=(right>0)^((v->repeat>>7)&1u);
            v->repeat=((v->repeat<<1)|bit)&255;
        }
        l=act_svf(v,0,.4f*left+.23f*right+.2f*feedback,pp_cut(d),e,0);
        r=act_svf(v,1,.4f*right+.23f*left-.2f*feedback,pp_cut(d),e,0);
        break;
    }
    case 22:case 85:case 110:{
        int cloud=v->act==22,env=v->act==110;
        int voices=env?1+(int)roundf(7*b):8;
        if(env && pp_trigger(v,hit,pp_rate(c)))v->writer=0;
        v->writer+=1./rate;
        for(int i=0;i<voices;i++){
            float pitch,pan,amp,t=i/7.f;
            if(cloud){
                float travel=voice_sine(v,v->writer*(.013+.75*c*c)*(1+i*.17)+i*.39);
                pitch=hz*exp2f(b*(2.6f*t+f*travel));
                pan=d*voice_sine(v,i*.73+v->writer*(.03+.33*c));
                amp=(1-e*t)*(.55f+.43f*voice_sine(v,i*.21+v->writer*(.12+.33*c)));
            }else if(env){
                float age=(float)v->writer-t*.42f;
                float u=fmaxf(0,age-(.002f+.6f*d*d));
                amp=fminf(1,fmaxf(0,age)/(.002f+.6f*d*d))*expf(-u/(.012f+1.8f*e*e));
                pan=(i%2?1:-1)*f;pitch=hz*(i+1);
            }else{
                if(!(v->age%512))v->level_target[i]=act_random(v);
                v->level[i]+=(v->level_target[i]-v->level[i])*v->smooth;
                pitch=hz*powf(i+1,.45f+1.1f*b)*exp2f(.18f*v->level[i]*f);
                amp=exp2f((c-.5f)*6*t)*(i%2?1-d:d);pan=(i%2?1:-1)*e;
            }
            float partial=pp_wave(v,i,pitch)*amp*fminf(1,fmaxf(0,4.5f-10*pitch/rate))*.18f;
            l+=partial*(1-pan);r+=partial*(1+pan);
        }
        break;
    }
    case 34:{
        float carrier=hz*exp2f((e-.5f)/6);
        float mod=pp_wave(v,1,carrier*(.125f+7.875f*b))*c*c*2;
        double phase=pp_phase(v->phase,carrier,rate);
        l=voice_sine(v,phase+mod)*pp_lerp(.65f,x.l,d);
        r=voice_sine(v,phase+mod*(1+.2f*f))*pp_lerp(.65f,x.r,d);
        break;
    }
    case 38:{
        if(x.l>0 && v->prev<=0){
            if(v->until>2 && v->until<(unsigned)rate)v->energy[0]=rate/v->until;
            v->until=0;
        }
        if(v->until<(unsigned)rate)++v->until;
        v->prev=x.l;
        hz=pp_lerp(hz,v->energy[0],e);
        for(int i=0;i<4;i++){
            float div=1+roundf(b*8)+i*(1+roundf(c*5)),pan=f*(i%2?1:-1);
            float s=pp_saw(v,i,hz/div);
            s=pp_lerp(s,voice_sine(v,v->phase[i]),d)*.22f;
            l+=s*(1-pan);r+=s*(1+pan);
        }
        break;
    }
    case 65:case 70:{
        int fold=v->act==70;
        double old=v->phase[0],p=pp_phase(v->phase,hz*exp2f(v->prev*d),rate);
        if(p<old)v->prev=act_random(v)*.35f;
        for(int j=0;j<2;j++){
            double t=p+(j?f:0);t-=floor(t);
            float value;
            if(fold){
                float pivot=.04f+.92f*c;
                double z=t<pivot?.5*t/pivot:.5+.5*(t-pivot)/(1-pivot);
                value=voice_sine(v,z*(1+roundf(7*b)));
            }else{
                value=pp_lerp(voice_sine(v,t),1-4*fabs(t-.5),b);
                value=tanhf(value*(1+14*c*c));
            }
            value*=pp_lerp(.62f,j?x.r:x.l,e);
            if(j)r=value;else l=value;
        }
        break;
    }
    case 87:{
        float freq=hz*exp2f(.075f*d*pp_wave(v,1,.1f+12*e));
        double p=pp_phase(v->phase,freq,rate);
        float shape=voice_sine(v,.5*p),window=expf(-26*c*c*shape*shape);
        for(int j=0;j<2;j++){
            float center=pp_cut(b)*(1+(j?1:-1)*.11f*f);
            float ratio=fminf(.4f*rate,center)/freq;
            int h=(int)ratio;
            float s=pp_lerp(voice_sine(v,h*p),voice_sine(v,(h+1)*p),ratio-h)*window;
            if(j)r=s;else l=s;
        }
        break;
    }
    case 111:{
        int divisions=1+(int)roundf(35*b);
        float base=hz*exp2f(roundf(24*c-12)/divisions+(d-.5f)/6);
        float gain=.7f*(1-f*.5f*(1+pp_wave(v,2,3.7f)));
        l=gain*pp_wave(v,0,base*(1-e*.015f));r=gain*pp_wave(v,1,base*(1+e*.015f));break;
    }
    case 97:case 135:case 144:case 161:case 174:{
        if(pp_trigger(v,hit,pp_rate(b))){
            v->burst=0;v->prev=1;memset(v->phase,0,sizeof v->phase);
        }
        float t=v->burst/rate;
        if(v->burst<rate*60)++v->burst;
        v->prev*=expf(-1/(rate*(.008f+c*c*(v->act==161?4.f:.65f))));
        if(v->prev<1e-10f)v->prev=0;
        float env=v->prev,s;
        if(v->act==174){
            float body=.6f*pp_wave(v,0,hz)+.4f*pp_wave(v,1,1.57f*hz);
            float noise=act_random(v);
            float fizz=noise-pp_lp(v->filter,noise,pp_cut(1-e),rate);
            l=r=env*(pp_lerp(body,fizz,d)+f*expf(-t*600)*noise);
        }else if(v->act==135){
            float u=fminf(1,t*hz/(1+64*c*c));
            float w=voice_sine(v,.5*u);
            s=w*w*pp_lerp(pp_wave(v,0,hz),pp_saw(v,1,hz),d);
            l=r=act_svf(v,0,s,hz*(.02f+e),f,2);
        }else if(v->act==97){
            float w=fminf(1,t/(.0002f+.025f*d));
            s=pp_wave(v,0,hz*(1+e*4*env));
            l=env*w*s;r=env*w*pp_wave(v,1,hz*(1+e*4*env+f*.07f));
        }else if(v->act==144){
            s=pp_wave(v,1,hz*(.4f+e));
            float base=pp_wave(v,0,hz*exp2f(2*d*env+.42f*e*s));
            l=r=env*tanhf((1+9*f)*(base+.24f*s));
        }else{
            for(int j=0;j<5;j++){
                float partial=pp_wave(v,j,hz*(1+j+d*j*j*.16f));
                float w=env*expf(-j*t*2)*(.4f+j*.1f*e);
                l+=partial*w*.5f;r+=partial*w*(j%2?.35f:.56f);
            }
            l+=f*act_svf(v,0,x.l,hz,.98f,1);r+=f*act_svf(v,1,x.r,hz,.98f,1);
        }
        break;
    }
    }
    v->fire=0;
    return (TsStereoFrame){.32f*tanhf(l),.32f*tanhf(r)};
}
