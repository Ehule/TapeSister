#ifndef TS_WINDOW_H
#define TS_WINDOW_H
#include <SDL2/SDL.h>
#ifdef _WIN32
#include <SDL2/SDL_syswm.h>
#endif

/* Density is independent of window dimensions. Windows reports window sizes
   in pixels, so query its per-window DPI; other SDL backends expose density as
   drawable/window. Taking the maximum avoids applying HiDPI twice. */
static inline float ts_window_content_scale(SDL_Window *window,SDL_Renderer *renderer)
{
    int ww=0,wh=0,dw=0,dh=0;
    SDL_GetWindowSize(window,&ww,&wh);SDL_GetRendererOutputSize(renderer,&dw,&dh);
    float scale=ww>0 && wh>0?SDL_max(dw/(float)ww,dh/(float)wh):1.f;
#ifdef _WIN32
    SDL_SysWMinfo info;SDL_VERSION(&info.version);
    if(SDL_GetWindowWMInfo(window,&info) && info.subsystem==SDL_SYSWM_WINDOWS) {
        typedef UINT (WINAPI *WindowDpi)(HWND);
        union { FARPROC generic; WindowDpi dpi; } proc;
        proc.generic=GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
        if(proc.dpi)scale=SDL_max(scale,proc.dpi(info.info.win.window)/96.f);
    }
#endif
    return SDL_clamp(scale,1.f,4.f);
}

/* Workspaces keep the desktop taskbar and native title-bar controls by default.
   Small utility editors deliberately omit MAXIMIZED at their creation sites. */
#define TS_WORKSPACE_WINDOW_FLAGS (SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_MAXIMIZED)

static inline int ts_window_fullscreen_shortcut(const SDL_Event *event)
{
    if(event->type!=SDL_KEYDOWN)return 0;
    SDL_Keycode key=event->key.keysym.sym;
    return (key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_F11) &&
        (event->key.keysym.mod&KMOD_ALT) &&
        !(event->key.keysym.mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_GUI));
}

typedef struct { Uint32 first; int armed; } TsDoubleEscape;

static inline int ts_window_escape_tap(const SDL_Event *event)
{
    return event->type==SDL_KEYDOWN && !event->key.repeat &&
        event->key.keysym.sym==SDLK_ESCAPE &&
        !(event->key.keysym.mod&(KMOD_CTRL|KMOD_SHIFT|KMOD_ALT|KMOD_GUI));
}

static inline int ts_window_double_escape(TsDoubleEscape *gesture,Uint32 time)
{
    /* Window focus can change after the first tap. The renderer's IPC can
       also arrive before a queued host key, so allow either delivery order. */
    int double_tap=gesture->armed &&
        (time-gesture->first<=500u || gesture->first-time<=500u);
    gesture->first=time;
    gesture->armed=!double_tap;
    return double_tap;
}

/* SDL event timestamps are process-relative. Map them onto the monotonic
   performance clock so the projector and host can share a key sequence. */
static inline Uint32 ts_window_escape_time(const SDL_Event *event)
{
    Uint64 ticks=SDL_GetPerformanceCounter(), frequency=SDL_GetPerformanceFrequency();
    Uint32 now=SDL_GetTicks(), age=event->key.timestamp ? now-event->key.timestamp : 0;
    return (Uint32)(ticks/frequency*1000 + ticks%frequency*1000/frequency)-age;
}

static inline int ts_window_fullscreen(SDL_Window *window,int enabled)
{
    /* Switching between our own windows must not minimize a fullscreen view. */
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS,"0");
    return SDL_SetWindowFullscreen(window,enabled?SDL_WINDOW_FULLSCREEN_DESKTOP:0u);
}
/* SDL maps queued buttons and motion. Wheel coordinates appeared in 2.26,
   but SDL_render.c only started scaling them in 2.30.1. Check the linked
   runtime since the distribution may update it independently of headers. */
static inline void ts_window_logical_pointer(SDL_Renderer *renderer,const SDL_Event *e,int *x,int *y)
{
    if(e->type==SDL_MOUSEBUTTONDOWN || e->type==SDL_MOUSEBUTTONUP){*x=e->button.x;*y=e->button.y;return;}
    if(e->type==SDL_MOUSEMOTION){*x=e->motion.x;*y=e->motion.y;return;}
#if SDL_VERSION_ATLEAST(2,26,0)
    if(e->type==SDL_MOUSEWHEEL){
        SDL_version v;SDL_GetVersion(&v);
        *x=e->wheel.mouseX;*y=e->wheel.mouseY;
        if(v.major==2 && (v.minor<30 || (v.minor==30 && !v.patch))){
            float lx,ly;
            SDL_RenderWindowToLogical(renderer,*x,*y,&lx,&ly);
            *x=(int)lx;*y=(int)ly;
        }
        return;
    }
#endif
    int px,py;float lx,ly;SDL_GetMouseState(&px,&py);
    SDL_RenderWindowToLogical(renderer,px,py,&lx,&ly);*x=(int)lx;*y=(int)ly;
}
#endif
