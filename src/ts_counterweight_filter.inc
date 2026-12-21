/* One parallel stereo state-variable filter per material, shared by all
   its pieces. Only the control thread visits the board and tunes the poles.
   Coefficients use the trapezoidal integrator form of the SVF. */
void ts_cw_filter_prepare(const TsCwBoard *b,unsigned rate,TsCwFilterPlan *p)
{
    static const struct {float hz,low,band,high;} color[CW_SLOTS]={
        {1720,.32f,.93f,.40f}, {4650,.12f,.88f,1.1f}, {610,.94f,.56f,.07f},
        {180,1.2f,.25f,0}, {860,1,.35f,-.38f}, {1340,.39f,1.15f,.23f},
        {430,.85f,.85f,.22f}, {2650,.31f,.90f,.64f}, {950,.8f,.22f,.06f},
        {540,.94f,-.94f,.94f}, {300,.91f,.9f,.28f}, {3250,.18f,.70f,.91f}
    };
    *p=(TsCwFilterPlan){0};
    float mass[CW_SLOTS]={0},pan[CW_SLOTS]={0},height[CW_SLOTS]={0};
    float sum=.65f;
    CwPan axis=cw_pan_axes(b);
    mass[b->floor]=sum;
    const TsCwLayout *a=&b->board;
    for(int j=1;j<a->count;j++)if(!(a->cleared&(1u<<j))){
        TsCwPiece obj=a->piece[j];
        for(int k=0;k<=a->extra[j];k++){
            unsigned m=ts_cw_layer(a,j,k);
            if(m>=CW_SLOTS)continue;
            float w=(.52f+.006f*obj.kg)*(1+.25f*k);
            sum+=w;mass[m]+=w;pan[m]+=w*cw_side(axis,obj.x-obj.y,obj.x+obj.y-7)*.078f;
            height[m]+=w*(3.5f-obj.y+k);
        }
    }
    for(int i=0;i<CW_SLOTS;i++)if(mass[i]){
        TsCwBand *v=p->band+i;
        float semis=b->root-2+6*(b->octave-1)+height[i]/mass[i]+.55f*b->tilt[1];
        float hz=fminf(.40f*rate,color[i].hz*exp2f(semis/12.f));
        float g=tanf(3.14159265f*hz/rate);
        v->k=1.55f-1.23f*b->resonance;
        v->a=1.f/(1+g*(g+v->k));v->b=g*v->a;v->c=g*v->b;
        v->lp=color[i].low;v->bp=color[i].band*v->k;v->hp=color[i].high;
        float balance=fmaxf(-.8f,fminf(.8f,pan[i]/mass[i]+.022f*cw_side(axis,b->tilt[0],b->tilt[1])));
        v->l=(1-balance)*mass[i]/sum;v->r=(1+balance)*mass[i]/sum;
        p->active|=1u<<i;
    }
}

static float cw_filter_sample(const TsCwBand *v,float state[2],float x)
{
    float u=x-state[1];
    float bp=v->a*state[0]+v->b*u,lp=state[1]+v->b*state[0]+v->c*u;
    state[0]=2*bp-state[0];state[1]=2*lp-state[1];
    if(fabsf(state[0])+fabsf(state[1])<1.e-20f)state[0]=state[1]=0;
    return v->lp*lp+v->bp*bp+v->hp*(x-v->k*bp-lp);
}

void ts_cw_filter_set(TsCwFilter *fx,const TsCwFilterPlan *plan)
{
    /* Keep disappearing contributions for their short gain slew. */
    for(int i=0;i<CW_SLOTS;i++){
        if(plan->active&(1u<<i))fx->plan.band[i]=plan->band[i];
        else fx->plan.band[i].l=fx->plan.band[i].r=0;
    }
    fx->plan.active|=plan->active;
}

static TsStereoFrame cw_filtered(TsCwFilter *fx,TsStereoFrame in,float slew)
{
    TsStereoFrame out={0};
    if(!isfinite(in.l))in.l=0;
    if(!isfinite(in.r))in.r=0;
    in.l=in.l>16?16:in.l< -16?-16:in.l;
    in.r=in.r>16?16:in.r< -16?-16:in.r;
    for(int i=0;i<CW_SLOTS;i++)if(fx->plan.active&(1u<<i)){
        const TsCwBand *v=&fx->plan.band[i];
        TsCwBandState *z=&fx->state[i];
        z->l+=slew*(v->l-z->l);z->r+=slew*(v->r-z->r);
        if(!v->l && !v->r && z->l+z->r<.00001f){
            fx->plan.active&=~(1u<<i);*z=(TsCwBandState){0};continue;
        }
        float l=cw_filter_sample(v,z->left,in.l),r=cw_filter_sample(v,z->right,in.r);
        if(i==CW_FIRE){l=2*l/(1+2*fabsf(l));r=2*r/(1+2*fabsf(r));}
        out.l+=l*z->l;out.r+=r*z->r;
    }
    return out;
}

/* Input is already at graph level. Apply the host program gain exactly once,
   to the generator only. Pure Filter has no oscillators, room or FM reads. */
TsStereoFrame ts_cw_process(TsCwSynth *s,TsCwFilter *fx,TsStereoFrame in,float program,TsStereoFrame *take)
{
    if(!s->playing && !s->gain){*take=(TsStereoFrame){0};return in;}
    const TsCwProgram *p=&s->program;
    if(!s->frames)fx->amount=fx->target;
    else if(fx->amount!=fx->target)fx->amount+=cw_slew_delta(fx->target-fx->amount,p->fade);
    float amount=fx->amount;
    TsStereoFrame source={0},wet={0};
    if(amount<1){
        source=cw_instrument(s);
        source.l*=1-amount;source.r*=1-amount;
    }else{
        s->gain+=cw_slew_delta((s->playing?p->level:0)-s->gain,p->fade);
        s->previous=NULL;s->fade_left=0;
        if(p->echo_count || s->echo_seen || s->echo_pulse)echo_attack(s,cw_rhythm_tick(s));
        if(s->echo_active){
            s->echo_active=0;memset(s->echo,0,sizeof s->echo);
        }
        ++s->frames;
    }
    if(amount>0){
        wet=cw_filtered(fx,in,p->slew*2);
        /* Preserve the original transfer function for stored card levels. */
        float gain=amount*s->gain/.62f;
        wet.l*=gain;wet.r*=gain;
        /* The same beats carve short stereo dips out of external sound.
           Keep Filter silent without input, with no oscillator work. */
        if(s->echo_pulse || fx->echo_dip){
            fx->echo_dip+=p->slew*4*(s->echo_pulse-fx->echo_dip);
            if(fx->echo_dip<1e-6f)fx->echo_dip=0;
            wet.l*=1-.52f*fx->echo_dip*(1-s->echo_pan);
            wet.r*=1-.52f*fx->echo_dip*(1+s->echo_pan);
        }
    }
    *take=(TsStereoFrame){source.l+wet.l,source.r+wet.r};
    cw_meter_take(s,*take);
    return (TsStereoFrame){source.l*program+wet.l,source.r*program+wet.r};
}
