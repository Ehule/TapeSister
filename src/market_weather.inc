/* Simulation minutes, independent of the audio clock. The two-day forecast
   gives the same hour different weather on successive days. */
enum { SKY_CLEAR, SKY_RAIN, SKY_STORM, SKY_FOG, SKY_COUNT, CITY_DAY=1440, FORECAST=2880 };
enum { STORM_PARTS=3, STORM_FULL=7 };
static const char *const sky_names[SKY_COUNT]={"CLEAR","RAIN","STORM","MIST"};
static const struct { int minute,sky; } fronts[]={
    {0,SKY_FOG},{240,SKY_RAIN},{360,SKY_CLEAR},{720,SKY_RAIN},{900,SKY_CLEAR},
    {1020,SKY_RAIN},{1080,SKY_STORM},{1230,SKY_FOG},{1320,SKY_CLEAR},
    {1440,SKY_RAIN},{1545,SKY_STORM},{1665,SKY_CLEAR},{1800,SKY_FOG},
    {1950,SKY_RAIN},{2070,SKY_STORM},{2190,SKY_CLEAR},{2445,SKY_FOG},
    {2610,SKY_RAIN},{2730,SKY_CLEAR}
};
static int front_at(int clock)
{
    int i=(int)SDL_arraysize(fronts)-1;
    while(i>0 && clock<fronts[i].minute)i--;
    return i;
}
static int sky_at(int clock){return fronts[front_at(clock)].sky;}
static int next_front(int clock,int storm)
{
    int n=front_at(clock);
    do{n=(n+1)%(int)SDL_arraysize(fronts);}while(storm && fronts[n].sky!=SKY_STORM);
    return fronts[n].minute;
}
static int night_at(int clock){return clock%CITY_DAY<360 || clock%CITY_DAY>=1200;}
static void time_text(char *out,size_t n,int clock)
{
    snprintf(out,n,"%02d:%02d",clock/60%24,clock%60);
}
/* First and second shop shifts overlap through the afternoon. Every desk
   works via the resident's tape after closing, including its chapter card. */
static int on_duty(int clock,int room,int who)
{
    int h=clock/60%24;
    int start=who?10+room:6+room,end=who?22+room:18+room;
    if(sky_at(clock)==SKY_STORM){
        if(room==2 && !who)return 1;
        if(room==1 && who)return 0;
    }
    return h>=start && h<end;
}
typedef struct {
    float fraction,bolt,thunder,flash,grace;
    int page,hold,heard,lead,playing,failed,started,changed,quiet;
    unsigned strike;
    char note[72];
} Weather;
typedef struct { const char *place; float x,z; } Address;
enum { AT_WORK, AT_DAWN, AT_NIGHT, IN_RAIN, IN_STORM, IN_FOG, SHIFTS };
/* Order follows the East Line cast. Street conversation, tram stops,
   map pins and sound sources always read the same appointment. */
