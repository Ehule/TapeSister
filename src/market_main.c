#define SDL_MAIN_HANDLED
#include "low_market.h"
#include <stdio.h>

int main(int argc,char **argv)
{
    (void)argc;(void)argv;
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_VIDEO) || !market_open()){
        fprintf(stderr,"Low Market: %s\n",SDL_GetError());
        SDL_Quit();return 1;
    }
    while(market_active()){
        SDL_Event e;
        unsigned delay=market_service(33);
        if(SDL_WaitEventTimeout(&e,(int)delay)){
            if(e.type==SDL_QUIT)break;
            if(e.type==SDL_DROPFILE || e.type==SDL_DROPTEXT)SDL_free(e.drop.file);
            else market_event(&e);
        }
    }
    market_close();
    SDL_Quit();
    return 0;
}
