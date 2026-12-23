/* The second stereo signal is the standard Canvas key inlet. These are
   two-speaker versions. Instancing another card gives another pair. */
static void pp_pan_add(TsStereoFrame *y,float s,float p)
{
    p=fmaxf(0,fminf(1,p));
    y->l+=s*sqrtf(1-p);y->r+=s*sqrtf(p);
}
static TsStereoFrame pp_paired(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    float left=.5f*(x.l+x.r),right=.5f*(key.l+key.r);
    unsigned rate=v->rate;
    TsStereoFrame y={0};
    switch(v->act){
    case 68:{
        TsStereoFrame u=pp_spread(x.l,x.r,c*1.5f),w=pp_spread(key.l,key.r,d*1.5f);
        y.l=u.l*e*sqrtf(1-a)+w.l*f*sqrtf(1-b);
        y.r=u.r*e*sqrtf(a)+w.r*f*sqrtf(b);break;
    }
    case 69:
        if(e>=.5f)left=-left;
        if(f>=.5f)right=-right;
        y=(TsStereoFrame){left*a+right*c,left*b+right*d};break;
    case 72:{
        float channels[]={x.l,x.r,key.l*f,key.r*f};
        if(pp_trigger(v,hit,pp_rate(b)) || !v->age)
            for(int j=0;j<4;j++)v->pan_target[j]=act_random(v);
        for(int j=0;j<4;j++){
            float z=pp_follow(v->pan+j,v->pan_target[j],c*c,c*c,rate);
            pp_pan_add(&y,.52f*channels[j],a+z*d*.5f+((j&1)?.22f:-.22f)*e);
        }
        break;
    }
    case 74:
        b=pp_lerp(b,a,e);
        y.l=(x.l*a*sqrtf(1-c)+key.l*b*sqrtf(1-d))*f*1.6f;
        y.r=(x.r*a*sqrtf(c)+key.r*b*sqrtf(d))*f*1.6f;break;
    case 88:{
        float detector=pp_lerp(fabsf(x.l),fmaxf(fabsf(key.l),fabsf(key.r)),f);
        float gate=pp_follow(v->energy,detector>a*a?1:0,.102f*b*b,.006f+c*c,rate);
        pp_write(v,1,0,x.l,x.r);
        y=pp_tap(v,1,0,1+.102f*b*b*e*rate);
        float amp=d>.5f?1-gate:gate;
        y.l*=amp;y.r*=amp;v->written++;break;
    }
    case 131:{
        float angle=(a-.5f)*3.141593f;
        double orbit=pp_phase(v->phase,.84f*c*c,rate);
        angle+=6.283185f*orbit*(1-d)+d*3.14f*voice_sine(v,orbit);
        float scale=1/(.22f+.78f*e);
        pp_pan_add(&y,left,.5f+.5f*scale*sinf(angle-b));
        pp_pan_add(&y,right*f,.5f+.5f*scale*sinf(angle+b));break;
    }
    default:{
        int pulse=pp_trigger(v,hit,pp_rate(e));
        float out[2]={0};
        for(int ch=0;ch<2;ch++){
            float u=ch?x.r:x.l,w=ch?key.r:key.l;
            switch(v->act){
            case 29:
                for(int i=0;i<8;i++){
                    float hz=64.f*(1<<i);
                    float s=pp_section(v->state1[ch][i],u*d*2,hz,.59f,1,rate);
                    float target=pp_section(v->state2[ch][i],w*e*2,hz,.59f,1,rate);
                    float mag=pp_follow(&v->d1[i][ch],fabsf(s),.002f,.01f+c*.32f,rate);
                    float ref=pp_follow(&v->d2[i][ch],fabsf(target),.002f,.01f+c*.32f,rate);
                    float gain=fminf(1+15*f,ref/(mag+.0002f+.05f*b*b));
                    out[ch]+=s*pp_lerp(1,gain,a);
                }
                break;
            case 84:{
                u=u*2*b+2*d-1;w*=2*c;
                float ops[]={u+w,u-w,u*w,u/copysignf(fmaxf(.03125f,fabsf(w)),w),
                             fminf(u,w),fmaxf(u,w),fabsf(u-w)};
                float s=ops[(int)roundf(6*a)];
                s*=s<0?2-2*e:2*e;
                out[ch]=pp_lerp(s,tanhf(s),f);break;
            }
            case 98:{
                int edge=v->dc[ch]<=0 && w>0;
                v->dc[ch]=w;
                if(!v->age || (f>.5f?edge:e<=.001f || pulse)){
                    float steps=1+roundf(a*24),span=.5f+3.5f*b,offset=c-.5f;
                    v->level[ch]=(roundf((span*u-offset)*steps)/steps+offset)/span;
                }
                out[ch]=pp_follow(v->filter+ch,v->level[ch],.15f*d*d,.15f*d*d,rate);break;
            }
            case 107:{
                float ramp=.45f*c*c;
                float t=pp_follow(v->filter+ch,(ch?pp_lerp(b,a,f):a)>.5f?1:0,ramp,ramp,rate);
                out[ch]=pp_lerp(u*d,w*e,t);break;
            }
            case 149:{
                float signal=pp_lerp(u,w,e);
                float lo=pp_section(v->state1[ch][0],signal,190,.3f,0,rate);
                float hi=pp_section(v->state1[ch][1],signal,2300,.3f,2,rate);
                float delta=lo*(2*b-1)+(signal-lo-hi)*(2*c-1)+hi*(2*d-1);
                out[ch]=tanhf(((u+(1-e)*delta)*sqrtf(1-a)+(w+e*delta)*sqrtf(a))*(1+2*f));
                break;
            }
            }
        }
        y=(TsStereoFrame){out[0],out[1]};break;
    }
    }
    y.l=fminf(3,fmaxf(-3,y.l));y.r=fminf(3,fmaxf(-3,y.r));
    return y;
}
