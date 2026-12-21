/* Reproduce the Warehouse extension from Boxoban medium/train/001.txt.
   cc -O2 -std=c11 -Iinclude tools/counterweight_warehouse.c src/ts_counterweight.c -lm -o /tmp/cw-rooms
   /tmp/cw-rooms < 001.txt > /tmp/extension.inc
   cmp /tmp/extension.inc src/ts_counterweight_expansion.inc
   Compile with the same solver bounds as the game. Never generate during play. */
#include "tapesister/counterweight.h"
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int source,pushes,start; uint64_t floor,boxes,goals; } Room;
static int by_difficulty(const void *left,const void *right)
{
    const Room *a=left,*b=right;
    return a->pushes==b->pushes?a->source-b->source:a->pushes-b->pushes;
}

int main(void)
{
    static Room rooms[1000];
    int count=0;
    for(int i=0;i<1000;i++){
        char text[111],row[64];
        do{if(!fgets(row,sizeof row,stdin))return 1;}while(*row=='\n' || *row=='\r');
        int id;
        if(sscanf(row,"; %d",&id)!=1 || id!=i)return 1;
        for(int j=0;j<10;j++){
            if(!fgets(row,sizeof row,stdin) || strcspn(row,"\r\n")!=10)return 1;
            memcpy(&text[11*j],row,10);
            text[11*j+10]='\n';
        }
        text[110]=0;
        TsCwBoard b={.stage=1};
        if(!ts_cw_read_room(&b,text))continue;
        const TsCwLayout *a=&b.board;
        Room r={i+3000,a->remaining,8*a->piece[0].y+a->piece[0].x,
                ~(a->posts|a->voids),0,a->goals};
        for(int j=1;j<a->count;j++)r.boxes|=UINT64_C(1)<<(8*a->piece[j].y+a->piece[j].x);
        rooms[count++]=r;
    }
    if(count!=958){fprintf(stderr,"Expected 958 solved rooms, found %d\n",count);return 1;}
    qsort(rooms,count,sizeof *rooms,by_difficulty);
    puts("/* WH-65 to WH-1022. Boxoban medium/train/001.txt (Apache 2.0).\n"
         "   Source = 3000 + file index. See tools/counterweight_warehouse.c and THIRD_PARTY_NOTICES.md. */");
    for(int i=0;i<count;i++){
        const Room *r=&rooms[i];
        printf("    {%d,%d,UINT64_C(0x%016" PRIx64 "),UINT64_C(0x%016" PRIx64
               "),UINT64_C(0x%016" PRIx64 "),%d},\n",r->source,r->pushes,r->floor,r->boxes,r->goals,r->start);
    }
    return ferror(stdout)?1:0;
}
