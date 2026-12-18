#ifndef TS_COUNTERWEIGHT_H
#define TS_COUNTERWEIGHT_H

#include "tapesister/sample.h"

/* The player is piece zero. The plate has a separate, permanently rooted voice.
   Neither the board nor its history contains a project or audio pointer. */
enum { CW_STEEL, CW_GLASS, CW_WOOD, CW_STONE, CW_WATER, CW_BRASS,
       CW_COPPER, CW_FIRE, CW_WIND, CW_SPACE, CW_ROBOT, CW_ORB, CW_MATERIALS };
enum { CW_SIDE=8, CW_PIECES=17, CW_PLATE=CW_PIECES, CW_HISTORY=32, CW_SCALES=6 };
enum { CW_EMPTY=-1, CW_RIM=-2, CW_POST=-3 };
enum { CW_CLOCK, CW_SLOW, CW_RUSH, CW_UNTIMED, CW_CLOCKS };
enum { CW_STEP, CW_PUSH, CW_PULL, CW_PRESS };
enum { CW_AUTO_TONE, CW_PLATE_TONE, CW_SUB_TONE, CW_BELL_TONE, CW_TONES };
typedef struct { int x,y,material,kg; } TsCwPiece;
typedef struct {
    TsCwPiece piece[CW_PIECES];
    int count,selected;
    /* Slots stay put after a clear so links and undo keep their identity. */
    unsigned cleared,groups,points,combo;
    uint64_t posts;
    int hatch,remaining;
    int gate,fuse; /* zero or cell index plus one */
} TsCwLayout;
typedef struct {
    TsCwLayout board,undo[CW_HISTORY];
    int history,floor,root,scale,drop,x,y,facing;
    float tilt[2],speed[2],resonance,level;
    unsigned seed,visits[64],turn,rest,walking;
    int path[65],steps;
    int stage,match,tone,quiet_robot,clean,push_only;
    unsigned stage_start,clock_ms,clock_mode,arrivals;
    /* A verified sequence of pushes, stored in reverse order. */
    struct { int piece,dir; } route[32];
    uint64_t reserved;
} TsCwBoard;
typedef struct {
    int body,dx,dy;
    float hit,rub;
    unsigned cleared;
    int over,escape,space,reused,unlocked,blast;
} TsCwAction;
static inline int ts_cw_goal(const TsCwBoard *b){return b->stage<5?b->stage+1:6;}
static inline unsigned ts_cw_sets(const TsCwBoard *b){return b->stage<4?3u:2u;}
static inline int ts_cw_open(const TsCwBoard *b){return b->match && !b->board.gate && !b->board.fuse && b->board.groups>=ts_cw_sets(b);}
static inline int ts_cw_full(const TsCwLayout *a){return a->count==CW_PIECES && !a->cleared;}
void ts_cw_match(TsCwBoard *);
unsigned ts_cw_interval(const TsCwBoard *);
int ts_cw_incoming(const TsCwBoard *,TsCwPiece *);
int ts_cw_clock(TsCwBoard *,unsigned elapsed,TsCwAction *);
int ts_cw_vacant(const TsCwLayout *,int x,int y);
void ts_cw_stage(TsCwBoard *,int stage,unsigned points);
float ts_cw_strain(const TsCwBoard *);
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
    float decay,brightness,friction,left,right,drive,air;
} TsCwTone;
typedef struct {
    TsCwTone tone[CW_PIECES+1];
    unsigned count,rate;
    float slew,fade,impact_decay,rub_decay,level;
    unsigned cleared;
    int quiet_robot,follow_fm;
    float strain,fm_step,space;
    unsigned delay[4];
} TsCwProgram;
typedef struct {
    double x[3],y[3];
    float left,right,hit,rub,ring,filter,excitation,air;
    unsigned pos;
} TsCwVoice;
typedef struct { float *data; unsigned frames; } TsCwTexture;
typedef struct {
    TsCwProgram program;
    TsCwVoice voice[CW_PIECES+1];
    TsCwTexture texture[CW_PIECES];
    TsCwTexture fm;
    float fm_position,fm_level,fm_value,fm_from,fm_fade,strain;
    uint32_t noise;
    int playing;
    float gain,peak[2];
    uint64_t frames;
    /* One optional live control link per piece, scoped by scene generation. */
    struct { uint64_t epoch,id; } link[CW_PIECES];
    unsigned card_seen;
    float low[2],sweep,space,burst;
    /* Fixed-size stereo feedback delay network. No allocation in mix. */
    float delay[4][4096],damped[4];
    unsigned cursor[4],tail;
} TsCwSynth;
void ts_cw_prepare(const TsCwBoard *,unsigned rate,TsCwProgram *);
void ts_cw_start(TsCwSynth *);
void ts_cw_strike(TsCwSynth *,TsCwAction action);
TsStereoFrame ts_cw_mix(TsCwSynth *);
int ts_cw_texture(TsCwTexture *out,const TsSample *,size_t first,size_t last,unsigned rate);
void ts_cw_modulate(void *,uint64_t epoch,uint64_t id,float *left,float *right);
#endif
