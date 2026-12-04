#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "tapesister/media_relink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p,0700)
#define RMDIR(p) rmdir(p)
#endif
#define CHECK(c) do {if(!(c)){fprintf(stderr,"line %d: %s\n",__LINE__,#c);exit(1);}} while(0)
static void file(const char *p,int value) {FILE *f=fopen(p,"wb");CHECK(f);CHECK(fputc(value,f)!=EOF);CHECK(!fclose(f));}
static int verify(const char *p,void *ctx) { (void)ctx; FILE *f=fopen(p,"rb");if(!f)return 0;int v=fgetc(f);fclose(f);return v==42; }
static int cancel(void *ctx) { return *(int*)ctx; }
int main(void)
{
    const char *root="media-relink-fixture",*project="media-relink-fixture/project/song.rpp";
    CHECK(!MKDIR(root));CHECK(!MKDIR("media-relink-fixture/project"));CHECK(!MKDIR("media-relink-fixture/project/Media"));
    CHECK(!MKDIR("media-relink-fixture/archive"));CHECK(!MKDIR("media-relink-fixture/archive/sub"));
    file("media-relink-fixture/project/Media/present.wav",42);
    file("media-relink-fixture/archive/sub/Relocated.WAV",42);
    file("media-relink-fixture/archive/duplicate.wav",42);
    file("media-relink-fixture/archive/sub/DUPLICATE.WAV",42);
    file("media-relink-fixture/archive/ignored.wav",42);
    file("media-relink-fixture/archive/invalid.wav",13);
    TsMediaRef refs[7]={0}, saved[7];
    CHECK(ts_media_init(&refs[0],project,"Media\\present.wav",verify,NULL));
    CHECK(refs[0].state==TS_MEDIA_LINKED && !strcmp(refs[0].original,"Media\\present.wav"));
    CHECK(ts_media_init(&refs[1],project,"C:\\Old Drive\\relocated.wav",verify,NULL));
    CHECK(ts_media_init(&refs[2],project,"duplicate.wav",verify,NULL));
    CHECK(ts_media_init(&refs[3],project,"absent.wav",verify,NULL));
    CHECK(ts_media_init(&refs[4],project,"ignored.wav",verify,NULL));
    CHECK(ts_media_init(&refs[5],project,"invalid.wav",verify,NULL));
    CHECK(ts_media_init(&refs[6],project,"other/relocated.wav",verify,NULL));
    for(int i=1;i<7;++i) CHECK(refs[i].state==TS_MEDIA_MISSING);
    ts_media_ignore(&refs[4]);
    CHECK(ts_media_scan(refs,7,"media-relink-fixture/archive",0,100,verify,NULL,NULL));
    CHECK(refs[1].state==TS_MEDIA_MISSING && refs[2].state==TS_MEDIA_CANDIDATE);
    CHECK(ts_media_scan(refs,7,"media-relink-fixture/archive",1,100,verify,NULL,NULL));
    CHECK(refs[0].state==TS_MEDIA_LINKED && refs[1].state==TS_MEDIA_CANDIDATE && refs[1].matches==1);
    CHECK(refs[2].state==TS_MEDIA_AMBIGUOUS && refs[2].matches==2 && !refs[2].candidate[0]);
    CHECK(refs[3].state==TS_MEDIA_MISSING && refs[4].state==TS_MEDIA_IGNORED && refs[5].state==TS_MEDIA_MISSING);
    CHECK(refs[6].state==TS_MEDIA_CANDIDATE && !strcmp(refs[1].candidate,refs[6].candidate));
    memcpy(saved,refs,sizeof(refs));
    CHECK(!ts_media_scan(refs,7,"media-relink-fixture/archive",1,1,verify,NULL,NULL));CHECK(!memcmp(saved,refs,sizeof(refs)));
    int stop=1;
    CHECK(!ts_media_scan(refs,7,"media-relink-fixture/archive",1,100,verify,cancel,&stop));CHECK(!memcmp(saved,refs,sizeof(refs)));
    CHECK(!ts_media_scan(refs,7,"media-relink-fixture/not-there",1,100,verify,NULL,NULL));CHECK(!memcmp(saved,refs,sizeof(refs)));
    CHECK(!ts_media_locate(&refs[1],"media-relink-fixture/archive/invalid.wav",verify,NULL));CHECK(!memcmp(saved,refs,sizeof(refs)));
    CHECK(ts_media_locate(&refs[1],refs[1].candidate,verify,NULL));CHECK(refs[1].state==TS_MEDIA_LINKED);
    CHECK(ts_media_locate(&refs[2],"media-relink-fixture/archive/sub/DUPLICATE.WAV",verify,NULL));CHECK(refs[2].state==TS_MEDIA_LINKED);
    CHECK(ts_media_locate(&refs[4],"media-relink-fixture/archive/ignored.wav",verify,NULL));CHECK(refs[4].state==TS_MEDIA_LINKED && !strcmp(refs[4].original,"ignored.wav"));
#ifndef _WIN32
    CHECK(!symlink("..","media-relink-fixture/archive/sub/cycle"));
    CHECK(ts_media_scan(refs,7,"media-relink-fixture/archive",1,100,verify,NULL,NULL));
    CHECK(refs[6].state==TS_MEDIA_CANDIDATE && refs[6].matches==1);
    CHECK(!unlink("media-relink-fixture/archive/sub/cycle"));
#endif
    CHECK(!remove("media-relink-fixture/project/Media/present.wav"));CHECK(!remove("media-relink-fixture/archive/sub/Relocated.WAV"));
    CHECK(!remove("media-relink-fixture/archive/duplicate.wav"));CHECK(!remove("media-relink-fixture/archive/sub/DUPLICATE.WAV"));
    CHECK(!remove("media-relink-fixture/archive/ignored.wav"));CHECK(!remove("media-relink-fixture/archive/invalid.wav"));
    CHECK(!RMDIR("media-relink-fixture/project/Media"));CHECK(!RMDIR("media-relink-fixture/project"));CHECK(!RMDIR("media-relink-fixture/archive/sub"));CHECK(!RMDIR("media-relink-fixture/archive"));CHECK(!RMDIR(root));
    puts("missing, browse, folder scan, duplicates, ignore, retry and cancellation: PASS");return 0;
}
