#include "tapesister/tessa_shape.h"
#include <stdatomic.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

/* Like rack snapshots, curves back live engines, history, project workers
   and Gallery simultaneously. Publish once and retain through shutdown. */
typedef struct Curve {
    struct Curve *prev;
    uint32_t id;
    TsTessaShape shape;
} Curve;
static _Atomic(Curve *) curves;
static atomic_flag publishing=ATOMIC_FLAG_INIT;
static void release_curves(void)
{
    Curve *p=atomic_exchange(&curves,NULL);
    while(p){Curve *prev=p->prev;free(p);p=prev;}
}
static int valid_shape(const TsTessaShape *s)
{
    if(!s || !s->prompt[0] || s->prompt[TS_TESSA_PROMPT])return 0;
    for(int i=0;s->prompt[i];i++)if(s->prompt[i]<32 || s->prompt[i]>126)return 0;
    for(int i=0;i<TS_TESSA_BYTES;i++)if(s->levels[i])return 1;
    return 0;
}
const TsTessaShape *ts_tessa_get(uint32_t id)
{
    if(!id || id==UINT32_MAX)return NULL;
    for(const Curve *p=atomic_load(&curves);p;p=p->prev)if(p->id==id)return &p->shape;
    return NULL;
}
uint32_t ts_tessa_intern(const TsTessaShape *s)
{
    if(!valid_shape(s))return 0;
    while(atomic_flag_test_and_set(&publishing)){}
    Curve *head=atomic_load(&curves);
    uint32_t id=0;
    for(Curve *p=head;p;p=p->prev){
        if(p->shape.seed==s->seed && !strcmp(p->shape.prompt,s->prompt) &&
           !memcmp(p->shape.levels,s->levels,TS_TESSA_BYTES)){id=p->id;break;}
    }
    /* Bound retained memory, including on import of untrusted projects.
       An exhausted collection leaves the sounding card untouched. */
    if(!id && (!head || head->id<512)){
        Curve *p=malloc(sizeof *p);
        if(p){
            if(!head)atexit(release_curves);
            p->prev=head;p->id=id=head?head->id+1:1;p->shape=*s;
            atomic_store(&curves,p);
        }
    }
    atomic_flag_clear(&publishing);
    return id;
}
enum { CHUNK=512, ROWS=TS_TESSA_BYTES/CHUNK };
static const char digits[]="0123456789abcdef";
int ts_tessa_write(FILE *f,const char *prefix,int slot,uint32_t handle)
{
    const TsTessaShape *s=ts_tessa_get(handle);
    if(!s)return 0;
    uint8_t meta[4+TS_TESSA_PROMPT]={0};
    for(int i=0;i<4;i++)meta[i]=(uint8_t)(s->seed>>(8*i));
    memcpy(meta+4,s->prompt,strlen(s->prompt));
    for(int r=0;r<=ROWS;r++){
        const uint8_t *bytes=r?s->levels+(r-1)*CHUNK:meta;
        size_t n=r?CHUNK:sizeof meta;
        char line[CHUNK*2+1];
        for(size_t j=0;j<n;j++){
            line[2*j]=digits[bytes[j]>>4];line[2*j+1]=digits[bytes[j]&15];
        }
        line[n*2]=0;
        if(fprintf(f,"%sTessaShape%d.%d=%s\n",prefix,slot,r,line)<0)return 0;
    }
    return 1;
}
/* JACK uses small fixed stacks. Only a pointer belongs in executable
   thread-local storage. Allocate the frame buffer on the reader thread
   when a shape actually occurs and never on the audio callback. */
typedef struct {
    TsTessaShape shape;
    uint32_t *owner;
    unsigned next;
} Decoder;
static _Thread_local Decoder *pending;
void ts_tessa_read_reset(void)
{
    free(pending);pending=NULL;
}
static int decode_row(uint32_t *handle,const char *row,const char *hex)
{
    char *end;errno=0;
    unsigned long r=strtoul(row,&end,10);
    if(errno || end==row || *end || r>ROWS || *handle!=UINT32_MAX)return 0;
    if(!r){
        if(pending)return 0;
        pending=calloc(1,sizeof *pending);
        if(!pending)return 0;
        pending->owner=handle;
    }
    if(!pending || r!=pending->next || pending->owner!=handle)return 0;
    TsTessaShape *shape=&pending->shape;
    uint8_t meta[4+TS_TESSA_PROMPT];
    uint8_t *bytes=r?shape->levels+(r-1)*CHUNK:meta;
    size_t n=r?CHUNK:sizeof meta;
    if(strlen(hex)!=2*n)return 0;
    for(size_t j=0;j<n;j++){
        const char *a=strchr(digits,hex[2*j]),*b=strchr(digits,hex[2*j+1]);
        if(!a || !b)return 0;
        bytes[j]=(uint8_t)((a-digits)*16+(b-digits));
    }
    if(!r){
        for(int j=0;j<4;j++)shape->seed|=(uint32_t)meta[j]<<(8*j);
        memcpy(shape->prompt,meta+4,TS_TESSA_PROMPT);
    }
    pending->next=(unsigned)r+1;
    if(r==ROWS){
        uint32_t id=ts_tessa_intern(shape);
        if(!id)return 0;
        *handle=id;
    }
    return 1;
}
int ts_tessa_read(uint32_t *handle,const char *row,const char *hex)
{
    int ok=decode_row(handle,row,hex);
    if(!ok || *handle!=UINT32_MAX)ts_tessa_read_reset();
    return ok;
}
