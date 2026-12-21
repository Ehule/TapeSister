/* Checkpoints and clipboard codes share one format. Regenerate the room
   from its opening parameters, never from a partially played position. */
static const char *const cw_prefix[CW_CAMPAIGNS]={"MX","WH","MA","CW","CS","AD","AV"};

static CwLevel cw_current_level(void)
{
    const TsCwBoard *b=&cw.game;
    return (CwLevel){b->campaign,b->stage,b->opening_floor,b->stage_start,b->puzzle_seed};
}

static CwLevel cw_next_level(void)
{
    CwLevel level=cw_current_level();
    level.points=cw.game.board.points;
    level.floor=cw.game.pin_floor?cw.game.floor:(cw.game.floor+7)%CW_PLAYER;
    if(++level.stage>99999999){level.stage=1;level.seed++;}
    return level;
}

static void cw_level_code(CwLevel level,char *text,size_t size)
{
    const char *prefix=cw_prefix[level.campaign];
    if(level.campaign==CW_ENDLESS || level.campaign==CW_SHAPES)
        snprintf(text,size,"%s-%08X-%d-%u-%d",prefix,(unsigned)level.seed,level.stage,level.points,level.floor);
    else snprintf(text,size,"%s-%d-%u-%d",prefix,level.stage,level.points,level.floor);
}

static int cw_decimal(const char **cursor,unsigned limit,unsigned *value)
{
    const char *p=*cursor;
    unsigned n=0;
    if(*p<'0' || *p>'9')return 0;
    do{
        unsigned digit=(unsigned)(*p++-'0');
        if(n>limit/10 || (n==limit/10 && digit>limit%10) || p-*cursor>10)return 0;
        n=n*10+digit;
    }while(*p>='0' && *p<='9');
    *cursor=p;*value=n;return 1;
}

static int cw_level_parse(const char *code,int full,CwLevel *level)
{
    if(!code)return 0;
    const char *p=code+strspn(code," \t\r\n");
    int campaign=0;
    while(campaign<CW_CAMPAIGNS && SDL_strncasecmp(p,cw_prefix[campaign],2))campaign++;
    if(campaign==CW_CAMPAIGNS || p[2]!='-')return 0;
    p+=3;
    uint32_t seed=cw.game.puzzle_seed;
    if(campaign==CW_ENDLESS || campaign==CW_SHAPES){
        if(strspn(p,"0123456789abcdefABCDEF")!=8 || p[8]!='-')return 0;
        seed=(uint32_t)strtoul(p,NULL,16);p+=9;
    }
    unsigned stage,points=0,floor=(unsigned)cw.game.floor;
    if(!cw_decimal(&p,99999999,&stage) || !stage)return 0;
    if(*p=='-'){
        p++;
        if(!cw_decimal(&p,UINT_MAX,&points) || *p++!='-' ||
           !cw_decimal(&p,CW_PLAYER-1,&floor))return 0;
    }else if(full)return 0;
    if(p[strspn(p," \t\r\n")])return 0;
    *level=(CwLevel){campaign,(int)stage,(int)floor,points,seed};
    return 1;
}

static void cw_enter_level(CwLevel level)
{
    TsCwBoard *b=&cw.game;
    b->campaign=level.campaign;b->stage=level.stage;b->stage_start=level.points;
    b->floor=level.floor;b->puzzle_seed=level.seed;b->warehouse=0;b->match=1;
    cw.practice=cw.from_score=0;
}

static CwLevel cw_campaign_level(int campaign)
{
    if(cw.levels[campaign].stage)return cw.levels[campaign];
    /* The opening chamber teaches the switch before the double crossings. */
    if(campaign==CW_ADVENTURE)return (CwLevel){CW_ADVENTURE,1,cw.game.floor,0,cw.game.puzzle_seed};
    /* Keep the existing cross-campaign jump for an unplayed campaign. */
    CwLevel level=cw_current_level();
    level.campaign=campaign;level.floor=cw.game.floor;
    return level;
}

