#define SDL_MAIN_HANDLED
#include "low_market.h"
#include <stdio.h>

int main(int argc,char **argv)
{
    (void)argc;(void)argv;
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_VIDEO|SDL_INIT_AUDIO) || !market_open_standalone()){
        fprintf(stderr,"Low Market: %s\n",SDL_GetError());
        SDL_Quit();return 1;
    }
    MarketAudio audio={0};
    SDL_AudioSpec spec={0};
    spec.freq=48000;spec.format=AUDIO_F32SYS;spec.channels=2;spec.samples=512;
    spec.userdata=&audio;spec.callback=market_audio_callback;
    SDL_AudioDeviceID output=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0);
    if(!output){
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Low Market audio",SDL_GetError(),NULL);
        market_close();SDL_Quit();return 1;
    }
    SDL_EventState(SDL_DROPFILE,SDL_ENABLE);
    SDL_PauseAudioDevice(output,0);
    while(market_active()){
        SDL_Event e;
        unsigned delay=market_service(33);
        if(SDL_WaitEventTimeout(&e,(int)delay)){
            if(e.type==SDL_QUIT)break;
            if(market_event(&e))continue;
            if(e.type==SDL_DROPFILE || e.type==SDL_DROPTEXT)SDL_free(e.drop.file);
        }
    }
    market_close();
    SDL_Delay(100); /* Let the device render the release. */
    SDL_CloseAudioDevice(output);
    SDL_Quit();
    return 0;
}
