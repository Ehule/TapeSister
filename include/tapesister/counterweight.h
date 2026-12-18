#ifndef TS_COUNTERWEIGHT_H
#define TS_COUNTERWEIGHT_H

#include "tapesister/sample.h"

/* The robot is piece zero. The plate has a separate, permanently rooted voice.
   Neither the board nor its history contains a project or audio pointer. */
enum { CW_STEEL, CW_GLASS, CW_WOOD, CW_STONE, CW_WATER, CW_ROBOT, CW_MATERIALS };
enum { CW_SIDE=8, CW_PIECES=13, CW_PLATE=CW_PIECES, CW_HISTORY=32, CW_SCALES=6 };
enum { CW_STEP, CW_PUSH, CW_PULL, CW_PRESS };
typedef struct { int x,y,material,kg; } TsCwPiece;
typedef struct {
    TsCwPiece piece[CW_PIECES];
    int count,selected;
} TsCwLayout;
typedef struct {
    TsCwLayout board,undo[CW_HISTORY];
    int history,floor,root,scale,drop,x,y,facing;
    float tilt[2],speed[2],resonance,level;
    unsigned seed,visits[64],turn,rest,walking;
    int path[65],steps;
} TsCwBoard;
typedef struct { int body,dx,dy; float hit,rub; } TsCwAction;
extern const char *const ts_cw_material[CW_MATERIALS], *const ts_cw_scale[CW_SCALES];
void ts_cw_init(TsCwBoard *);
int ts_cw_at(const TsCwLayout *,int x,int y);
void ts_cw_balance(const TsCwLayout *,float target[2]);
int ts_cw_tick(TsCwBoard *,float dt);
int ts_cw_move(TsCwBoard *,int dx,int dy,int mode,TsCwAction *);
int ts_cw_drop(TsCwBoard *,TsCwAction *);
int ts_cw_undo(TsCwBoard *);
void ts_cw_mass(TsCwBoard *,int delta);
int ts_cw_pilot(TsCwBoard *,TsCwAction *);

/* Control side prepares coefficients, sample-rate conversion and note choices.
   The audio side has bounded voices, no scene traversal or allocation. */
typedef struct {
    double cosine[3],sine[3];
    float decay,brightness,friction,left,right,drive;
} TsCwTone;
typedef struct {
    TsCwTone tone[CW_PIECES+1];
    unsigned count,rate;
    float slew,fade,impact_decay,rub_decay,level;
} TsCwProgram;
typedef struct {
    double x[3],y[3];
    float left,right,hit,rub,ring,filter,excitation;
    unsigned pos;
} TsCwVoice;
typedef struct { float *data; unsigned frames; } TsCwTexture;
typedef struct {
    TsCwProgram program;
    TsCwVoice voice[CW_PIECES+1];
    TsCwTexture texture[CW_PIECES];
    uint32_t noise;
    int playing;
    float gain,peak[2];
    uint64_t frames;
    /* One optional live control link per piece, scoped by scene generation. */
    struct { uint64_t epoch,id; } link[CW_PIECES];
} TsCwSynth;
void ts_cw_prepare(const TsCwBoard *,unsigned rate,TsCwProgram *);
void ts_cw_start(TsCwSynth *);
void ts_cw_strike(TsCwSynth *,TsCwAction action);
TsStereoFrame ts_cw_mix(TsCwSynth *);
int ts_cw_texture(TsCwTexture *out,const TsSample *,size_t first,size_t last,unsigned rate);
void ts_cw_modulate(void *,uint64_t epoch,uint64_t id,float *left,float *right);
#endif
