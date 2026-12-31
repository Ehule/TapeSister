#ifdef TAPEHEAD_EMBEDDED
#include "ts_pattern_instance.h"
#include <assert.h>
void tapeheadPatternVoices(thPatternState *state)
{
    voice_t *old=voice;voice=state->voices;
    resetRampVolumes();updateVoices();voice=old;
}
/* Scratch output belongs to the caller. Pattern voices have no independent
   sends here. The whole card is routed once by Mosaic. */
void tapeheadPatternMix(thPatternState *state,float *left,float *right,unsigned frames,int channels)
{
    float *old_left=audio.fMixBufferL,*old_right=audio.fMixBufferR;
    audio.fMixBufferL=left;audio.fMixBufferR=right;tapeheadPatternContext=true;
    assert(frames<=TH_PATTERN_BUFFER);
    for(int i=0;i<channels;++i){
        float goal=(float)((state->dj_mute>>i)&1u);
        voice_t *main=&state->voices[i],*tail=&state->voices[MAX_CHANNELS+i];
        if(!state->memory.side.key && goal==0 && state->dj_cut[i]==0){
            mixVoicePair(main,tail,0,frames,3*NUM_INTERPOLATORS*2);
            continue;
        }
        /* The old release and the new attack can be different instruments
           on one lane. Advance both, applying a separate identity gain. */
        float cut[TH_PATTERN_BUFFER];
        float step=1.0f/(.003f*audio.freq);
        for(unsigned j=0;j<frames;++j){
            state->dj_cut[i]+=fmaxf(-step,fminf(step,goal-state->dj_cut[i]));
            cut[j]=1-state->dj_cut[i];
        }
        for(int pass=0;pass<2;++pass){
            voice_t *v=pass?tail:main;
            if(!v->active)continue;
            float a[TH_PATTERN_BUFFER]={0},b[TH_PATTERN_BUFFER]={0};
            audio.fMixBufferL=a;audio.fMixBufferR=b;
            voice_t empty={0};
            mixVoicePair(pass?&empty:v,pass?v:&empty,0,frames,3*NUM_INTERPOLATORS*2);
            audio.fMixBufferL=left;audio.fMixBufferR=right;
            float gain=ts_memory_gain(&state->memory,v->tileId,i);
            for(unsigned j=0;j<frames;++j){
                left[j]+=a[j]*cut[j]*gain;right[j]+=b[j]*cut[j]*gain;
            }
        }
    }
    tapeheadPatternContext=false;audio.fMixBufferL=old_left;audio.fMixBufferR=old_right;
}
#endif
