#ifndef TS_COUNTERWEIGHT_H
#define TS_COUNTERWEIGHT_H

#include "tapesister/sample.h"
#include "tapesister/counterweight_patch.h"

/* The player is piece zero. The plate has a separate, permanently rooted voice.
   Neither the board nor its history contains a project or audio pointer. */
enum { CW_STEEL, CW_GLASS, CW_WOOD, CW_STONE, CW_WATER, CW_BRASS,
       CW_COPPER, CW_FIRE, CW_WIND, CW_SPACE, CW_GOLD, CW_ARGENT, CW_PLAYER, CW_ORB, CW_MATERIALS };
enum { CW_CLASSIC_WAREHOUSES=64, CW_WAREHOUSES=1022 };
enum { CW_SIDE=8, CW_PIECES=17, CW_PLATE=CW_PIECES, CW_HISTORY=32, CW_SCALES=6 };
enum { CW_EMPTY=-1, CW_RIM=-2, CW_POST=-3, CW_SOCKET=-4 };
enum { CW_MIXED, CW_WAREHOUSE, CW_MATCH_ROOMS, CW_ENDLESS, CW_SHAPES, CW_ADVANCED, CW_ADVENTURE, CW_CAMPAIGNS };
enum { CW_NO_FORM, CW_LINE, CW_SQUARE, CW_ELBOW, CW_TEE, CW_ZIGZAG, CW_FORMS };
enum { CW_CLOCK, CW_SLOW, CW_RUSH, CW_UNTIMED, CW_CLOCKS };
enum { CW_STRESS_MS=5000, CW_SLIP_MS=5000, CW_RELOAD_MS=3000 };
enum { CW_STEP, CW_PUSH, CW_PULL, CW_PRESS };
enum { CW_AUTO_TONE, CW_PLATE_TONE, CW_SUB_TONE, CW_BELL_TONE, CW_TONES };
typedef struct { int x,y,material,kg; } TsCwPiece;
enum { CW_ECHO_OFF, CW_ECHO_GUIDED, CW_ECHO_MEMORY, CW_ECHO_BEATS=8 };
typedef struct {
    unsigned char cell[4],home,count,mode;
} TsCwEcho;
/* A B C D / C B A home. The player chooses A through D. */
static inline int ts_cw_echo_cell(const TsCwEcho *e,unsigned beat)
{
    return beat<4?e->cell[beat]:beat<7?e->cell[6-beat]:e->home;
}
typedef struct {
    TsCwPiece piece[CW_PIECES];
    int count,selected;
    /* Slots stay put after a clear so links and undo keep their identity. */
    unsigned cleared,groups,points,combo;
    unsigned earned,credited; /* score in this attempt and protected replay threshold */
    int chute; /* cargo slot waiting for the last, hinged delivery */
    uint64_t posts,voids,goals;
    unsigned char extra[CW_PIECES]; /* additional cubes on each footprint */
    /* Zero means the base material. Pad codes and explicit layers use
       material + 1 so a zero-initialized homogeneous stack stays valid. */
    unsigned char upper[CW_PIECES][2],pad[64];
    uint64_t filled;
    int advanced,pending,load_cell;
    unsigned reload_ms;
    float center_x,center_y; /* relative to the 8x8 centre */
    int socket,delivery,required; /* cell+1, cargo dock vs floor patch, material */
    int hatch,remaining;
    /* A movable silhouette. Offsets use board stride, labels use material+1
       or zero for any cube. The closed hatch is reserved for the player. */
    int form;
    unsigned char footprint[4],labels[4];
    int gate,fuse; /* zero or cell index plus one */
    TsCwEcho echo;
} TsCwLayout;
typedef struct { int piece,dir; } TsCwPush;
typedef struct {
    TsCwLayout board,custom,undo[CW_HISTORY];
    int history,floor,root,scale,drop,x,y,facing;
    float tilt[2],speed[2],resonance,level;
    /* Live orientation in degrees. Physics, routes and grid use deck axes. */
    float yaw;
    int free_gravity;
    unsigned seed,visits[64],turn,rest,walking;
    int path[65],steps;
    int campaign,warehouse; /* Warehouse -1 is a local room. */
    unsigned stress_ms,slip_ms,trim_ms;
    int under_load;
    unsigned char loading[CW_PIECES];
    int shape,initial_count,octave,fm_octave,bpm,fade_seconds,pin_floor;
    float fm_blend;
    TsCwPiece forecast;
    int stage,opening_floor,match,tone,quiet_robot,clean,push_only;
    unsigned stage_start,clock_ms,clock_mode,arrivals;
    /* A verified sequence of pushes, stored in reverse order. */
    TsCwPush route[120],opening_route[120];
    uint64_t reserved,opening_reserved;
    uint32_t puzzle_seed;
} TsCwBoard;
typedef struct {
    int body,dx,dy;
    float hit,rub;
    unsigned cleared;
    int over,escape,space,reused,unlocked,blast,patched,stacked;
    unsigned stack_bonus,penalty,peeled;
    int slid,returned,delivered,jammed,arrival,reset,restored,ballast,pushed;
} TsCwAction;
static inline int ts_cw_hinged(const TsCwLayout *a){
    return a->chute && a->groups==3 && !(a->cleared&(1u<<a->chute));}
