#include "tapesister/counterweight_patch.h"
#include <inttypes.h>
#include <errno.h>

void ts_cw_patch_default(TsCwPatch *p)
{
    *p=(TsCwPatch){.puzzle_seed=0x2cd10ffu,.stage=1,.pace=1,.root=2,.octave=1,
        .fm_octave=3,.bpm=60,.fade=6,.level=62,.resonance=64,.blend=72};
}

int ts_cw_patch_valid(const TsCwPatch *p)
{
    return p->stage>0 && p->stage<=99999999 && p->campaign<CW_CAMPAIGNS &&
        p->match<=1 && p->clock_mode<CW_CLOCKS && p->pace<4 && p->root<12 &&
        p->scale<CW_SCALES && p->octave<=3 && p->fm_octave>=1 && p->fm_octave<=5 &&
        p->tone<CW_TONES && p->floor<CW_PLAYER && (!p->bpm || (p->bpm>=30 &&
        p->bpm<=160 && !(p->bpm%5))) && p->fade<=12 && p->pin<=1 && p->quiet<=1 &&
        p->clean<=1 && p->level<=100 && p->resonance<=100 && p->blend<=100;
}

int ts_cw_patch_write(FILE *f,const char *key,const TsCwPatch *p)
{
    return ts_cw_patch_valid(p) &&
        fprintf(f,"%s=1,%" PRIu32 ",%" PRIu32 ",%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
        key,p->puzzle_seed,p->stage,p->campaign,p->match,p->clock_mode,p->pace,p->root,p->scale,
        p->octave,p->fm_octave,p->tone,p->floor,p->bpm,p->fade,p->pin,p->quiet,p->clean,p->level,
        p->resonance,p->blend)>0;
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
    TsCwPatch p={0};
    if(strncmp(v,"1,",2))return 0;
    v+=2;
    if(!cw_number(&v,UINT32_MAX,&p.puzzle_seed,1) || !cw_number(&v,99999999,&p.stage,1))return 0;
    unsigned char *field[]={&p.campaign,&p.match,&p.clock_mode,&p.pace,&p.root,&p.scale,&p.octave,
        &p.fm_octave,&p.tone,&p.floor,&p.bpm,&p.fade,&p.pin,&p.quiet,&p.clean,&p.level,&p.resonance,&p.blend};
    for(unsigned i=0;i<sizeof(field)/sizeof(*field);i++){
        uint32_t x;
        if(!cw_number(&v,255,&x,i+1<sizeof(field)/sizeof(*field)))return 0;
        *field[i]=(unsigned char)x;
    }
    if(!ts_cw_patch_valid(&p))return 0;
    *out=p;return 1;
}
