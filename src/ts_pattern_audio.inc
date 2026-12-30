#ifdef TAPEHEAD_EMBEDDED
#include "ts_pattern_instance.h"
#include <assert.h>
void tapeheadPatternVoices(thPatternState *state)
{
    voice_t *old=voice;voice=state->voices;
    resetRampVolumes();updateVoices();voice=old;
}
/* Scratch output belongs to the caller. The host tile mixer skips all ordinary
   track routes in this context; routing happens once on the whole Mosaic card. */
void tapeheadPatternMix(thPatternState *state,float *left,float *right,unsigned frames,int channels)
{
    float *old_left=audio.fMixBufferL,*old_right=audio.fMixBufferR;
    audio.fMixBufferL=left;audio.fMixBufferR=right;tapeheadPatternContext=true;
    /* Never freeze the silent voices. A lane can rejoin in phase even
       halfway through a sustained note. Only gated lanes need scratch. */
    for(int i=0;i<channels;++i){
        float goal=(float)((state->dj_mute>>i)&1u);
        if(goal==0 && state->dj_cut[i]==0){
            mixVoicePair(&state->voices[i],&state->voices[MAX_CHANNELS+i],0,frames,3*NUM_INTERPOLATORS*2);
            continue;
        }
        float a[TH_PATTERN_BUFFER]={0},b[TH_PATTERN_BUFFER]={0};
        assert(frames<=TH_PATTERN_BUFFER);
        audio.fMixBufferL=a;audio.fMixBufferR=b;
        mixVoicePair(&state->voices[i],&state->voices[MAX_CHANNELS+i],0,frames,3*NUM_INTERPOLATORS*2);
        audio.fMixBufferL=left;audio.fMixBufferR=right;
        float step=1.0f/(.003f*audio.freq);
        for(unsigned j=0;j<frames;++j){
            float cut=state->dj_cut[i];
            cut+=fmaxf(-step,fminf(step,goal-cut));
            state->dj_cut[i]=cut;
            left[j]+=a[j]*(1-cut);right[j]+=b[j]*(1-cut);
        }
    }
    tapeheadPatternContext=false;audio.fMixBufferL=old_left;audio.fMixBufferR=old_right;
}
#endif