static inline int ts_cw_goal(const TsCwBoard *b){
    if(b->board.form)return 4;
    if(b->campaign==CW_ENDLESS){
        if(b->stage<=10)return 2+(b->stage-1)/6;
        if(b->stage<=25)return 3+(b->stage/2)%2;
        if(b->stage<=50)return 4+(b->stage/2)%2;
        if(b->stage<=100)return 5+(b->stage/2)%2;
        return 6+(b->stage/2)%3;
    }
    static const int sizes[]={6,4,5,7,4,6,5,8};
    return b->stage<5?b->stage+1:sizes[(b->stage-5)%8];
}
static inline int ts_cw_units(const TsCwLayout *a,int i){return 1+a->extra[i];}
static inline int ts_cw_layer(const TsCwLayout *a,int i,int k){
    return k && a->upper[i][k-1]?a->upper[i][k-1]-1:a->piece[i].material;}
static inline int ts_cw_top(const TsCwLayout *a,int i){
    return ts_cw_layer(a,i,a->extra[i]);}
static inline int ts_cw_mixed(const TsCwLayout *a,int i){
    for(int k=1;k<=a->extra[i];k++)if(ts_cw_layer(a,i,k)!=a->piece[i].material)return 1;
    return 0;}
static inline int ts_cw_jammed(const TsCwLayout *a,int i){
    if(a->extra[i]!=2)return 0;
    int bottom=a->piece[i].material,middle=ts_cw_layer(a,i,1),top=ts_cw_top(a,i);
    return bottom!=middle && middle!=top && top!=bottom;}
int ts_cw_load(const TsCwLayout *,int);
int ts_cw_trim(TsCwBoard *,unsigned elapsed);
int ts_cw_gravity(TsCwBoard *,unsigned elapsed,TsCwAction *);
static inline int ts_cw_stack_locked(const TsCwBoard *b,int i){
    return b->match && i>0 && i<b->board.count && b->board.extra[i];}
int ts_cw_read_room(TsCwBoard *,const char *text);
const char *ts_cw_room(const TsCwBoard *);
enum { CW_CHAMBERS=8 };
typedef struct {
    const char *name;
    uint64_t key[2],span[2];
} TsCwPassage;
TsCwPassage ts_cw_passage(const TsCwBoard *);
int ts_cw_can_stack(const TsCwLayout *,int,int);
static inline int ts_cw_fixed_loads(const TsCwLayout *a){return a->goals || a->form;}
static inline int ts_cw_free_deck(const TsCwBoard *b){
    const TsCwLayout *a=&b->board;
    return !b->match && !ts_cw_fixed_loads(a) && !a->pending && !a->echo.mode &&
           !a->socket && !a->gate && !a->fuse && !a->chute;
}
static inline int ts_cw_gravity_active(const TsCwBoard *b){
    return b->match ? b->board.advanced : b->free_gravity && ts_cw_free_deck(b);
}
static inline unsigned ts_cw_sets(const TsCwBoard *b){return b->board.form?1u:b->stage<4?3u:2u;}
extern const char *const ts_cw_form[CW_FORMS];
unsigned ts_cw_fit(const TsCwLayout *a);
static inline int ts_cw_open(const TsCwBoard *b){
    if(b->board.goals)return b->match && b->board.hatch>=0;
    return b->match && !b->board.gate && !b->board.fuse && !b->board.socket && b->board.groups>=ts_cw_sets(b);}
