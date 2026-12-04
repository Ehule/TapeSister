#include "tapesister/spatial_encoder.h"
#include <math.h>
#include <string.h>
#define PI 3.14159265358979323846
#define INV_ROOT2 .7071067811865475244

static int compatible(TsRppEncoder mode, unsigned ch)
{
    return (ch==1 && (mode==TS_RPP_ENCODER_POINT || mode==TS_RPP_ENCODER_OMNI)) ||
           (ch==2 && mode==TS_RPP_ENCODER_STEREO);
}
TsFoaAssignment ts_foa_assignment(unsigned ch, TsNativeLayout layout,
    TsRppEncoder hint, TsNativePlayback playback, int auto_encode, int auto_route)
{
    TsFoaAssignment a={0};
    if (!ch || ch>64 || playback<TS_NATIVE_PRESERVE || playback>TS_NATIVE_STEREO) {
        a.review=1; return a;
    }
    if (ch<=2) {
        if (layout==TS_NATIVE_FUMA || layout==TS_NATIVE_AMBIX) { a.review=1; return a; }
        if (hint==TS_RPP_ENCODER_NONE) return a;
        if (!compatible(hint,ch)) { a.review=1; return a; }
        a.suggested=hint; a.enabled=!!auto_encode; a.route_bus=a.enabled && auto_route;
    } else if (ch==4 && (layout==TS_NATIVE_FUMA || layout==TS_NATIVE_AMBIX)) {
        /* Native field never gets encoded again. Unexpected encoder needs review. */
        a.review=hint!=TS_RPP_ENCODER_NONE;
        a.route_bus=!a.review && playback==TS_NATIVE_PRESERVE && auto_route;
    } else {
        a.review=layout!=TS_NATIVE_SPEAKERS || hint!=TS_RPP_ENCODER_NONE;
    }
    return a;
}
int ts_foa_assignment_toggle(TsFoaAssignment *a, unsigned ch, int enabled, int bus)
{
    if (!a || ch<1 || ch>2) return 0;
    if (enabled && (a->review || !compatible(a->suggested,ch))) return 0;
    a->enabled=!!enabled; a->route_bus=a->enabled && bus;
    return 1;
}
int ts_foa_encoder_prepare(TsFoaEncoder *out, TsRppEncoder mode, unsigned ch,
    double az, double el, double spread)
{
    TsFoaEncoder e={0};
    if (!out || !compatible(mode,ch) || !isfinite(az) || !isfinite(el) ||
        !isfinite(spread) || fabs(el)>PI/2 || spread<0 || spread>2*PI) return 0;
    e.channels=ch; az=fmod(az,2*PI);
    for (unsigned i=0;i<ch;++i) {
        double gain=ch==2?.5:1;
        double a=az+(ch==2?(i==0?spread/2:-spread/2):0);
        e.matrix[0][i]=gain*INV_ROOT2;
        if (mode!=TS_RPP_ENCODER_OMNI) {
            e.matrix[1][i]=gain*cos(el)*cos(a);
            e.matrix[2][i]=gain*cos(el)*sin(a);
            e.matrix[3][i]=gain*sin(el);
        }
    }
    *out=e; return 1;
}
int ts_foa_encoder_frame(const TsFoaEncoder *e, const float *in, double gain, double out[4])
{
    double f[4]={0};
    if (!e || !in || !out || (e->channels!=1 && e->channels!=2) || !isfinite(gain)) return 0;
    for (unsigned j=0;j<e->channels;++j) if (!isfinite(in[j])) return 0;
    for (unsigned i=0;i<4;++i) {
        for (unsigned j=0;j<e->channels;++j) f[i]+=e->matrix[i][j]*in[j];
        f[i]*=gain; if (!isfinite(f[i])) return 0;
    }
    memcpy(out,f,sizeof(f)); return 1;
}
