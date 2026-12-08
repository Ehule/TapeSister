#include "tapesister/spatial_source.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define ROOT2 1.4142135623730950488

unsigned ts_native_playback_channels(unsigned ch, TsNativeLayout layout, TsNativePlayback mode)
{
    if (!ch || ch > 64 || mode < TS_NATIVE_PRESERVE || mode > TS_NATIVE_STEREO) return 0;
    if (ch <= 2 || mode == TS_NATIVE_PRESERVE) return ch;
    if (layout == TS_NATIVE_SPEAKERS || (ch == 4 && (layout == TS_NATIVE_FUMA || layout == TS_NATIVE_AMBIX)))
        return mode == TS_NATIVE_MONO ? 1u : 2u;
    return 0;
}
void ts_native_audio_free(TsNativeAudio *a)
{
    if (a) { free(a->data); memset(a, 0, sizeof(*a)); }
}
static unsigned le16(const unsigned char *p)
{ return (unsigned)p[0] | (unsigned)p[1]<<8; }
static uint32_t le32(const unsigned char *p)
{ return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24; }
static int skip(FILE *f, uint32_t n)
{
    unsigned char b[4096];
    while (n) { size_t k = n > sizeof(b) ? sizeof(b) : n;
        if (fread(b,1,k,f) != k) return 0;
        n -= (uint32_t)k;
    }
    return 1;
}
/* Shared format validation. Header buffer contains min(n,40) bytes. */
static int wav_format(const unsigned char h[40], uint32_t n, TsNativeAudio *a,
                      unsigned *tag, unsigned *width, unsigned *alignment)
{
    static const unsigned char standard[12]={0,0,16,0,128,0,0,170,0,56,155,113};
    static const unsigned char bformat[12]={33,7,211,17,134,68,200,193,202,0,0,0};
    unsigned fmt,bits,align;
    if (n<16) return 0;
    fmt=le16(h); a->channels=le16(h+2); a->rate=le32(h+4); align=le16(h+12); bits=le16(h+14);
    if (fmt==65534) {
        if (n<40 || le16(h+16)<22 || le16(h+16)>n-18 || le16(h+18)!=bits) return 0;
        a->speaker_mask=le32(h+20);
        if (!memcmp(h+28,bformat,12)) {
            if (a->channels==4 && !a->speaker_mask) a->layout=TS_NATIVE_FUMA;
        } else if (!memcmp(h+28,standard,12)) {
            unsigned count=0;
            for (uint32_t m=a->speaker_mask;m;m>>=1) count+=m&1u;
            if (a->speaker_mask && count==a->channels) a->layout=TS_NATIVE_SPEAKERS;
        } else return 0;
        if (le32(h+24)>65535u) return 0;
        fmt=le32(h+24);
    }
    if (!a->channels || a->channels>64 || a->rate<1000 || a->rate>768000 ||
        !((fmt==1 && (bits==8 || bits==16 || bits==24 || bits==32)) || (fmt==3 && bits==32)) ||
        align!=a->channels*(bits/8u) || le32(h+8)!=(uint32_t)(a->rate*align)) return 0;
    *tag=fmt; *width=bits; *alignment=align; return 1;
}