static inline int ts_cw_full(const TsCwLayout *a){return a->count==CW_PIECES && !a->cleared;}
/* Toggle matching and report any groups resolved on entry as one action. */
TsCwAction ts_cw_match(TsCwBoard *);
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
/* No planned step returns zero. Only a player request may recover a room. */
int ts_cw_pilot(TsCwBoard *,TsCwAction *);
int ts_cw_echo_start(TsCwBoard *,int mode);
int ts_cw_echo_valid(const TsCwLayout *);
int ts_cw_echo_direction(const TsCwLayout *);
enum { CW_UNCERTAIN, CW_SOLVABLE, CW_BLOCKED };
/* One-shot controller queries. A search budget is never proof of a loss. */
int ts_cw_check(const TsCwBoard *);
int ts_cw_recover(TsCwBoard *,TsCwAction *,int restart);
int ts_cw_hint(const TsCwBoard *,TsCwAction *,TsCwPiece *drop);

/* Control side prepares coefficients, sample-rate conversion and note choices.
   The audio side has bounded voices, no scene traversal or allocation. */
typedef struct {
    double cosine[3],sine[3];
    float decay,brightness,friction,left,right,drive,air;
    float flutter,sweep,grain,release_decay,bloom;
    float sample_step;
    unsigned char layers,material[3];
} TsCwTone;
enum { CW_METALS=5, CW_PARTIALS=5 };
typedef struct {
    uint16_t steps;
    float pan,level,heat;
    struct { float a,b; } poles[CW_PARTIALS];
} TsCwMetal;
typedef struct {
    TsCwTone tone[CW_PIECES+1];
    struct {float a,b,pan;} echo[CW_ECHO_BEATS];
    unsigned echo_count;
    unsigned count,rate;
    float slew,fade,impact_decay,rub_decay,level;
    unsigned cleared;
    int quiet_robot,follow_fm;
    float strain,fm_step,space,fm_blend,wind,creak;
    unsigned char units[CW_MATERIALS];
    int bpm;
    TsCwMetal rhythm[CW_METALS];
    unsigned delay[4];
} TsCwProgram;
typedef struct {
    double x[3],y[3];
    float left,right,hit,rub,ring,filter,excitation,air,shade,release;
    unsigned pos;
    float position[3],last_sample,from,blend;
} TsCwVoice;
typedef struct { float *data; unsigned frames; } TsCwTexture;
typedef struct {
    TsCwTexture texture[CW_SLOTS];
    float gain[CW_SLOTS];
} TsCwBank;
typedef struct { uint64_t id; int material,shuffled; } TsCwBinding;
typedef struct TsCwSynth {
    TsCwProgram program;
    const TsCwBinding *bindings;
    int binding_count;
    uint64_t binding_epoch;
    uint32_t phase;
    unsigned step;
    /* One damped voice per eighth note. Retuning affects future attacks. */
    struct {float x,y,a,b,pan;} echo[CW_ECHO_BEATS];
    unsigned echo_seen,echo_active;
    float echo_pulse,echo_pan;
    float fm_mix,wind,air_lp[2],drift,creak;
    struct {float x[CW_PARTIALS],y[CW_PARTIALS],peak;} metal[CW_METALS];
    struct TsCwSynth *previous; /* optional caller-owned release bank */
    unsigned fade_left,fade_length;
    TsCwVoice voice[CW_PIECES+1];
    TsCwTexture texture[CW_PIECES];
    TsCwTexture fm;
    const TsCwBank *bank;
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
typedef struct {float a,b,c,k,lp,bp,hp,l,r;} TsCwBand;
typedef struct {float left[2],right[2],l,r;} TsCwBandState;
typedef struct {TsCwBand band[CW_SLOTS];unsigned active;} TsCwFilterPlan;
typedef struct {
    TsCwFilterPlan plan;
    TsCwBandState state[CW_SLOTS];
    float target,amount,echo_dip;
} TsCwFilter;
void ts_cw_filter_prepare(const TsCwBoard *,unsigned rate,TsCwFilterPlan *);
void ts_cw_filter_set(TsCwFilter *,const TsCwFilterPlan *);
TsStereoFrame ts_cw_process(TsCwSynth *,TsCwFilter *,TsStereoFrame input,float program,TsStereoFrame *take);
void ts_cw_prepare(const TsCwBoard *,unsigned rate,TsCwProgram *);
void ts_cw_start(TsCwSynth *);
void ts_cw_transition(TsCwSynth *s,TsCwSynth *previous,unsigned seconds);
void ts_cw_strike(TsCwSynth *,TsCwAction action);
TsStereoFrame ts_cw_mix(TsCwSynth *);
int ts_cw_texture(TsCwTexture *out,const TsSample *,size_t first,size_t last,unsigned rate);
void ts_cw_modulate(void *,uint64_t epoch,uint64_t id,float *left,float *right);
#endif