static void cw_resume(void)
{
    cw.last_campaign=-1;
    const char *path=SDL_getenv("TAPESISTER_COUNTERWEIGHT_PROGRESS");
    if(path){
        if(!*path || !strcmp(path,"off") ||
           SDL_strlcpy(cw.levels_path,path,sizeof cw.levels_path)>=sizeof cw.levels_path){
            cw.levels_path[0]=0;return;
        }
    }else{
        char *base=SDL_GetPrefPath("TapeSister","Counterweight");
        if(!base){cw_note("CANNOT OPEN PROGRESS FOLDER / CTRL+C COPIES YOUR LEVEL");return;}
        int n=snprintf(cw.levels_path,sizeof cw.levels_path,"%slevels.txt",base);
        SDL_free(base);
        if(n<0 || (size_t)n>=sizeof cw.levels_path){cw.levels_path[0]=0;return;}
    }
    SDL_RWops *file=SDL_RWFromFile(cw.levels_path,"rb");
    if(!file)return;
    char data[CW_CAMPAIGNS*48+1];
    size_t size=SDL_RWread(file,data,1,sizeof data);
    SDL_RWclose(file);
    if(size>=sizeof data || memchr(data,0,size))return;
    data[size]=0;
    /* The first valid line is the active campaign. Ignore damaged entries. */
    char *p=data,*end;
    while((end=strchr(p,'\n'))!=NULL){
        *end=0;
        CwLevel level;
        if(cw_level_parse(p,1,&level) && !cw.levels[level.campaign].stage){
            cw.levels[level.campaign]=level;
            if(cw.last_campaign<0)cw.last_campaign=level.campaign;
        }
        p=end+1;
    }
    if(cw.last_campaign<0)return;
    CwLevel level=cw.levels[cw.last_campaign];
    cw_enter_level(level);
    ts_cw_stage(&cw.game,level.stage,level.points);
    char note[72];
    snprintf(note,sizeof note,"RESUMED %s-%d / %u POINTS / CTRL+C COPIES LEVEL",cw_prefix[level.campaign],level.stage,level.points);
    cw_note(note);
}

static int cw_write_levels(int active)
{
    char tmp[sizeof cw.levels_path+8],data[CW_CAMPAIGNS*48];
    snprintf(tmp,sizeof tmp,"%s.tmp",cw.levels_path);
    size_t used=0;
    for(int i=0;i<CW_CAMPAIGNS;i++){
        CwLevel level=cw.levels[(active+i)%CW_CAMPAIGNS];
        if(!level.stage)continue;
        cw_level_code(level,data+used,sizeof data-used);
        used+=strlen(data+used);data[used++]='\n';
    }
    SDL_RWops *f=SDL_RWFromFile(tmp,"wb");
    if(!f)return 0;
    size_t written=SDL_RWwrite(f,data,1,used);
    if(SDL_RWclose(f) || written!=used)return 0;
#ifdef _WIN32
    /* SDL paths are UTF-8, including non-ASCII Windows profile names. */
    WCHAR from[sizeof tmp],to[sizeof cw.levels_path];
    return MultiByteToWideChar(CP_UTF8,0,tmp,-1,from,SDL_arraysize(from)) &&
        MultiByteToWideChar(CP_UTF8,0,cw.levels_path,-1,to,SDL_arraysize(to)) &&
        MoveFileExW(from,to,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
#else
    char error[128];
    return finish_atomic_file(tmp,cw.levels_path,error,sizeof error);
#endif
}

static void cw_checkpoint(void)
{
    if(!cw.levels_path[0] || cw.track.id || cw.score.home || cw.from_score || !cw.game.match || cw.game.warehouse<0)return;
    /* Win at the start of the exit animation, even if Esc cuts it short. */
    CwLevel level=cw.flight==1?cw_next_level():cw_current_level();
    CwLevel *old=&cw.levels[level.campaign];
    if(cw.practice && level.stage<=old->stage)return;
    cw.practice=0;
    if(cw.last_campaign==level.campaign && old->stage==level.stage && old->points==level.points &&
       old->seed==level.seed && old->floor==level.floor)return;
    *old=level;
    if(cw_write_levels(level.campaign))cw.last_campaign=level.campaign;
    else{
        cw.last_campaign=-1;
        cw_note("CANNOT SAVE PROGRESS / CTRL+C COPIES YOUR LEVEL");
    }
}
