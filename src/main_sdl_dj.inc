#include "tapesister/dj.h"

static void dj_auto(TsMosaic *m)
{
    m->dj_left=m->dj_right=0;
    m->dj_begin=m->dj_end=0;
}
static void dj_seek(TsUiState *ui,double at)
{
    TsMosaic *m=ui->mosaic;
    dj_auto(m);
    ts_mosaic_seek(m,at);
    ui->mosaic_time=m->time;
    ui->mosaic_scroll=fmax(0,at-30/fmax(.000001,ui->mosaic_scale));
}
#include "main_sdl_memory.inc"
static int dj_event(const SDL_Event *ev,SDL_AudioDeviceID device,AudioState *audio,
                    TsUiState *ui,MosaicController *c,int x,int y,SDL_Keymod mod)
{
    int key=ev->type==SDL_KEYDOWN;
    int left=ev->type==SDL_MOUSEBUTTONDOWN && ev->button.button==SDL_BUTTON_LEFT;
    int shortcut=key && ev->key.keysym.sym==SDLK_j && (mod&KMOD_CTRL) && !(mod&(KMOD_SHIFT|KMOD_ALT|KMOD_GUI));
    int toggle=shortcut || (left && x>=82 && x<104 && y>=17 && y<30);
    TsMosaic *m=ui->mosaic;
    if(c->drag || c->mix_drag || c->volume_drag || c->pan_active || ui->mosaic_grab ||
       ui->mosaic_loop_drag || ui->mosaic_marker_drag || ui->mosaic_live_open ||
       ui->master_eq_open || ui->tracker_open || ui->midi_learn_active)return 0;
    if(toggle || (ui->dj_open && key && ev->key.keysym.sym==SDLK_ESCAPE)){
        if(key && ev->key.repeat)return 1;
        if(device)SDL_LockAudioDevice(device);
        dj_auto(m);ui->dj_open=!ui->dj_open;ui->dj_drag=0;ui->dj_index=-1;
        if(device)SDL_UnlockAudioDevice(device);
        return 1;
    }
    if(!ui->dj_open)return 0;
    if(mosaic_transport_shortcut(ev))return mosaic_transport_key(ev,device,audio,ui);
    if(key && (ev->key.keysym.sym==SDLK_BACKSPACE || (mod&(KMOD_CTRL|KMOD_GUI)) ||
               (ev->key.keysym.sym>=SDLK_F9 && ev->key.keysym.sym<=SDLK_F12)))return 0;
    if(ev->type==SDL_MOUSEBUTTONUP || (ev->type==SDL_WINDOWEVENT &&
       ev->window.event==SDL_WINDOWEVENT_FOCUS_LOST))ui->dj_drag=0;
    if(left && y<65 && !ui->dj_drag)return 0;
    int hold=key && ev->key.keysym.sym==SDLK_h && !ev->key.repeat && !(mod&(KMOD_ALT|KMOD_SHIFT));
    if(!hold && !left && !(ui->dj_drag && ev->type==SDL_MOUSEMOTION))
        return key || ev->type==SDL_MOUSEBUTTONDOWN || ev->type==SDL_MOUSEWHEEL;
    TsDjList list;
    ts_dj_list(&list,m,ui->dj_index,ui->mosaic_time);
    int i=list.index;
    TsMosaicEvent *a=list.count?list.song[i]:NULL,*b=i+1<list.count?list.song[i+1]:NULL;
    if(device)SDL_LockAudioDevice(device);
    if(hold || (left && !ui->dj_drag && y>=351 && y<371 && x>=440 && x<600)){
        if(m->memory_hold)memory_release_phrase(m);
        else if(!memory_hold_phrase(m,a,b))
            snprintf(ui->status,sizeof(ui->status),"ARM HOLD BEFORE THE ISOLATED PHRASE / TURN OFF OTHER LOOPS");
    }else if(left && !ui->dj_drag && y>=87 && y<104){
        if(x>=531 && x<594){ui->dj_open=0;ui->dj_drag=0;}
        if(x>=343 && x<371 && i>0)ui->dj_index=i-1;
        if(x>=375 && x<403 && b)ui->dj_index=i+1;
        if(x>=407 && x<473)ui->dj_index=-1;
        dj_auto(m);
    }else if(a && b && (ui->dj_drag || (x>=116 && x<=524 && y>=265 && y<288))){
        if(b->start<a->start+a->duration && b->start+b->duration>=a->start+a->duration){
            m->dj_left=a->id;m->dj_right=b->id;
            m->dj_begin=b->start;m->dj_end=a->start+a->duration;
            m->dj_fader=(float)fmax(0,fmin(1,(x-116)/408.0));ui->dj_drag=1;
        }
    }else if(left && y>=298 && y<316){
        if(x>=54 && x<125 && a)dj_seek(ui,a->start);
        if(x>=132 && x<232 && b)dj_seek(ui,fmax(a->start,b->start-5));
        if(x>=239 && x<310 && b)dj_seek(ui,b->start);
        if(x>=317 && x<397){dj_auto(m);memory_release_phrase(m);}
        if(x>=404 && x<490 && b && b->start<a->start+a->duration){
            double end=fmin(b->start+b->duration,a->start+a->duration);
            ts_mosaic_checkpoint(m);
            if(m->repeat && m->loop_range.start==b->start && m->loop_range.end==end){
                ts_mosaic_set_repeat(m,0);
            }else if(ts_mosaic_set_loop_range(m,b->start,end)){
                ts_mosaic_set_repeat(m,1);dj_seek(ui,b->start);
            }
            ui->project_modified=1;
        }
        if(x>=497 && x<586)memory_release_phrase(m);
        if(x>=497 && x<586 && (m->repeat || m->marker_loop)){
            ts_mosaic_checkpoint(m);ts_mosaic_set_repeat(m,0);ui->project_modified=1;
        }
    }else if(left && y>=190 && y<251){
        int side=x>=320;
        int dx=x-(side?336:56);
        int lane=(y-190)/15*8+dx/31;
        TsMosaicEvent *e=side?b:a;
        if(dx>=0 && dx<248 && dx%31<29 && lane>=0 && e && lane<e->source->pattern->score.channel_count){
            ts_mosaic_checkpoint(m);
            e->dj_mute^=UINT32_C(1)<<lane;
            ui->project_modified=1;
        }
    }
    if(device)SDL_UnlockAudioDevice(device);
    return 1;
}
