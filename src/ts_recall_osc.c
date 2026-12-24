#include "tapesister/recall_osc.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET RecallFd;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int RecallFd;
#define INVALID_SOCKET (-1)
#endif

struct TsRecallSocket { RecallFd fd; struct sockaddr_in remote; };

TsRecallSocket *ts_recall_open(const char *host,unsigned port)
{
    if(!host || !port || port>65535)return NULL;
    TsRecallSocket *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
#ifdef _WIN32
    WSADATA wsa;
    if(WSAStartup(MAKEWORD(2,2),&wsa)){free(s);return NULL;}
#endif
    s->fd=socket(AF_INET,SOCK_DGRAM,0);
    s->remote.sin_family=AF_INET;s->remote.sin_port=htons((uint16_t)port);
    if(s->fd==INVALID_SOCKET || inet_pton(AF_INET,host,&s->remote.sin_addr)!=1)goto fail;
#ifdef _WIN32
    u_long on=1;
    if(ioctlsocket(s->fd,FIONBIO,&on)!=0)goto fail;
#else
    if(fcntl(s->fd,F_SETFL,O_NONBLOCK)<0)goto fail;
#endif
    return s;
fail:
    ts_recall_close(s);return NULL;
}
int ts_recall_send(TsRecallSocket *s,uint32_t id,uint32_t session,uint32_t seq,
                   uint32_t total,uint32_t hits,float level)
{
    if(!s)return 0;
    unsigned char packet[44]="/hr/v1/send";
    memcpy(packet+12,",iiiiif",7);
    uint32_t bits;
    memcpy(&bits,&level,4);
    uint32_t words[6]={htonl(id),htonl(session),htonl(seq),htonl(total),htonl(hits),htonl(bits)};
    memcpy(packet+20,words,sizeof(words));
    return sendto(s->fd,(const char *)packet,sizeof(packet),0,
                  (const struct sockaddr *)&s->remote,sizeof(s->remote))==(int)sizeof(packet);
}
/* Absolute snapshots, including while paused. No hit or level is sent. */
int ts_recall_transport(TsRecallSocket *s,uint32_t session,uint32_t sequence,
                        int source,int playing,uint32_t position_ms,uint32_t duration_ms)
{
    if(!s || !session || (source!=1 && source!=2) || (playing!=0 && playing!=1) ||
       position_ms>86400000u || duration_ms>86400000u)return 0;
    unsigned char packet[52]="/hr/v1/transport";
    memcpy(packet+20,",iiiiii",7);
    uint32_t data[]={htonl(session),htonl(sequence),htonl((uint32_t)source),
        htonl((uint32_t)playing),htonl(position_ms),htonl(duration_ms)};
    memcpy(packet+28,data,sizeof data);
    return sendto(s->fd,(const char *)packet,sizeof packet,0,
        (const struct sockaddr *)&s->remote,sizeof s->remote)==(int)sizeof packet;
}

void ts_recall_close(TsRecallSocket *s)
{
    if(!s)return;
#ifdef _WIN32
    if(s->fd!=INVALID_SOCKET)closesocket(s->fd);
    WSACleanup();
#else
    if(s->fd!=INVALID_SOCKET)close(s->fd);
#endif
    free(s);
}


int ts_recall_project(TsRecallSocket *s,uint32_t session,uint32_t seq,uint32_t cycles,
                      const uint8_t *grid,uint8_t rms,uint8_t brightness,uint8_t amount,int automatic)
{
    if(!s || !session || !grid)return 0;
    uint8_t data[20+TS_SP_N]={'T','S','P','1'};
    uint32_t words[]={htonl(session),htonl(seq),htonl(cycles)};
    memcpy(data+4,words,sizeof words);
    data[16]=rms;data[17]=brightness;data[18]=amount;data[19]=automatic!=0;
    memcpy(data+20,grid,TS_SP_N);
    return sendto(s->fd,(const char *)data,sizeof data,0,
        (const struct sockaddr *)&s->remote,sizeof s->remote)==(int)sizeof data;
}
int ts_recall_request_preview(TsRecallSocket *s,uint32_t session,uint32_t seq)
{
    if(!s || !session)return 0;
    if(seq==1){
        int bytes=2*1024*1024;
        setsockopt(s->fd,SOL_SOCKET,SO_RCVBUF,(const char *)&bytes,sizeof bytes);
    }
    uint8_t data[12]={'T','S','D','2'};
    uint32_t words[]={htonl(session),htonl(seq)};
    memcpy(data+4,words,sizeof words);
    return sendto(s->fd,(const char *)data,sizeof data,0,
        (const struct sockaddr *)&s->remote,sizeof s->remote)==(int)sizeof data;
}

int ts_recall_preview_part(TsRecallPreview *state,uint32_t seq,uint32_t part,
                           const uint8_t data[1152],TsSpectralPhoto *photo)
{
    if(!state || !photo || part>=144)return 0;
    if(seq!=state->sequence){
        if(state->count && (int32_t)(seq-state->sequence)<=0)return 0;
        state->sequence=seq;state->count=0;
        memset(state->seen,0,sizeof state->seen);
    }
    if(state->seen[part])return 0;
    state->seen[part]=1;
    for(int i=0;i<576;i++){
        unsigned rgb=data[i*2]*256u+data[i*2+1];
        unsigned r=(rgb>>11)*255/31,g=((rgb>>5)&63)*255/63,b=(rgb&31)*255/31;
        state->rgb[part*576+i]=0xff000000u|(r<<16)|(g<<8)|b;
    }
    if(++state->count<144)return 0;
    memcpy(photo->rgb,state->rgb,sizeof photo->rgb);
    photo->width=TS_SP_PHOTO_W;photo->height=TS_SP_PHOTO_H;
    return 1;
}

int ts_recall_receive(TsRecallSocket *s,uint32_t session,uint32_t sent,uint32_t *last,
                      uint8_t *grid,TsRecallPreview *state,TsSpectralPhoto *photo)
{
    if(!s || !session || !last || !grid)return 0;
    int changed=0;
    for(int i=0;i<320;i++){
        uint8_t data[17+TS_SP_N]; /* one extra byte rejects oversized datagrams */
        struct sockaddr_in from={0};
#ifdef _WIN32
        int size=sizeof from;
#else
        socklen_t size=sizeof from;
#endif
        int n=(int)recvfrom(s->fd,(char *)data,sizeof data,0,(struct sockaddr *)&from,&size);
        if(n<0)break;
        if((n!=12+TS_SP_N && n!=16+TS_SP_N) || from.sin_addr.s_addr!=s->remote.sin_addr.s_addr ||
           from.sin_port!=s->remote.sin_port)continue;
        uint32_t words[2];memcpy(words,data+4,sizeof words);
        uint32_t seq=ntohl(words[1]);
        if(ntohl(words[0])!=session || (uint32_t)(sent-seq)>12u)continue;
        if(n==16+TS_SP_N && !memcmp(data,"HRD2",4)){
            uint32_t part;memcpy(&part,data+12,4);
            if(ts_recall_preview_part(state,seq,ntohl(part),data+16,photo))changed|=2;
            continue;
        }
        if(n!=12+TS_SP_N || memcmp(data,"HRP1",4) || (int32_t)(seq-*last)<=0)continue;
        *last=seq;memcpy(grid,data+12,TS_SP_N);changed|=1;
    }
    return changed;
}

int ts_recall_ingest(TsRecallSocket *s,uint32_t session,uint32_t sent,uint32_t *last,uint8_t *grid)
{
    return ts_recall_receive(s,session,sent,last,grid,NULL,NULL);
}