int ts_native_wav_probe(FILE *f, TsNativeWavInfo *out)
{
    unsigned char h[40];
    TsNativeAudio a={0};
    unsigned fmt=0,bits=0,align=0;
    uint32_t left;
    /* Keep interactive metadata inspection bounded even for malformed files. */
    uint32_t budget=16u*1024u*1024u;
    unsigned chunks=0;
    int have_fmt=0;
    if (!f || !out || fread(h,1,12,f)!=12 || memcmp(h,"RIFF",4) ||
        memcmp(h+8,"WAVE",4) || le32(h+4)<4) return 0;
    left=le32(h+4)-4;
    while(left && ++chunks<=4096) {
        uint32_t n;
        if(left<8 || fread(h,1,8,f)!=8) return 0;
        left-=8; n=le32(h+4);
        if(n>left || ((n&1u) && n==left)) return 0;
        if(!memcmp(h,"data",4)) {
            if(!have_fmt || !n || n%align) return 0;
            TsNativeWavInfo info={n/align,a.rate,a.channels,bits,a.speaker_mask,a.layout};
            *out=info; return 1;
        }
        if(n>budget || (n&1u && n==budget)) return 0;
        budget-=n+(n&1u);
        if(!memcmp(h,"fmt ",4)) {
            size_t k=n<sizeof(h)?n:sizeof(h);
            if(have_fmt || n<16 || fread(h,1,k,f)!=k || !skip(f,n-(uint32_t)k) ||
                !wav_format(h,n,&a,&fmt,&bits,&align)) return 0;
            have_fmt=1;
        } else if(!skip(f,n)) return 0;
        if((n&1u) && !skip(f,1)) return 0;
        left-=n+(n&1u);
    }
    return 0;
}

