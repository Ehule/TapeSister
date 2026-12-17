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

#include "tapesister/spectral.h"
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
int ts_recall_ingest(TsRecallSocket *s,uint32_t session,uint32_t sent,uint32_t *last,uint8_t *grid)
{
    if(!s || !session || !last || !grid)return 0;
    int changed=0;
    for(int i=0;i<24;i++){
        uint8_t data[13+TS_SP_N]; /* one extra byte to reject truncated datagrams */
        struct sockaddr_in from={0};
#ifdef _WIN32
        int size=sizeof from;
#else
        socklen_t size=sizeof from;
#endif
        int n=(int)recvfrom(s->fd,(char *)data,sizeof data,0,(struct sockaddr *)&from,&size);
        if(n<0)break;
        if(n!=12+TS_SP_N || from.sin_addr.s_addr!=s->remote.sin_addr.s_addr ||
           from.sin_port!=s->remote.sin_port || memcmp(data,"HRP1",4))continue;
        uint32_t words[2];memcpy(words,data+4,sizeof words);
        uint32_t seq=ntohl(words[1]);
        if(ntohl(words[0])!=session || (int32_t)(seq-*last)<=0 || (uint32_t)(sent-seq)>12u)continue;
        *last=seq;memcpy(grid,data+12,TS_SP_N);changed=1;
    }
    return changed;
}
