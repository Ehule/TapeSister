/* Four overlapping Hann windows. Allocate analysis storage only for the
   spectral family. History stores amplitude and instantaneous frequency,
   allowing transport to stop without stopping sinusoidal phase. */
enum { PP_FFT=512, PP_HALF=PP_FFT/2, PP_HOP=PP_FFT/4, PP_HISTORY=128 };
typedef struct {float magnitude,advance;} PpPeak;
typedef struct {
    float photo[48];int has_photo;
    float window[PP_FFT],phase[2][PP_HALF],prior[2][PP_HALF];
    float mask[2][PP_HALF],plot[PP_HALF],meter[3];
    uint16_t reverse[PP_FFT];
    NsComplex root[PP_HALF],bin[PP_FFT],dest[PP_HALF];
    PpPeak held[2][PP_HALF],history[PP_HISTORY][2][PP_HALF];
    TsStereoFrame input[PP_FFT],output[PP_FFT];
    uint8_t image[TS_ACT_PIXELS][TS_ACT_ROWS];
    unsigned cursor,frames,write,available,column,capture,latched;
    double reader;
} PpSpectrum;
static PpSpectrum *pp_spectrum_new(void)
{
    PpSpectrum *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    for(int i=0;i<PP_FFT;i++){
        float angle=6.28318530718f*i/PP_FFT;
        s->window[i]=.5f-.5f*cosf(angle);
        if(i<PP_HALF)s->root[i]=(NsComplex){cosf(angle),-sinf(angle)};
        s->reverse[i]=(s->reverse[i>>1]>>1)|((i&1)*PP_HALF);
    }
    return s;
}
static void pp_transform(PpSpectrum *s,int backwards)
{
    NsComplex *q=s->bin;
    for(unsigned i=0;i<PP_FFT;i++){
        unsigned j=s->reverse[i];
        if(j>i){NsComplex z=q[i];q[i]=q[j];q[j]=z;}
    }
    for(int len=1;len<PP_FFT;len*=2){
        for(int start=0;start<PP_FFT;start+=len*2)
            for(int j=0;j<len;j++){
                int i=start+j;
                NsComplex t=s->root[j*PP_HALF/len],u=q[i],w=q[i+len];
                float im=backwards?-t.im:t.im;
                float x=t.re*w.re-im*w.im,y=im*w.re+t.re*w.im;
                q[i]=(NsComplex){u.re+x,u.im+y};q[i+len]=(NsComplex){u.re-x,u.im-y};
            }
    }
}
