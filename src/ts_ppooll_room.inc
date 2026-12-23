/* Disjoint lines share a frame clock. Each line wraps locally, so one
   head can never interpolate samples from the neighbouring line. */
static TsStereoFrame pp_tap(CanvasVoice *v,int lines,int i,double delay)
{
    unsigned n=v->size/lines;
    return voice_lerp(v->ring+i*n,n,(double)(v->written%n)-fmin(n-1,fmax(1,delay)));
}
static void pp_write(CanvasVoice *v,int lines,int i,float l,float r)
{
    unsigned n=v->size/lines;
    v->ring[i*n+v->written%n]=(TsStereoFrame){l,r};
}
static TsStereoFrame pp_spread(float l,float r,float width)
{
    float mid=.5f*(l+r),side=.5f*(l-r)*width;
    return (TsStereoFrame){mid+side,mid-side};
}
/* Two complementary windows join the wrap on a continuously moving head.
   A stationary delay is the special case speed == 1. */
static TsStereoFrame pp_shift(CanvasVoice *v,int lines,int line,int index,
                              float start,float span,float speed)
{
    float p=pp_phase(&v->phase[index],(1-speed)*v->rate/fmaxf(4,span),v->rate);
    float q=p<.5f?p+.5f:p-.5f,m=fabsf(2*p-1);
    TsStereoFrame x=pp_tap(v,lines,line,start+p*span),y=pp_tap(v,lines,line,start+q*span);
    return (TsStereoFrame){pp_lerp(x.l,y.l,m),pp_lerp(x.r,y.r,m)};
}
static TsStereoFrame pp_comb_room(CanvasVoice *v,TsStereoFrame x)
{
    static const int length[]={1116,1188,1277,1356,1422,1491,1557,1617,556,441,341,225};
    int freeze=v->aux[0]>.5f;
    float l=0,r=0,g=freeze?1:.67f+.309f*v->a,k=freeze?1:1-.95f*v->b;
    for(int i=0;i<12;i++){
        double samples=length[i]*v->rate/44100.;
        float a=pp_tap(v,12,i,round(samples)).l;
        float b=pp_tap(v,12,i,round(samples+.00052*v->rate)).r;
        if(i<8){
            float *z=v->d1[i];
            z[0]+=k*(a-z[0]);z[1]+=k*(b-z[1]);
            float u=g*z[0],w=g*z[1];
            if(!freeze){u=tanhf(u+x.l*.24f);w=tanhf(w+x.r*.24f);}
            pp_write(v,12,i,u,w);
            l+=a*.28f;r+=b*.28f;
        }else{
            float coeff=.72f*v->aux[1];
            float u=a-coeff*l,w=b-coeff*r;
            pp_write(v,12,i,l+coeff*u,r+coeff*w);
            l=u;r=w;
        }
    }
    float level=.25f+2*v->aux[2];
    return pp_spread(l*level,r*level,v->c);
}
static TsStereoFrame pp_diffuse_room(CanvasVoice *v,TsStereoFrame x,unsigned hit)
{
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    int hall=v->act==42,reverse=v->act==157,random=v->act==159,trail=v->act==172;
    float delay=1+v->rate*(hall?f:reverse?d:0)*.2f;
    TsStereoFrame input=pp_tap(v,5,4,delay);
    if(reverse){
        TsStereoFrame y=pp_shift(v,5,4,6,delay,.31f*v->rate,-1);
        input.l=pp_lerp(input.l,y.l,f);input.r=pp_lerp(input.r,y.r,f);
    }
    pp_write(v,5,4,x.l,x.r);
    if(random && (pp_trigger(v,hit,pp_rate(d)) || !v->age))
        for(int i=0;i<4;i++)v->pan_target[i]=act_random(v);
    float l=0,r=0,values[4],sum=0,feedback=.38f+.604f*(hall?a:random?f:b);
    for(int i=0;i<4;i++){
        float wobble=(reverse || trail)?e*.003f*pp_wave(v,i,.24f+.17f*i):0;
        float time=(.013f+.115f*(hall?b:a))*(1+i*.163f)+wobble;
        TsStereoFrame t=pp_tap(v,5,i,time*v->rate);
        float y=t.l;
        if(random){
            float scatter=pp_lp(v->pan+i,v->pan_target[i],4,v->rate);
            y=pp_section(v->state1[0][i],y,pp_hz(b)*exp2f(scatter*e*3),c,1,v->rate);
        }else if(trail){
            y-=pp_lp(v->bp+i,y,20*exp2f(6*c),v->rate);
            y=pp_lp(v->level+i,y,250*exp2f(6*d),v->rate);
        }else y=pp_lp(v->level+i,y,200*exp2f(6*(1-c)),v->rate);
        values[i]=y;sum+=y;
        l+=i&1?-y:y;r+=i&2?-y:y;
    }
    for(int i=0;i<4;i++){
        float sample=(i&1?input.r:input.l)*(i<2?.72f:-.35f);
        pp_write(v,5,i,tanhf(sample+feedback*(values[i]-.5f*sum)),0);
    }
    if(hall){l+=e*input.l;r+=e*input.r;}
    return pp_spread(l*.52f,r*.52f,hall?d:trail?f:1);
}
static TsStereoFrame pp_record_fx(CanvasVoice *v,TsStereoFrame x,unsigned hit)
{
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2],rate=v->rate;
    int id=v->act;
    float time=.009f+.82f*a*a,feedback=f,degrade=e,diffuse=0;
    float hz=pp_hz(b);
    if(id==152){
        static const int steps[]={1,2,3,5,7,12};
        int step=steps[(int)roundf(5*b)];
        hz=20*exp2f(step*roundf(a*84/step)/12);
        time=8/hz;feedback=e;degrade=f;diffuse=d;
    }else if(id==153){
        if(pp_trigger(v,hit,pp_rate(f)) || !v->age)v->prev=act_random(v);
        hz=pp_hz(a)*exp2f(v->prev*b*2);
        time=10/hz;feedback=e;degrade=.44f*b;
    }else if(id==154)diffuse=d;
    TsStereoFrame read=(id==151 || id==155)?pp_shift(v,2,0,0,2,rate*time,4*b-1):
                                            pp_tap(v,2,0,time*rate);
    TsStereoFrame diff=pp_tap(v,2,1,rate*.00692f);
    float out[2],next[2],allpass[2];
    for(int ch=0;ch<2;ch++){
        float in=ch?x.r:x.l,y=ch?read.r:read.l,z=ch?diff.r:diff.l;
        float s=in+feedback*y*.94f;
        switch(id){
        case 151:
            s=fminf(1,fmaxf(-1,s*(1+8*c)));
            s=pp_lerp(s,voice_sine(v,s*(.25f+d)),d);break;
        case 152:{
            s=pp_section(v->state1[ch][0],s,hz,c,1,v->rate);
            float env=pp_follow(&v->energy[ch],fabsf(s),.005f,.13f,v->rate);
            s*=.22f/(.035f+env);break;
        }
        case 153:
            s=pp_section(v->state1[ch][0],s,hz,.73f,1,v->rate);
            s=pp_lp(v->filter+ch,tanhf(s*(1+18*c)),pp_cut(d),v->rate);break;
        case 154:s=pp_section(v->state1[ch][0],s,hz,c,1,v->rate);break;
        case 155:
            s=pp_section(v->state1[ch][0],s,pp_hz(c),.67f,1,v->rate);
            s=voice_sine(v,tanhf(s*(1+13*d))*(.25f+d));break;
        }
        if(v->age%(1+(unsigned)(degrade*degrade*32))==0){
            float steps=exp2f(15-12*degrade);
            v->dc[ch]=roundf(s*steps)/steps;
        }
        float ap=z-.68f*diffuse*y;
        allpass[ch]=y+.68f*diffuse*ap;
        out[ch]=pp_lerp(y,ap,diffuse);next[ch]=tanhf(v->dc[ch]);
    }
    pp_write(v,2,0,next[0],next[1]);pp_write(v,2,1,allpass[0],allpass[1]);
    return (TsStereoFrame){out[0],out[1]};
}
static TsStereoFrame pp_room(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)key;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2],rate=v->rate;
    TsStereoFrame y={0};
    switch(v->act){
    case 24:{
        float times[]={a,b,c},returns[]={d,e,f};
        for(int i=0;i<3;i++){
            double frames=round(rate*(.003f+.995f*times[i]*times[i]));
            TsStereoFrame t=pp_tap(v,3,i,frames);
            float k=returns[i]>.997f?1:returns[i];
            pp_write(v,3,i,pp_lerp(x.l,t.l,k),pp_lerp(x.r,t.r,k));
            y.l+=t.l*(.62f-.23f*i);y.r+=t.r*(.16f+.23f*i);
        }
        break;
    }
    case 37:y=pp_comb_room(v,x);break;
    case 42:case 157:case 159:case 172:y=pp_diffuse_room(v,x,hit);break;
    case 78:{
        double span=rate*(.02f+1.85f*a*a);
        for(int i=0;i<8;i++){
            float t=(i+1)*.125f;
            TsStereoFrame tap=pp_tap(v,1,0,span*pp_lerp(t,t*t,b));
            float pan=(i&1?e:-e)*.9f;
            y.l+=tap.l*.16f*(1-pan);y.r+=tap.r*.16f*(1+pan);
        }
        TsStereoFrame last=pp_tap(v,1,0,round(span));
        if(f>.5f)pp_write(v,1,0,last.l,last.r);
        else pp_write(v,1,0,tanhf(x.l+c*pp_lp(v->filter,y.l,pp_cut(1-d),v->rate)),
                           tanhf(x.r+c*pp_lp(v->filter+1,y.r,pp_cut(1-d),v->rate)));
        break;
    }
    case 151:case 152:case 153:case 154:case 155:y=pp_record_fx(v,x,hit);break;
    case 156:{
        float span=(.02f+1.82f*a*a)*rate;
        TsStereoFrame u=pp_shift(v,1,0,0,2,span,4*b-2),w=pp_shift(v,1,0,1,2,span,4*c-2);
        y.l=pp_lerp(w.l,u.l,(1+f)*.5f);y.r=pp_lerp(u.r,w.r,(1+f)*.5f);
        pp_write(v,1,0,tanhf(x.l+d*pp_lp(v->filter,y.l,pp_cut(e),v->rate)),
                       tanhf(x.r+d*pp_lp(v->filter+1,y.r,pp_cut(e),v->rate)));
        break;
    }
    case 158:{
        if(pp_trigger(v,hit,pp_rate(c)) || !v->age)v->prev=act_random(v);
        float z=pp_lp(v->filter,v->prev,1+150*(1-f)*(1-f),v->rate);
        y=pp_tap(v,1,0,rate*(.002f+.81f*a*a)*(1+.94f*z*b));
        pp_write(v,1,0,tanhf(2*e*x.l+d*y.r),tanhf(2*e*x.r+d*y.l));break;
    }
    case 162:{
        if(pp_trigger(v,hit,0))v->burst=(unsigned)(.016f*rate);
        float impulse=v->burst?act_random(v)*f*.31f:0;
        if(v->burst)--v->burst;
        float sum=0,delayed[8];
        for(int i=0;i<8;i++){
            float hz=pp_hz(a)*(1+e*i*.33f)*(1+.032f*d*pp_wave(v,i,(i+1)*.17f*d));
            float value=pp_tap(v,8,i,rate/hz).l;
            delayed[i]=pp_lp(v->level+i,value,pp_cut(1-.67f*c),v->rate);sum+=delayed[i];
        }
        for(int i=0;i<8;i++){
            float mix=.25f*sum-delayed[i];
            float drive=(i&1?x.l:x.r)*.27f+impulse*(i&2?-1:1);
            pp_write(v,8,i,tanhf(drive+mix*(.33f+.73f*b)),0);
            y.l+=delayed[i]*(i&1?.11f:.33f);y.r+=delayed[i]*(i&1?.33f:.11f);
        }
        break;
    }
    case 173:{
        if(pp_trigger(v,hit,pp_rate(b))){
            v->burst=0;
            for(int j=0;j<4;j++)v->level[j]=(!j || .5f+.5f*act_random(v)<c)?1:0;
        }
        float env=expf(-(float)v->burst++/(rate*(.012f+e*e*1.6f)));
        for(int i=0;i<4;i++){
            float hz=pp_hz(a)*(i+1),weight=env*v->level[i]*.24f/(1+i*.4f);
            y.l+=pp_wave(v,2*i,hz*(1-.027f*d))*weight;
            y.r+=pp_wave(v,2*i+1,hz*(1+.027f*d))*weight;
        }
        TsStereoFrame tail=pp_tap(v,1,0,rate*.75f/fmaxf(.6f,pp_rate(b)));
        y.l+=tail.r*f*.76f;y.r+=tail.l*f*.76f;
        pp_write(v,1,0,tanhf(y.l),tanhf(y.r));break;
    }
    case 165:{
        float l=pp_tap(v,1,0,rate*(.006f+a*a)).l,r=pp_tap(v,1,0,rate*(.006f+c*c)).r;
        if(v->age%(1+(int)(26*e*e))==0){v->dc[0]=l;v->dc[1]=r;}
        y.l=pp_section(v->state1[0][0],v->dc[0],pp_cut(b),.6f,0,v->rate);
        y.r=pp_section(v->state1[1][0],v->dc[1],pp_cut(d),.6f,0,v->rate);
        pp_write(v,1,0,tanhf(x.l+y.r*f),tanhf(x.r+y.l*f));break;
    }
    }
    v->written++;
    return (TsStereoFrame){2*tanhf(.5f*y.l),2*tanhf(.5f*y.r)};
}
