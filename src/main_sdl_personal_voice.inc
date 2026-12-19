/* A private mono-key stereo voice on Live Tiles. Only the controller swaps
   the immutable source. Its allocation and disposal happen outside the lock. */
enum { PI_LEVEL, PI_TONE, PI_DRIVE, PI_BALANCE, PI_SPEED, PI_WIDTH, PI_TARGETS };
typedef struct {
    const TsSample *source;
    float target[PI_TARGETS],now[PI_TARGETS],env;
    TsStereoFrame low;
    double position,ratio;
    int gate;
} PersonalVoice;

static TsStereoFrame personal_frame(PersonalVoice *v,int rate)
{
    const TsSample *s=v->source;
    if(!s || rate<=0 || (!v->gate && v->env<=0))return (TsStereoFrame){0};
    float slew=200.f/rate;
    v->env=v->gate?fminf(1,v->env+slew):fmaxf(0,v->env-50.f/rate);
    for(int i=0;i<PI_TARGETS;i++)v->now[i]+=(v->target[i]-v->now[i])*slew;
    int dir=1,intro=0;
    TsStereoFrame x=ts_audition_loop_frame(s,&v->position,0,s->frames,s->sample_rate/200,
                                          TS_LOOP_FORWARD,&dir,&intro);
    float *a=v->now;
    v->position+=v->ratio*s->sample_rate/rate*a[PI_SPEED];
    v->low.l+=a[PI_TONE]*(x.l-v->low.l);
    v->low.r+=a[PI_TONE]*(x.r-v->low.r);
    float mid=.5f*(v->low.l+v->low.r),side=.5f*(v->low.l-v->low.r)*a[PI_WIDTH];
    float l=mid+side,r=mid-side,d=a[PI_DRIVE],gain=a[PI_LEVEL]*v->env;
    l=l*(1+d)/(1+d*fabsf(l));
    r=r*(1+d)/(1+d*fabsf(r));
    return (TsStereoFrame){gain*fminf(1,1-a[PI_BALANCE])*SDL_clamp(l,-1,1),
                           gain*fminf(1,1+a[PI_BALANCE])*SDL_clamp(r,-1,1)};
}