static const Address rounds[SHIFTS][6]={
    {{"SALT CUT",86,26},{"ECHO COURT",36.9f,37.4f},{"ARC YARDS",108,49},
     {"BELL QUAY",86,4},{"NORTH WALK",73,46},{"FOUNDRY",64,3}},
    {{"WEST LOCK",2,39},{"LOW MARKET",2,18},{"SALT CUT",87,28},
     {"FOUNDRY",65,18},{"GARDENS",19,53},{"NORTH LINE",45,63}},
    {{"BELL QUAY",109,4},{"CUT THROUGH",54,34.5f},{"HIGH WIRE",48,67},
     {"ARC YARDS",110,40},{"ECHO COURT",28,37},{"TAPE ROW",13.5f,3.25f}},
    {{"GLASSHOUSE",16,47.1f},{"OLD BRIDGE",2,13},{"PUMP HOUSE",93,24},
     {"BELL QUAY",101,1},{"TRAM SHED",66,39},{"NORTH LINE",41,47}},
    {{"GLASSHOUSE",15,47.4f},{"LOW MARKET",1,18},{"ARC YARDS",112,47},
     {"KILN NINE",106,3},{"ECHO COURT",37,37},{"HIGH WIRE",45,67.4f}},
    {{"SALT CUT",89,20},{"TAPE ROW",12.8f,3.36f},{"NORTH LINE",41,42},
     {"CUT THROUGH",61,34},{"GARDENS",17,47},{"ECHO COURT",30,38}}
};
static Address appointment(int clock,int id)
{
    int h=clock/60%24,sky=sky_at(clock);
    /* Overnight crews shelter elsewhere even during a shower. */
    int shift=sky==SKY_STORM?IN_STORM:sky==SKY_RAIN && !(night_at(clock) && (id&1))?IN_RAIN:
        sky==SKY_FOG && !((id&1) && h<6)?IN_FOG:
        h<6+id%3 || h>=19+id%4?AT_NIGHT:h<10+id%3?AT_DAWN:AT_WORK;
    return rounds[shift][id];
}
static const struct { int person;const char *name,*clue;Color color; } circuit_voice[]={
    {0,"RAIN GLASS","LIN HEARS D IN THE LEAKS. NERA KNOWS WHICH PANE.",0x85ddff},
    {2,"ARC COIL","NIKA FOUND A LIVE COIL UNDER THE TRAM WIRES.",0xffbc6b},
    {5,"LONG WIRE","TEV IS TAPING THE WIND ON THE HIGH WIRE.",0xf8a0cf}
};
/* Sound, projected light and colour share these three physical returns. */
static const float sky_return[3][2]={{30,35},{33,37.2f},{36,35}};
static int voice_of(int id)
{
    for(int i=0;i<STORM_PARTS;i++)if(circuit_voice[i].person==id)return i;
    return -1;
}
static int storm_next(const Weather *s)
{
    for(int i=0;i<STORM_PARTS;i++)if(!(s->heard&(1<<i)))return circuit_voice[i].person;
    return 9; /* Echo Court */
}
static void weather_note(Weather *s,const char *line)
{
    SDL_strlcpy(s->note,line,sizeof s->note);s->flash=3.2f;
}
static int read_weather(SDL_RWops *io,Weather *s,Walker *p)
{
    Uint8 data[7];
    if(!io || SDL_ReadLE32(io)!=0x15015345 || SDL_RWread(io,data,1,7)!=7)return 0;
    int t=data[0]+256*data[1];
    if(t>=FORECAST || data[2]>=PACES || data[3]>1 || data[4]>STORM_FULL ||
       data[5]>=STORM_PARTS || (data[4] && !(data[4]&(1<<data[5]))) || data[6]>1)return 0;
    p->clock=t;p->pace=data[2];s->hold=data[3];s->heard=data[4];s->lead=data[5];s->quiet=data[6];
    return 1;
}
static int write_weather(SDL_RWops *io,const Weather *s,const Walker *p)
{
    Uint8 data[7]={(Uint8)p->clock,(Uint8)(p->clock>>8),(Uint8)p->pace,
        (Uint8)s->hold,(Uint8)s->heard,(Uint8)s->lead,(Uint8)s->quiet};
    return io && SDL_WriteLE32(io,0x15015345) && SDL_RWwrite(io,data,1,7)==7;
}
static void weather_io(Weather *s,Walker *p,int save)
{
#ifdef TS_SESTRA_TEST
    (void)s;(void)p;(void)save;
#else
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket"),*path=NULL;
    if(dir)SDL_asprintf(&path,"%ssestra-sky.sav",dir);
    SDL_free(dir);
    SDL_RWops *io=path?SDL_RWFromFile(path,save?"wb":"rb"):NULL;
    SDL_free(path);
    if(save)s->failed=!write_weather(io,s,p);
    else read_weather(io,s,p);
    if(io && SDL_RWclose(io) && save)s->failed=1;
#endif
}