int ts_native_wav_read(FILE *f, size_t limit, TsNativeAudio *out)
{
    unsigned char h[40];
    TsNativeAudio a={0};
    unsigned fmt=0,bits=0,align=0;
    int have_fmt=0,have_data=0;
    uint32_t left;
    if (!f || !out || sizeof(float)!=4 || FLT_RADIX!=2 || FLT_MANT_DIG!=24 ||
        fread(h,1,12,f)!=12 || memcmp(h,"RIFF",4) || memcmp(h+8,"WAVE",4) || le32(h+4)<4) return 0;
    left=le32(h+4)-4;
    while (left) {
        uint32_t n;
        if (left<8 || fread(h,1,8,f)!=8) goto fail;
        left-=8; n=le32(h+4);
        if (n>left || (n&1u && n==left)) goto fail;
        if (!memcmp(h,"fmt ",4)) {
            size_t k=n<sizeof(h)?n:sizeof(h);
            if (have_fmt || n<16 || fread(h,1,k,f)!=k || !skip(f,n-(uint32_t)k)) goto fail;
            if (!wav_format(h,n,&a,&fmt,&bits,&align)) goto fail;
            have_fmt=1;
        } else if (!memcmp(h,"data",4)) {
            unsigned char block[4096];
            unsigned bytes=bits/8u;
            if (!have_fmt || have_data || !n || n%align) goto fail;
            a.frames=n/align;
            size_t scalars=(size_t)(n/bytes);
            if (scalars>SIZE_MAX/sizeof(float) || scalars>limit/sizeof(float)) goto fail;
            a.data=malloc(scalars*sizeof(float)); if (!a.data) goto fail;
            for (size_t i=0;i<scalars;) {
                size_t k=scalars-i; if(k>sizeof(block)/bytes) k=sizeof(block)/bytes;
                if (fread(block,bytes,k,f)!=k) goto fail;
                for(size_t j=0;j<k;++j) {
                    const unsigned char *p=block+j*bytes;
                    uint32_t u=0; for(unsigned b=0;b<bytes;++b) u|=(uint32_t)p[b]<<(8*b);
                    float v;
                    if (fmt==3) { memcpy(&v,&u,4); if (!isfinite(v)) goto fail; }
                    else if (bits==8) v=((int)u-128)/128.f;
                    else { int64_t sign=(int64_t)1<<(bits-1); int64_t value=u;
                        if(value>=sign) value-=sign*2;
                        v=(float)((double)value/(double)sign); }
                    a.data[i+j]=v;
                }
                i+=k;
            }
            have_data=1;
        } else if (!skip(f,n)) goto fail;
        if ((n&1u) && !skip(f,1)) goto fail;
        left-=n+(n&1u);
    }
    if (!have_fmt || !have_data) goto fail;
    ts_native_audio_free(out); *out=a; return 1;
fail:
    ts_native_audio_free(&a); return 0;
}
int ts_foa_card_prepare(TsFoaCardTransform *out, TsNativeLayout layout,
                        double yaw, double pitch, double roll, double d)
{
    TsFoaCardTransform t={0};
    if (!out || (layout!=TS_NATIVE_FUMA && layout!=TS_NATIVE_AMBIX) ||
        !isfinite(yaw) || !isfinite(pitch) || !isfinite(roll) || !isfinite(d) || d<0 || d>1) return 0;
    double cy=cos(yaw),sy=sin(yaw),cp=cos(pitch),sp=sin(pitch),cr=cos(roll),sr=sin(roll);
    t.layout=layout; t.matrix[0][0]=layout==TS_NATIVE_FUMA?1:1/ROOT2;
    for (unsigned j=1;j<4;++j) {
        double x=j==(layout==TS_NATIVE_FUMA?1u:3u), y=j==(layout==TS_NATIVE_FUMA?2u:1u), z=j==(layout==TS_NATIVE_FUMA?3u:2u);
        double x1=cy*x-sy*y, y1=sy*x+cy*y;
        double x2=cp*x1-sp*z, z2=sp*x1+cp*z;
        t.matrix[1][j]=d*x2; t.matrix[2][j]=d*(cr*y1-sr*z2); t.matrix[3][j]=d*(sr*y1+cr*z2);
    }
    *out=t; return 1;
}
int ts_foa_card_frame(const TsNativeAudio *a, const TsFoaCardTransform *t,
                      double pos, double gain, double out[4])
{
    double v[4], field[4]={0};
    if (!a || !t || !out || !a->data || a->channels!=4 || a->layout!=t->layout ||
        (t->layout!=TS_NATIVE_FUMA && t->layout!=TS_NATIVE_AMBIX) || !a->frames || a->frames>SIZE_MAX/4 ||
        !isfinite(pos) || pos<0 || pos>=(double)a->frames || !isfinite(gain)) return 0;
    size_t i=(size_t)pos,j=i+1<a->frames?i+1:i;
    for(unsigned k=0;k<4;++k) v[k]=(double)a->data[i*4+k]+((double)a->data[j*4+k]-a->data[i*4+k])*(pos-i);
    for(unsigned r=0;r<4;++r) {
        for(unsigned k=0;k<4;++k) field[r]+=t->matrix[r][k]*v[k];
        field[r]*=gain; if (!isfinite(field[r])) return 0;
    }
    memcpy(out,field,sizeof(field)); return 1;
}
int ts_foa_bus_add(double bus[4], const double field[4])
{
    double next[4]; if(!bus || !field) return 0;
    for(unsigned k=0;k<4;++k) {next[k]=bus[k]+field[k]; if(!isfinite(next[k])) return 0;}
    memcpy(bus,next,sizeof(next)); return 1;
}
int ts_foa_monitor_prepare(TsFoaMonitor *out, unsigned ch, double az, double el, double spread)
{
    TsFoaMonitor m={0};
    if(!out || (ch!=1 && ch!=2) || !isfinite(az) || !isfinite(el) || !isfinite(spread) || fabs(el)>PI/2 || spread<0 || spread>PI) return 0;
    m.channels=ch; az=fmod(az,2*PI);
    for(unsigned i=0;i<ch;++i) {
        double a=az+(ch==1?0:(i==0?spread/2:-spread/2));
        m.matrix[i][0]=ROOT2*.5; m.matrix[i][1]=.5*cos(el)*cos(a); m.matrix[i][2]=.5*cos(el)*sin(a); m.matrix[i][3]=.5*sin(el);
    }
    *out=m; return 1;
}
int ts_foa_monitor_frame(const TsFoaMonitor *m, const double field[4], float *out)
{
    float next[2];
    if(!m || !field || !out || (m->channels!=1 && m->channels!=2)) return 0;
    for(unsigned i=0;i<m->channels;++i) {
        double v=0; for(unsigned k=0;k<4;++k) v+=m->matrix[i][k]*field[k];
        if(!isfinite(v) || fabs(v)>FLT_MAX) return 0;
        next[i]=(float)v;
    }
    memcpy(out,next,m->channels*sizeof(float)); return 1;
}
