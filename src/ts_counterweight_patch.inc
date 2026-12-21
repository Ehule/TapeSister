#include "tapesister/counterweight_patch.h"
#include <inttypes.h>
#include <errno.h>

void ts_cw_patch_default(TsCwPatch *p)
{
    *p=(TsCwPatch){.puzzle_seed=0x2cd10ffu,.stage=1,.pace=1,.balance=50,.root=2,.octave=1,
        .fm_octave=3,.bpm=60,.fade=6,.level=CW_DEFAULT_LEVEL,.resonance=64,.blend=72};
}

int ts_cw_patch_valid(const TsCwPatch *p)
{
    if(p->bank.source>=CW_SOURCES || (p->bank.locked|p->bank.cards)>=(1u<<CW_SLOTS))return 0;
    for(int i=0;i<CW_SLOTS;i++){
        if((p->bank.cards&(1u<<i)) && !p->bank.reference[i])return 0;
        if(p->bank.reference[i] && p->bank.parent[i])return 0;
        if(!p->bank.parent[i] && p->bank.variation[i])return 0;
    }
    return p->per_level<CW_LEVEL_MODES && p->route<CW_ROUTES && p->balance<=100 && p->stage>0 && p->stage<=99999999 && p->campaign<CW_CAMPAIGNS &&
        p->match<=1 && p->clock_mode<CW_CLOCKS && p->pace<4 && p->root<12 &&
        p->scale<CW_SCALES && p->octave<=3 && p->fm_octave>=1 && p->fm_octave<=5 &&
        p->tone<CW_TONES && p->floor<CW_PLAYER && (!p->bpm || (p->bpm>=30 &&
        p->bpm<=160 && !(p->bpm%5))) && p->fade<=12 && p->pin<=1 && p->quiet<CW_HIT_MODES &&
        p->clean<=1 && p->level<=100 && p->resonance<=100 && p->blend<=100;
}

int ts_cw_patch_write(FILE *f,const char *key,const TsCwPatch *p)
{
    if(!ts_cw_patch_valid(p))return 0;
    /* Keep writing the v3 layout for existing fixed-bank setups. */
    if(p->per_level){
        if(fprintf(f,"%s=4,%u,",key,(unsigned)p->per_level)<0)return 0;
    }else if(fprintf(f,"%s=3,",key)<0)return 0;
    if(fprintf(f,"%d,%d,%" PRIu32 ",%" PRIu32 ",%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,",
        p->route,p->balance,p->puzzle_seed,p->stage,p->campaign,p->match,p->clock_mode,p->pace,p->root,p->scale,
        p->octave,p->fm_octave,p->tone,p->floor,p->bpm,p->fade,p->pin,p->quiet,p->clean,p->level,
        p->resonance,p->blend)<0)return 0;
    const TsCwBankRecipe *b=&p->bank;
    if(fprintf(f,"%" PRIu32 ",%d,%d,%d",b->seed,b->source,b->locked,b->cards)<0)return 0;
    for(int i=0;i<CW_SLOTS;i++)
        if(fprintf(f,",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32,
           b->parent[i],b->variation[i],(uint32_t)(b->reference[i]>>32),(uint32_t)b->reference[i])<0)return 0;
    return fputc('\n',f)!=EOF;
}

static int cw_number(const char **text,uint32_t max,uint32_t *value,int comma)
{
    const char *s=*text;
    if(*s<'0' || *s>'9')return 0;
    char *end;errno=0;
    unsigned long x=strtoul(s,&end,10);
    if(errno || x>max || *end!=(comma?',':0))return 0;
    *value=(uint32_t)x;*text=end+comma;return 1;
}
int ts_cw_patch_read(TsCwPatch *out,const char *v)
{
    TsCwPatch p={.balance=50};
    int level_bank=!strncmp(v,"4,",2);
    int routing=level_bank || !strncmp(v,"3,",2);
    int bank=routing || !strncmp(v,"2,",2);
    if(!bank && strncmp(v,"1,",2))return 0;
    v+=2;
    if(level_bank){
        uint32_t mode;
        if(!cw_number(&v,CW_LEVEL_MODES-1,&mode,1))return 0;
        p.per_level=mode;
    }
    if(routing){
        uint32_t route,balance;
        if(!cw_number(&v,CW_ROUTES-1,&route,1) || !cw_number(&v,100,&balance,1))return 0;
        p.route=route;p.balance=balance;
    }
    if(!cw_number(&v,UINT32_MAX,&p.puzzle_seed,1) || !cw_number(&v,99999999,&p.stage,1))return 0;
    unsigned char *field[]={&p.campaign,&p.match,&p.clock_mode,&p.pace,&p.root,&p.scale,&p.octave,
        &p.fm_octave,&p.tone,&p.floor,&p.bpm,&p.fade,&p.pin,&p.quiet,&p.clean,&p.level,&p.resonance,&p.blend};
    for(unsigned i=0;i<sizeof(field)/sizeof(*field);i++){
        uint32_t x;
        if(!cw_number(&v,255,&x,bank || i+1<sizeof(field)/sizeof(*field)))return 0;
        *field[i]=(unsigned char)x;
    }
    if(bank){
        TsCwBankRecipe *b=&p.bank;
        uint32_t source,locked,cards;
        if(!cw_number(&v,UINT32_MAX,&b->seed,1) || !cw_number(&v,CW_SOURCES-1,&source,1) ||
           !cw_number(&v,4095,&locked,1) || !cw_number(&v,4095,&cards,1))return 0;
        b->source=source;b->locked=locked;b->cards=cards;
        for(int i=0;i<CW_SLOTS;i++){
            uint32_t hi,lo;
            if(!cw_number(&v,UINT32_MAX,&b->parent[i],1) || !cw_number(&v,UINT32_MAX,&b->variation[i],1) ||
               !cw_number(&v,UINT32_MAX,&hi,1) || !cw_number(&v,UINT32_MAX,&lo,i+1<CW_SLOTS))return 0;
            b->reference[i]=((uint64_t)hi<<32)|lo;
        }
    }
    if(!ts_cw_patch_valid(&p))return 0;
    *out=p;return 1;
}
