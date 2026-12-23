/* TPT state variable sections with unity peak band output. The integrators
   are independent per band and channel, including during live modulation. */
static float pp_section(float z[2],float x,float hz,float q,int mode,unsigned rate)
{
    float g=tanf(3.14159265f*fminf(.435f,hz/rate)),k=2-1.988f*q;
    float band=(z[0]+g*(x-z[1]))/(1+g*(k+g));
    float low=z[1]+g*band;
    z[0]=2*band-z[0];z[1]=2*low-z[1];
    for(int j=0;j<2;j++){
        if(!isfinite(z[j]) || fabsf(z[j])<1e-19f)z[j]=0;
        z[j]=fmaxf(-48,fminf(48,z[j]));
    }
    return mode==0?low:mode==1?k*band:mode==2?x-low-k*band:x-k*band;
}
static float pp_follow(float *z,float x,float rise,float fall,unsigned rate)
{
    float seconds=x>*z?rise:fall;
    *z+=(x-*z)/(1+rate*seconds);
    if(fabsf(*z)<1e-19f)*z=0;
    return *z;
}
static float pp_fold(float x)
{return 1-fabsf(x+1-4*floorf(.25f*(x+1))-2);}
static TsStereoFrame pp_sculpt(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)key;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    float peak=fmaxf(fabsf(x.l),fabsf(x.r)),out[2]={0};
    unsigned rate=v->rate;
    float motion=v->act==5?pp_phase(v->phase,pp_rate(d),rate):0;
    if(v->act==177){
        float old=v->prev;
        v->prev=pp_follow(v->energy,peak,.0003f,.05f,rate);
        if((old<=a*a && v->prev>a*a) || pp_trigger(v,hit,pp_rate(c))){
            v->burst=0;v->filter[0]=.2f+.8f*fminf(1,peak*4);
            v->filter[1]=160+620*(1+act_random(v));
        }
        v->burst++;
    }
    if(v->act==126){
        float bands[2][3],threshold[]={a,b,c};
        for(int ch=0;ch<2;ch++){
            float in=ch?x.r:x.l;
            bands[ch][0]=pp_section(v->state1[ch][0],in,200,.31f,0,rate);
            bands[ch][2]=pp_section(v->state1[ch][1],in,2000,.31f,2,rate);
            bands[ch][1]=in-bands[ch][0]-bands[ch][2];
        }
        for(int i=0;i<3;i++){
            float level=fmaxf(fabsf(bands[0][i]),fabsf(bands[1][i]));
            float env=pp_follow(&v->energy[i],level,.002f,.02f+e*e,rate);
            float top=exp2f(7*(threshold[i]-1));
            float gain=(1+3*f)*(env>top?powf(top/env,.96f*d):1);
            for(int ch=0;ch<2;ch++)out[ch]+=bands[ch][i]*gain;
        }
        return (TsStereoFrame){2*tanhf(.5f*out[0]),2*tanhf(.5f*out[1])};
    }
    for(int ch=0;ch<2;ch++){
        float in=ch?x.r:x.l,y=0;
        float (*z)[2]=v->state1[ch];
        switch(v->act){
        case 5:{
            float prior=0;
            for(int i=0;i<4;i++){
                float hz=pp_cut(a)*exp2f(b*3*i);
                float split=i==3?in:pp_section(z[i],in,hz,.3f,0,rate);
                float gain=1+c*voice_sine(v,motion+e*i+f*ch);
                y+=(split-prior)*gain;prior=split;
            }
            break;
        }
        case 31:case 82:{
            int loop=v->act==31;
            float input=loop?in+v->dc[ch]*d*1.8f:in;
            float detector=loop?fabsf(input):pp_lerp(fabsf(input),peak,f);
            float avg=pp_lp(&v->energy[ch],detector,1/(.005f+2*c*c),rate);
            float gain=fminf(24,(.006f+.49f*a*a)/fmaxf(avg,.002f+.3f*b*b));
            if(!v->age)v->level[ch]=1;
            y=input*pp_follow(&v->level[ch],gain,loop?.01f:.25f*d*d,loop?.025f:e*e*.3f,rate);
            if(loop)v->dc[ch]=y=tanhf(2*pp_section(z[0],y,pp_cut(e),f,1,rate));
            break;
        }
        case 32:case 103:case 125:case 142:{
            static const float plate[]={1,2.71f,4.12f,5.43f,7.91f,9.04f,12.5f,14.31f};
            int count=v->act==125?4:8;
            float gains[]={c,d,e,f};
            for(int i=0;i<count;i++){
                float partial=i+1,q=.6f,amp=1,pan=0;
                if(v->act==32){
                    partial=exp2f(i*b);q=c;pan=e;
                    amp=(1+f*voice_sine(v,.38*i))*(1+(d-.5f)*(i-3.5f)*.5f);
                }else if(v->act==103){
                    partial*=exp2f((b-.5f)*i*.33f+f*voice_sine(v,.61*i)*.47f);
                    q=.64f+c*.36f;pan=e;amp=exp2f((d-.5f)*i*.52f);
                }else if(v->act==125){q=b;amp=gains[i]*2;}
                else{
                    partial=pp_lerp(partial,plate[i],e)*(1+i*(b-.5f)*.2f);
                    q=.7f+.3f*c/(1+d*i*.11f);pan=f;amp=2/(1+d*i);
                }
                float hz=pp_hz(a)*partial;
                if(hz>=rate*.44f)continue;
                float band=pp_section(z[i],in,hz,q,1,rate);
                y+=band*amp*(1+((i^ch)&1?pan:-pan))*(.29f+.75f*q);
            }
            break;
        }
        case 133:case 137:case 139:{
            float hz=pp_cut(a),q=b,gain=exp2f((c-.5f)*4),mix=e,num=f;
            int mode=(int)roundf(4*d);
            y=in;
            if(v->act==137){
                float driven=in*(1+12*a);
                y=pp_lerp(tanhf(driven),driven-2*floorf(.5f*(driven+1)),b);
                hz=pp_cut(c);q=d;mode=f<.33f?0:f<.67f?1:4;num=e;gain=mix=1;
            }else if(v->act==139){
                float env=pp_follow(&v->energy[ch],peak,.004f,.16f,rate);
                hz=pp_cut(fminf(1,a+b*fminf(1,env*8*c)));q=.24f+.49f*d;
                mode=f>.5f?4:0;num=e;gain=mix=1;
            }
            for(int i=0;i<=roundf(3*num);i++){
                int filter=mode==4?2:mode==2?1:mode;
                float filtered=pp_section(z[i],y,hz,q*.83f,filter,rate);
                y=pp_lerp(y,mode==2?y+(gain-1)*filtered:gain*filtered,mix);
                if(fabsf(y)>2)y=2*tanhf(.5f*y);
            }
            break;
        }
        case 136:{
            float s=in*(1+16*b)+2*c-1;
            if(s<0)s*=1+3*d;
            float h=fmaxf(-1,fminf(1,s));
            float curve[]={tanhf(s),voice_sine(v,s*.16),pp_fold(s),h*(3-4*h*h),2*fabsf(h)-1,h};
            int i=(int)fminf(4,5*a);
            y=pp_lerp(curve[i],curve[i+1],5*a-i);
            y-=pp_lp(&v->dc[ch],y,10,rate);
            y=pp_lp(&v->filter[ch],pp_lerp(y,h,e),pp_cut(f),rate);break;
        }
        case 147:{
            float wow=pp_wave(v,ch,.49f+.07f*ch)*e;
            float s=tanhf(in*(1+5*a)+act_random(v)*c*.07f);
            if(voice_random(v)<(unsigned)(d*9200))s+=act_random(v)*.36f;
            v->phase[2+ch]+=(1+.13f*wow)/(1+32*b*b);
            if(!v->age || v->phase[2+ch]>=1){
                v->phase[2+ch]-=floor(v->phase[2+ch]);
                float steps=exp2f(15-12*b);v->prev=roundf(s*steps)/steps;
                v->dc[ch]=v->prev;
            }
            y=pp_lp(&v->filter[ch],v->dc[ch],pp_cut(f),rate);break;
        }
        case 176:{
            float env=pp_follow(&v->energy[ch],peak,.001f,.09f,rate);
            float hz=pp_cut(a)*(1+e*env*4)*(1+(ch?.06f:-.06f)*f);
            y=pp_section(z[0],in+d*.2f*act_random(v),hz,b,1,rate);
            y=tanhf((1+14*c)*y);break;
        }
        case 177:{
            float t=v->burst/(float)rate,env=v->filter[0]*expf(-t/(.006f+.7f*f));
            if(v->age%(1+(int)(b*31))==0)v->dc[ch]=in;
            for(int j=0;j<3;j++){
                float u=t*v->filter[1]*(1+d*(j*2+ch)*.04f);
                float sine=voice_sine(v,u);
                y+=env*b*pp_lerp(sine,sine/(1+u*.2f),e)*.23f;
            }
            y+=v->dc[ch]*(1-.85f*b);break;
        }
        }
        out[ch]=fabsf(y)>1?copysignf(1+tanhf(fabsf(y)-1),y):y;
    }
    return (TsStereoFrame){out[0],out[1]};
}
