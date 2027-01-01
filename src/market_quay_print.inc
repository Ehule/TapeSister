/* A paper score is an ordinary bitmap. Only the row of ink samples and
   the two registration marks are read back. It carries no sound or paths. */
enum { Q_INK=0x201c2c, Q_PAPER=0xe5ceb0, Q_RED=0xad4236, Q_CARD_W=960, Q_CARD_H=540 };
static int quay_write_print(const Quay *q,const char *path)
{
    Market *p=calloc(1,sizeof *p);
    if(!p)return 0;
    p->quality=HIGH;p->quay.ink=quay_ink(q);
    p->w=Q_CARD_W;p->h=Q_CARD_H;
    p->cx=1.54f;p->cy=1.57f;p->c=p->level=1;p->focal=526;
    world(p);rect(p,0,0,W,H,0xefe2c9);
    rect(p,13,12,614,335,0xc5ac91);rect(p,14,13,612,333,0xefe2c9);
    quay_sheet(p,4.36f,0,1);
    int ink=quay_ink(q);
    label(p,405,50,1,"SESTRA    /    BELL QUAY",Q_RED);
    rect(p,405,68,193,1,Q_RED);
    label(p,405,93,2,quay_title(q),Q_INK);
    const char *name=q->loan && ink==Q_SEAT?"THE ARTIST AT THE WINDOWS":
                     q->loan && ink==Q_FOLD?"THE ARTIST ON THE FLOOR":"THE VISITING PRINTMAKER";
    label(p,405,126,1,name,Q_INK);
    label(p,405,182,1,"READ EACH OPENING FOR HALF",Q_INK);
    label(p,405,196,1,"A SECOND. TURN THE PAGE OVER",Q_INK);
    label(p,405,210,1,"AND PLAY WHAT REMAINS.",Q_INK);
    for(int i=0;i<12;i++){
        rect(p,415+15*i,260,10,23,quay_bit(q,i)?Q_INK:Q_PAPER);
        rect(p,415+15*i,286,10,1,Q_RED);
    }
    rect(p,405,265,6,12,Q_RED);rect(p,594,265,6,12,Q_RED);
    char line[46];snprintf(line,sizeof line,"EDITION  %04d    /    6 SECONDS",ink);
    label(p,405,307,1,line,Q_RED);
    SDL_Surface *f=SDL_CreateRGBSurfaceWithFormatFrom(p->rgb,p->w,p->h,32,MAX_W*sizeof(Color),SDL_PIXELFORMAT_RGB888);
    int ok=f && SDL_SaveBMP(f,path)==0;
    SDL_FreeSurface(f);free(p);return ok;
}
static void quay_save_print(Quay *q)
{
    char *dir=SDL_GetPrefPath("TapeSister","LowMarket");
    int ok=0;
    if(dir){
        for(int i=0;i<100;i++){
            char *path=NULL;
            if(SDL_asprintf(&path,"%sBell-Quay-%04d-%02d.bmp",dir,quay_ink(q),i)<0)break;
            SDL_RWops *exists=SDL_RWFromFile(path,"rb");
            if(exists)SDL_RWclose(exists);
            else ok=quay_write_print(q,path);
            SDL_free(path);
            if(!exists)break;
        }
        SDL_free(dir);
    }
    quay_note(q,ok?"EDITION SAVED    /    F3  SHOW PRINTS AND TAKES":"COULD NOT SAVE PRINT");
}
static int quay_read_print(const char *path)
{
    if(!path)return -1;
    SDL_RWops *f=SDL_RWFromFile(path,"rb");
    if(!f)return -1;
    int ink=-1;
    /* Only accept the fixed uncompressed 24-bit bitmap produced above. */
    if(SDL_RWsize(f)==54+3*Q_CARD_W*Q_CARD_H && SDL_ReadLE16(f)==0x4d42 &&
       SDL_RWseek(f,10,RW_SEEK_SET)==10 && SDL_ReadLE32(f)==54 && SDL_ReadLE32(f)==40 &&
       SDL_ReadLE32(f)==Q_CARD_W && SDL_ReadLE32(f)==Q_CARD_H && SDL_ReadLE16(f)==1 &&
       SDL_ReadLE16(f)==24 && SDL_ReadLE32(f)==0){
        ink=0;
        for(int i=-1;i<=12;i++){
            int x=(i<0?408:i==12?597:420+15*i)*3/2;
            Sint64 at=54+3*((Q_CARD_H-1-406)*Q_CARD_W+x);
            Uint8 rgb[3];
            if(SDL_RWseek(f,at,RW_SEEK_SET)!=at || SDL_RWread(f,rgb,1,3)!=3){ink=-1;break;}
            Color c=rgb[0]|(rgb[1]<<8)|(rgb[2]<<16);
            if(i<0 || i==12){if(c!=Q_RED){ink=-1;break;}}
            else if(c==Q_INK)ink|=1<<i;
            else if(c!=Q_PAPER){ink=-1;break;}
        }
    }
    SDL_RWclose(f);return ink;
}
