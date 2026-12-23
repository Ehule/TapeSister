/* Small performance programs share only runtime primitives. Every card
   has its own state, PRNG, history, inspector and modulation destinations. */
static double pp_phase(double *p,double hz,unsigned rate)
{
    *p+=fmin(.46,fmax(-.46,hz/rate));*p-=floor(*p);return *p;
}
static float pp_wave(CanvasVoice *v,int i,float hz)
{return voice_sine(v,pp_phase(v->phase+i,hz,v->rate));}
static float pp_cut(float x){return 25*exp2f(9*x);}
static float pp_lerp(float a,float b,float t){return a+(b-a)*t;}
static float pp_lp(float *state,float x,float hz,unsigned rate)
{
    float k=fminf(1,6.283185f*hz/rate);
    *state+=k*(x-*state);
    if(fabsf(*state)<1e-20f)*state=0;
    return *state;
}
static int pp_trigger(CanvasVoice *v,unsigned hit,float hz)
{
    int edge=v->fire || v->hit!=hit;
    v->fire=0;v->hit=hit;
    if(edge)v->pos=0;
    v->pos+=hz/v->rate;
    if(v->pos>=1){v->pos-=floor(v->pos);edge=1;}
    return edge;
}
#include "ts_ppooll_source.inc"
#include "ts_ppooll_sculpt.inc"
#include "ts_ppooll_room.inc"
#include "ts_ppooll_reader.inc"
#include "ts_ppooll_paired.inc"
#include "ts_ppooll_spectra.inc"
#include "ts_ppooll_field.inc"
static TsStereoFrame program_frame(CanvasVoice *v,int type,TsStereoFrame x,TsStereoFrame key,unsigned hit)
{
    for(int i=0;i<3;i++)v->aux[i]+=(v->aux_target[i]-v->aux[i])*v->smooth;
    TsStereoFrame y={0};
    switch(type){
    case TS_MATRIX_FX_SOURCE:y=pp_source(v,x,key,hit);break;
    case TS_MATRIX_FX_SCULPT:y=pp_sculpt(v,x,key,hit);break;
    case TS_MATRIX_FX_ROOM:y=pp_room(v,x,key,hit);break;
    case TS_MATRIX_FX_READER:y=pp_reader(v,x,key,hit);break;
    case TS_MATRIX_FX_PAIRED:y=pp_paired(v,x,key,hit);break;
    case TS_MATRIX_FX_SPECTRA:y=pp_spectra(v,x,key,hit);break;
    case TS_MATRIX_FX_FIELD:y=pp_field(v,x,key,hit);break;
    default:break; /* act family */
    }
    y=ts_stereo_frame_sanitize_inline(y);
    if(!(v->age++%8) && !v->spectral){
        v->trace[v->trace_cursor]=fabsf(y.l)>fabsf(y.r)?y.l:y.r;
        v->trace_cursor=(v->trace_cursor+1)%TS_ACT_PIXELS;
    }
    return y;
}
