#define SDL_MAIN_HANDLED
#define main tapesister_application_main
#include "main_sdl.c"
#undef main
#include "game_host.inc"

static AudioState game_audio;
static TsUiState game_ui;
static TsInstrument game_library;
static TsSamplePages game_pages;

/* Drive the actual device callback and writer, then re-open the take. */
static int capture_smoke(SDL_AudioDeviceID device)
{
    char session[1200];
    cw_score_action(CW_SCORE_PAIR,device,&game_audio);
    if(!cw.writer || !cw.score.recording)return 1;
    cw_auto(device,&game_audio);
    Uint32 start=SDL_GetTicks();
    while(cw_frame_count(device)-cw.score.origin<24000 && SDL_GetTicks()-start<5000){
        cw_update(device,&game_audio,SDL_GetTicks());
        SDL_Delay(5);
    }
    cw_stop(device,&game_audio);
    if(!cw.ready || !cw.score.path[0] || cw.score.duration<500 ||
       !cw_export_session(session,sizeof session))return 1;
    int clean=!remove(cw.capture.path) && !remove(cw.score.path);
    cw_close(device,&game_audio,1);
    cw_show(NULL,device,&game_audio,&game_ui);
    if(!cw.window || !cw_import_session(session,device,&game_audio))return 1;
    cw_score_action(CW_SCORE_REPLAY,device,&game_audio);
    return !clean || !cw.score.home || !cw.sound.bank || remove(session)!=0;
}

static int run_board(SDL_AudioDeviceID device,int smoke)
{
    cw_library=cw_destination=&game_library;
    cw_pages=&game_pages;
    cw_show(NULL,device,&game_audio,&game_ui);
    if(!cw.window)return 1;
    SDL_SetWindowTitle(cw.window,"Counterweight");
    if(smoke)cw.recipe.seed=12345;
    if(!cw.job)cw_bank_action(CW_ROLL,1,device,&game_ui,cw_library);
    ts_audio_pause_device(device,0);
    if(!cw_play(device,&game_audio))return 1;
    Uint32 start=SDL_GetTicks();
    while(cw.window){
        SDL_Event event;
        if(SDL_WaitEventTimeout(&event,(int)cw_service_interval(25))){
            if(event.type==SDL_QUIT)break;
            if(!cw_event(&event,NULL,device,&game_audio,&game_ui,cw_library) &&
               (event.type==SDL_DROPFILE || event.type==SDL_DROPTEXT))
                SDL_free(event.drop.file);
        }
        if(!cw.window)break;
        cw_update(device,&game_audio,SDL_GetTicks());
        if(smoke){
            if(!cw.job && cw.recipe.seed && cw_frame_count(device)>2048)
                return !(cw.atlas && cw.zoya && cw.elements && cw.materials.texture[0].frames) ||
                       capture_smoke(device);
            if(SDL_GetTicks()-start>30000)return 1;
        }
    }
    return smoke;
}

int main(int argc,char **argv)
{
    int smoke=argc==2 && !strcmp(argv[1],"--smoke");
    SDL_SetMainReady();
    if(smoke){
        SDL_setenv("TAPESISTER_COUNTERWEIGHT_PROGRESS","off",1);
        SDL_setenv("TAPESISTER_CAPTURES","board-smoke-takes",1);
        SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        SDL_setenv("SDL_RENDER_DRIVER","software",1);
    }
    if(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_VIDEO|SDL_INIT_TIMER)){
        fprintf(stderr,"Counterweight: %s\n",SDL_GetError());
        return 1;
    }
    char error[160]={0};
    if(!ts_sample_pages_init(&game_pages,error,sizeof error)){
        fprintf(stderr,"Counterweight: %s\n",error);
        SDL_Quit();
        return 1;
    }
    SDL_AudioDeviceID device=game_host_open(&game_audio,&game_ui,&game_library);
    int result=device?run_board(device,smoke):1;
    if(result)fprintf(stderr,"Counterweight startup failed: %s / %s\n",SDL_GetError(),game_ui.status);
    cw_close_all(device,&game_audio);
    game_host_close(device,&game_audio,&game_library);
    ts_sample_pages_free(&game_pages);
    SDL_Quit();
    return result;
}
