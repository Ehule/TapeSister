/* First-order soundfields use two stereo cables in ACN/SN3D order.
   Keep all paths linear to preserve cancellation between matched pairs. */
typedef struct {float w,y,z,x;} PpField;
static TsStereoFrame pp_pair(PpField p,float high)
{return high>.5f?(TsStereoFrame){p.z,p.x}:(TsStereoFrame){p.w,p.y};}
static TsStereoFrame pp_convert(TsStereoFrame a,TsStereoFrame b,int mode,int high)
{
    /* Express the intermediate in the contribution's FuMa orientation. */
    float w=a.l,x=a.r,y=b.l,z=b.r;
    if(mode<2){
        w=.5f*(a.l+a.r+b.l+b.r);x=.5f*(a.l+a.r-b.l-b.r);
        y=.5f*(a.l-a.r+b.l-b.r);z=.5f*(a.l-a.r-b.l+b.r);
    }else if(mode==2 || mode==5){
        w*=.707106781f;x=-b.r;y=a.r;z=-b.l;
    }
    if(mode==2 || mode==3){
        return high?(TsStereoFrame){.5f*(w-x+y-z),.5f*(w-x-y+z)}:
                    (TsStereoFrame){.5f*(w+x+y+z),.5f*(w+x-y-z)};
    }
    if(mode==0 || mode==4)return pp_pair((PpField){w*1.41421356f,y,-z,-x},high);
    return high?(TsStereoFrame){y,z}:(TsStereoFrame){w,x};
}
static PpField pp_encode(TsStereoFrame source,float az,float el,float distance,float width)
{
    float gain=.5f/(1+3*distance*distance);
    float mid=gain*(source.l+source.r),side=gain*(source.l-source.r);
    float m=mid*cosf(width)*cosf(el),s=side*sinf(width)*cosf(el);
    return (PpField){mid,m*sinf(az)+s*cosf(az),mid*sinf(el),m*cosf(az)-s*sinf(az)};
}
static TsStereoFrame pp_decode(PpField p,float angle,float tilt,float focus,float width,float centre)
{
    float front=p.x*cosf(centre)+p.y*sinf(centre);
    float side=p.y*cosf(centre)-p.x*sinf(centre);
    float m=p.w*(1-focus)+focus*(cosf(tilt)*cosf(angle)*front+sinf(tilt)*p.z);
    float s=focus*cosf(tilt)*sinf(angle)*side*width;
    return (TsStereoFrame){m+s,m-s};
}
static TsStereoFrame pp_field(CanvasVoice *v,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    (void)hit;
    float a=v->a,b=v->b,c=v->c,d=v->aux[0],e=v->aux[1],f=v->aux[2];
    float pi=3.14159265f,gain=2*f;
    PpField p={x.l,x.r,key.l,key.r};
    TsStereoFrame y={0};
    switch(v->act){
    case 114:{
        TsStereoFrame first={2*c*x.l,2*c*x.r},second={2*d*key.l,2*d*key.r};
        y=pp_convert(f>.5f?second:first,f>.5f?first:second,(int)roundf(5*a),b>.5f);
        gain=e*2;break;
    }
    case 116:y=pp_decode(p,pi*a*.5f,pi*(b-.5f),c,d,pi*(2*e-1));break;
    case 117:case 119:
        p=pp_encode(x,pi*(2*a-1),pi*(b-.5f),c,pi*d*.5f);
        if(v->act==117)y=pp_pair(p,e);
        else return pp_decode(p,pi*e*.5f,0,f,1,0);
        break;
    case 118:{
        /* Estimate the active intensity vector and normalize by total power. */
        float z[]={p.x,p.y,p.z},power=p.w*p.w+p.x*p.x+p.y*p.y+p.z*p.z;
        float hz=.3f+25*(1-a)*(1-a);
        float avg=pp_lp(v->energy,power,hz,v->rate);
        for(int i=0;i<3;i++)
            v->time[i]=pp_lp(v->filter+i,2*z[i]*p.w,hz,v->rate)*(.28f+1.56f*b)/(avg+1e-7f);
        float theta=pi*(2*c-1),tx=v->time[0];
        v->time[0]=cosf(theta)*tx+sinf(theta)*v->time[1];
        v->time[1]=cosf(theta)*v->time[1]-sinf(theta)*tx;
        y=pp_decode(p,.78f,0,d,e,theta);break;
    }
    case 120:{
        float yaw=pi*(2*a-1),pitch=pi*(b-.5f);
        float tx=p.x*cosf(yaw)-p.y*sinf(yaw);
        p.y=(p.x*sinf(yaw)+p.y*cosf(yaw))*(d>.5f?-1:1);
        p.x=(tx*cosf(pitch)-p.z*sinf(pitch))*(c>.5f?-1:1);
        p.z=(tx*sinf(pitch)+p.z*cosf(pitch))*(e>.5f?-1:1);
        return pp_pair(p,f);
    }
    case 121:{
        /* Two matched FIR Hilbert transforms. The direct sums are delayed
           by the filter centre so the quadrature paths remain aligned. */
        pp_write(v,1,0,.5f*(x.l+x.r),a*(x.l-x.r));
        TsStereoFrame mid=pp_tap(v,1,0,31);
        float hs=0,hd=0;
        for(int j=1;j<=31;j+=2){
            unsigned u=(v->written-31-j)&127,t=(v->written-31+j)&127;
            float k=(1+voice_sine(v,.25+j/64.))/(pi*j);
            hs+=k*(v->ring[u].l-v->ring[t].l);hd+=k*(v->ring[u].r-v->ring[t].r);
        }
        v->written++;
        p.w=2*c*(.982f*mid.l+.328f*b*hd);
        p.y=2*e*(.763f*mid.r+.77f*b*hs);
        p.z=0;p.x=2*d*(.419f*mid.l-1.656f*b*hd);
        return pp_pair(p,f);
    }
    }
    return (TsStereoFrame){y.l*gain,y.r*gain};
}
