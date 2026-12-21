#ifndef TAPESISTER_NEGATIVE_SPACE_H
#define TAPESISTER_NEGATIVE_SPACE_H
#include <stdint.h>
#include "tapesister/tessa_shape.h"

enum { TS_NS_INPUT, TS_NS_STORM, TS_NS_OPEN, TS_NS_TESSA };
enum { TS_NS_WHITE, TS_NS_PINK, TS_NS_BROWN, TS_NS_BLUE, TS_NS_VIOLET, TS_NS_EXTERNAL };
enum { TS_NS_POINTS=32, TS_NS_BANDS=96, TS_NS_WINDOW=2048 };

/* a = resolution, b = decay, c = depth of the repeating erosion curve. */
typedef struct {
    uint16_t cycle_ds,root_hz;
    uint8_t shape,medium,exposure,contrast,freeze,invert;
    uint8_t erosion[TS_NS_POINTS];
    uint16_t influence; /* 0 opens the medium, 100 applies the full spectral mask. */
    uint32_t tessa;
} TsNegativeControls;
static inline TsNegativeControls ts_negative_default(void)
{
    TsNegativeControls p={180,110,TS_NS_INPUT,TS_NS_WHITE,12,50,0,0,
        {0,1,4,8,15,22,31,40,50,60,69,78,85,92,96,99,
         100,99,96,92,85,78,69,60,50,40,31,22,15,8,4,1},100,0};
    return p;
}
static inline int ts_negative_valid(const TsNegativeControls *p)
{
    if(p->shape>TS_NS_TESSA || (p->tessa && !ts_tessa_get(p->tessa)) ||
       (p->shape==TS_NS_TESSA && !p->tessa) || p->medium>TS_NS_EXTERNAL || p->exposure>100 ||
       p->contrast>100 || p->influence>100 || p->freeze>1 || p->invert>1 ||
       p->cycle_ds<5 || p->cycle_ds>1200 || p->root_hz<40 || p->root_hz>440)return 0;
    for(int i=0;i<TS_NS_POINTS;i++)if(p->erosion[i]>100)return 0;
    return 1;
}
static inline float ts_negative_decay(float b){return .015f+8*b*b*b;}
static inline float ts_negative_attack(float exposure){return .002f+.0002f*exposure*exposure;}
typedef struct {
    float phase,resolution,band_hz;
    float mask[TS_NS_BANDS],material[TS_NS_BANDS],result[TS_NS_BANDS];
    int shape_present,medium_present,held;
} TsNegativeMeter;
#endif
