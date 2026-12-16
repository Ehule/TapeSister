/* Live image EQ. With the mask off the bands telescope back to the dry
   signal for a white strip. With it on, narrow bandpasses follow the
   enabled pitch classes in seven octaves. Neither mode has an oscillator. */
typedef struct {
    float b0,a1,a2;
    TsStereoFrame z1,z2;
} SpBand;
typedef struct {
    float cut[47],light[48],keys[12],depth,mask,slew,wet,key_wet;
    TsStereoFrame low[47];
    SpBand band[84];
} SpFilter;
static SpFilter *sp_filter_new(unsigned rate)
{
    SpFilter *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    float high=fminf(rate*.44f,16000.f);
    for(int i=0;i<47;i++){
        float hz=32.f*powf(high/32.f,(i+1)/48.f);
        s->cut[i]=1-expf(-6.28318531f*hz/rate);
    }
    for(int i=0;i<84;i++){
        float hz=440*exp2f((i+24-69)/12.f);
        if(hz>=rate*.46f)continue;
        float w=6.28318531f*hz/rate,alpha=sinf(w)/42.f;
        SpBand *b=s->band+i;
        b->b0=alpha/(1+alpha);b->a1=-2*cosf(w)/(1+alpha);b->a2=(1-alpha)/(1+alpha);
    }
    return s;
}
static TsStereoFrame sp_filter_run(SpFilter *s,const TsMatrixEffects *fx,TsStereoFrame in)
{
    s->wet+=((fx->photo_mask?s->depth:0)-s->wet)*s->slew;
    s->key_wet+=(s->mask-s->key_wet)*s->slew;
    if(!fx->photo_mask && s->wet<.00001f)return in;
    for(int i=0;i<48;i++)s->light[i]+=(fx->photo_row[i]-s->light[i])*s->slew;
    TsStereoFrame wide={in.l*s->light[47],in.r*s->light[47]};
    for(int i=0;i<47;i++){
        TsStereoFrame *z=&s->low[i];float d=s->light[i]-s->light[i+1];
        z->l+=s->cut[i]*(in.l-z->l);z->r+=s->cut[i]*(in.r-z->r);
        wide.l+=d*z->l;wide.r+=d*z->r;
    }
    if(s->mask || s->key_wet>.00001f){
        TsStereoFrame chord={0};
        for(int i=0;i<12;i++)s->keys[i]+=(((fx->photo_mask>>i)&1)-s->keys[i])*s->slew;
        for(int i=0;i<84;i++){
            SpBand *b=s->band+i;
            int k=i%12;
            float g=s->keys[k]*s->light[4*k+i/24];
            float l=b->b0*in.l+b->z1.l,r=b->b0*in.r+b->z1.r;
            b->z1.l=b->z2.l-b->a1*l;b->z1.r=b->z2.r-b->a1*r;
            b->z2.l=-b->b0*in.l-b->a2*l;b->z2.r=-b->b0*in.r-b->a2*r;
            chord.l+=g*l;chord.r+=g*r;
        }
        wide.l+=(chord.l-wide.l)*s->key_wet;
        wide.r+=(chord.r-wide.r)*s->key_wet;
    }
    return (TsStereoFrame){in.l+(wide.l-in.l)*s->wet,in.r+(wide.r-in.r)*s->wet};
}
