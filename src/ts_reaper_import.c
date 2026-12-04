#include "tapesister/reaper_import.h"
#include <ctype.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>

static const char *skip_space(const char *p)
{
    while (*p && isspace((unsigned char)*p)) ++p;
    return p;
}

static const char *field(const char *p, const char *key)
{
    size_t n = strlen(key);
    return !strncmp(p, key, n) && (!p[n] || isspace((unsigned char)p[n]))
        ? skip_space(p+n) : NULL;
}

/* REAPER may use double quotes, single quotes or backticks for strings.
   Preserve literal backslashes in Windows paths. Reject truncated tokens. */
static int word(const char *p, char *out, size_t capacity)
{
    char quote = 0;
    size_t n = 0;
    p = skip_space(p);
    if (*p == '"' || *p == '\'' || *p == 96) quote = *p++;
    while (*p && (quote ? *p != quote : !isspace((unsigned char)*p))) {
        if (n+1 >= capacity) return 0;
        out[n++] = *p++;
    }
    if (quote && *p != quote) return 0;
    out[n] = 0;
    return 1;
}

static int number(const char **p, double *value)
{
    char *end;
    const char *start = skip_space(*p);
    double v = strtod(start, &end);
    if (end == start || (*end && !isspace((unsigned char)*end)) || !isfinite(v))
        return 0;
    *value = v; *p = end; return 1;
}

static int supported_audio(const char *type)
{
    return !strcmp(type,"WAVE") || !strcmp(type,"FLAC") ||
           !strcmp(type,"MP3") || !strcmp(type,"VORBIS") ||
           !strcmp(type,"AIFF") || !strcmp(type,"OGG");
}

int ts_rpp_scan(FILE *file, TsRppItemVisitor visit, void *userdata)
{
    char line[8192], track_name[256] = "";
    TsRppItem item = {0};
    unsigned track = 0, depth = 0, track_depth = 0, item_depth = 0;
    unsigned source_depth = 0, nested_depth = 0, sources = 0, seen = 0;
    unsigned track_channels = 0, track_color = 0, atk_hints = 0, fx_depth = 0;
    double track_gain = 1;
    TsRppEncoder encoder=TS_RPP_ENCODER_NONE;
    int fx_enabled=1, plugin_state=-1;
    TsRppItem *pending=NULL;
    size_t count=0, capacity=0;
    int root_seen = 0, root_closed = 0, extra_take = 0;
    if (!file || !visit) goto fail;
    while (fgets(line, sizeof(line), file)) {
        const char *p, *v;
        double a, b, c;
        size_t n = strlen(line);
        if (n && line[n-1] != '\n' && !feof(file)) goto fail;
        p = skip_space(line);
        if (!root_seen && n >= 3 && (unsigned char)line[0] == 0xef &&
            (unsigned char)line[1] == 0xbb && (unsigned char)line[2] == 0xbf)
            p = skip_space(line+3);
        if (!*p) continue;
        if (root_closed) goto fail;
        if (*p == '<') {
            if (!depth) {
                if (root_seen || !field(p,"<REAPER_PROJECT")) goto fail;
                root_seen = 1;
            } else if (depth == 1 && field(p,"<TRACK")) {
                ++track; track_depth = depth+1; track_name[0] = 0;
                track_channels = track_color = atk_hints = fx_depth = 0; track_gain = 1;
                encoder=TS_RPP_ENCODER_NONE; fx_enabled=1; plugin_state=-1;
            } else if (track_depth && depth == track_depth && field(p,"<FXCHAIN")) {
                fx_depth=depth+1; plugin_state=-1;
            } else if (fx_depth && depth==fx_depth) {
                if ((v=field(p,"<JS"))) {
                    char name[256];
                    if (!word(v,name,sizeof(name))) goto fail;
                    if (!strncmp(name,"ATK/FOA/Encode/",15)) {
                        atk_hints |= TS_RPP_ATK_ENCODE;
                        if (plugin_state!=0) {
                            TsRppEncoder kind=TS_RPP_ENCODER_REVIEW;
                            if (plugin_state==1) {
                                if (!strcmp(name,"ATK/FOA/Encode/Planewave")) kind=TS_RPP_ENCODER_POINT;
                                else if (!strcmp(name,"ATK/FOA/Encode/Omni")) kind=TS_RPP_ENCODER_OMNI;
                                else if (!strcmp(name,"ATK/FOA/Encode/Stereo")) kind=TS_RPP_ENCODER_STEREO;
                            }
                            encoder=encoder==TS_RPP_ENCODER_NONE?kind:TS_RPP_ENCODER_REVIEW;
                        }
                    }
                    if (!strncmp(name,"ATK/FOA/Transform/",18)) atk_hints |= TS_RPP_ATK_TRANSFORM;
                    if (!strncmp(name,"ATK/FOA/Decode/",15)) atk_hints |= TS_RPP_ATK_DECODE;
                }
                plugin_state=-1;
            } else if (track_depth && depth == track_depth && field(p,"<ITEM")) {
                memset(&item,0,sizeof(item));
                item.track = track; item.rate = item.gain = item.take_gain = 1;
                item.track_gain=track_gain; item.track_channels=track_channels;
                item.track_color=track_color; item.atk_hints=atk_hints; item.section_mode=-1;
                memcpy(item.track_name,track_name,sizeof(track_name));
                item_depth = depth+1; source_depth = nested_depth = sources = seen = 0; extra_take = 0;
            } else if (item_depth && depth == item_depth && field(p,"<SOURCE")) {
                ++sources; source_depth = depth+1;
                if (sources > 1) item.flags |= TS_RPP_MULTIPLE_TAKES;
                if (!extra_take && sources == 1) {
                    if (!word(field(p,"<SOURCE"),item.source_type,sizeof(item.source_type)))
                        item.flags |= TS_RPP_INVALID_ITEM;
                    if (!strcmp(item.source_type,"SECTION")) item.flags |= TS_RPP_COMPLEX_SOURCE;
                    else if (!supported_audio(item.source_type)) item.flags |= TS_RPP_UNSUPPORTED_SOURCE;
                }
            } else if (item_depth && depth == item_depth && field(p,"<TAKE")) {
                item.flags |= TS_RPP_MULTIPLE_TAKES; extra_take = 1;
            } else if (source_depth && field(p,"<SOURCE")) {
                item.flags |= TS_RPP_COMPLEX_SOURCE;
                if (depth==source_depth && !extra_take && sources==1 && !strcmp(item.source_type,"SECTION") && !nested_depth && !item.path[0]) {
                    char type[32];
                    if (word(field(p,"<SOURCE"),type,sizeof(type)) && supported_audio(type)) nested_depth=depth+1;
                    else item.flags |= TS_RPP_UNSUPPORTED_SOURCE;
                }
            }
            if (++depth > 256) goto fail;
            continue;
        }
        if (*p == '>' && !*skip_space(p+1)) {
            if (!depth) goto fail;
            if (depth == nested_depth) nested_depth=0;
            if (depth == fx_depth) fx_depth=0;
            if (depth == source_depth) source_depth = 0;
            if (depth == item_depth) {
                if (seen != 3 || item.position < 0 || item.length <= 0 ||
                    item.source_offset < 0 || item.rate <= 0 || !item.path[0] ||
                    item.fade_in < 0 || item.fade_out < 0)
                    item.flags |= TS_RPP_INVALID_ITEM;
                if (!sources) item.flags |= TS_RPP_UNSUPPORTED_SOURCE;
                /* Defer delivery until the track closes: its FX and metadata may follow items. */
                if (count==capacity) {
                    size_t next=capacity?capacity*2:16;
                    if (next>8192) goto fail;
                    TsRppItem *p=realloc(pending,next*sizeof(*p));
                    if (!p) goto fail;
                    pending=p; capacity=next;
                }
                pending[count++]=item;
                item_depth = 0;
            }
            if (depth == track_depth) {
                for (size_t i=0;i<count;++i) {
                    TsRppItem *p=&pending[i];
                    memcpy(p->track_name,track_name,sizeof(track_name));
                    p->track_channels=track_channels; p->track_color=track_color;
                    p->track_gain=track_gain; p->atk_hints=atk_hints;
                    p->encoder_hint=fx_enabled?encoder:TS_RPP_ENCODER_NONE;
                    if (!visit(p,userdata)) goto fail;
                }
                count=0; track_depth=0;
            }
            if (!--depth) root_closed = 1;
            continue;
        }
        if (!depth) goto fail;
        if (track_depth && depth == track_depth) {
            if ((v=field(p,"NAME"))) { if (!word(v,track_name,sizeof(track_name))) goto fail; }
            else if ((v=field(p,"NCHAN")) && number(&v,&a) && a>=1 && a<=1024 && floor(a)==a) track_channels=(unsigned)a;
            else if ((v=field(p,"PEAKCOL")) && number(&v,&a) && a>=0 && a<=4294967295. && floor(a)==a) track_color=(unsigned)a;
            else if ((v=field(p,"VOLPAN")) && number(&v,&a) && a>=0) track_gain=a;
            else if ((v=field(p,"FX"))) {
                if (!number(&v,&a) || (a!=0 && a!=1)) goto fail;
                fx_enabled=a!=0;
            }
        } else if (fx_depth && depth==fx_depth && (v=field(p,"BYPASS"))) {
            plugin_state=-1;
            if (number(&v,&a) && number(&v,&b) && (a==0 || a==1) && (b==0 || b==1))
                plugin_state=a==0 && b==0?1:0;
        } else if (item_depth && depth == item_depth) {
            if (field(p,"TAKE") || ((v=field(p,"ALLTAKES")) &&
                number(&v,&a) && a != 0)) {
                item.flags |= TS_RPP_MULTIPLE_TAKES;
                if (field(p,"TAKE")) extra_take = 1;
                continue;
            }
            if (extra_take) continue;
            if ((v=field(p,"NAME"))) {
                if (!word(v,item.name,sizeof(item.name))) item.flags |= TS_RPP_INVALID_ITEM;
            } else if ((v=field(p,"POSITION"))) {
                if (number(&v,&item.position)) seen |= 1u; else item.flags |= TS_RPP_INVALID_ITEM;
            } else if ((v=field(p,"LENGTH"))) {
                if (number(&v,&item.length)) seen |= 2u; else item.flags |= TS_RPP_INVALID_ITEM;
            } else if ((v=field(p,"SOFFS"))) {
                if (!number(&v,&item.source_offset)) item.flags |= TS_RPP_INVALID_ITEM;
            } else if ((v=field(p,"PLAYRATE"))) {
                if (!number(&v,&item.rate)) item.flags |= TS_RPP_INVALID_ITEM;
                if (item.rate != 1) item.flags |= TS_RPP_TAKE_TRANSFORM;
                if (number(&v,&a) && number(&v,&b) && b != 0)
                    item.flags |= TS_RPP_TAKE_TRANSFORM;
            } else if ((v=field(p,"VOLPAN"))) {
                if (!number(&v,&item.gain) || !number(&v,&item.pan))
                    item.flags |= TS_RPP_INVALID_ITEM;
                if (item.gain < 0 || item.pan < -1 || item.pan > 1)
                    item.flags |= TS_RPP_TAKE_TRANSFORM;
                if (*skip_space(v)) {
                    if (!number(&v,&item.take_gain)) item.flags |= TS_RPP_INVALID_ITEM;
                    else if (item.take_gain<0) item.flags |= TS_RPP_TAKE_TRANSFORM;
                }
            } else if ((v=field(p,"FADEIN")) || (v=field(p,"FADEOUT"))) {
                int in = field(p,"FADEIN") != NULL;
                if (!number(&v,&a) || !number(&v,&b) || a < 0 || a > 255 || b < 0) {
                    item.flags |= TS_RPP_INVALID_ITEM; continue;
                }
                c = 0; (void)number(&v,&c);
                if (in) { item.fade_in_shape=a; item.fade_in=b; item.auto_in=c; }
                else { item.fade_out_shape=a; item.fade_out=b; item.auto_out=c; }
            } else if ((v=field(p,"LOOP")) || (v=field(p,"MUTE"))) {
                if (!number(&v,&a)) item.flags |= TS_RPP_INVALID_ITEM;
                else if (field(p,"LOOP")) item.loop = a != 0;
                else item.mute = a != 0;
            } else if ((v=field(p,"CHANMODE"))) {
                if (!number(&v,&a) || a != 0) item.flags |= TS_RPP_TAKE_TRANSFORM;
            } else if (field(p,"SM") || field(p,"TAKEVOLPAN")) {
                item.flags |= TS_RPP_TAKE_TRANSFORM;
            }
        } else if (source_depth && !extra_take && sources == 1) {
            if ((depth==nested_depth || (depth==source_depth && strcmp(item.source_type,"SECTION"))) && (v=field(p,"FILE"))) {
                if (item.path[0] || !word(v,item.path,sizeof(item.path))) item.flags |= TS_RPP_INVALID_ITEM;
            } else if (depth==source_depth && !strcmp(item.source_type,"SECTION")) {
                if ((v=field(p,"MODE"))) { if (number(&v,&a) && a>=0 && a<=255 && floor(a)==a) item.section_mode=(int)a; else item.flags |= TS_RPP_INVALID_ITEM; }
                else if ((v=field(p,"LENGTH"))) { if (!number(&v,&item.section_length) || item.section_length<0) item.flags |= TS_RPP_INVALID_ITEM; }
                else if ((v=field(p,"STARTPOS"))) { if (!number(&v,&item.section_start) || item.section_start<0) item.flags |= TS_RPP_INVALID_ITEM; }
                else if ((v=field(p,"OVERLAP"))) { if (!number(&v,&item.section_overlap) || item.section_overlap<0) item.flags |= TS_RPP_INVALID_ITEM; }
            }
        }
    }
    {
        int ok=!ferror(file) && root_seen && root_closed && !depth;
        free(pending); return ok;
    }
fail:
    free(pending); return 0;
}

int ts_foa_stereo_frame(const float input[4], TsFoaFormat format,
                        double azimuth, double elevation, double spread,
                        float output[2])
{
    const double pi = 3.14159265358979323846;
    double w, x, y, z, a, b, h, vertical, left, right;
    if (!input || !output || (format != TS_FOA_FUMA && format != TS_FOA_AMBIX_SN3D) ||
        !isfinite(azimuth) || !isfinite(elevation) || !isfinite(spread) ||
        fabs(elevation) > pi/2 || spread < 0 || spread > pi) return 0;
    for (int i=0; i<4; ++i) if (!isfinite(input[i])) return 0;
    if (format == TS_FOA_FUMA) {
        w = input[0]*1.4142135623730950488; x=input[1]; y=input[2]; z=input[3];
    } else {
        w=input[0]; x=input[3]; y=input[1]; z=input[2];
    }
    azimuth = fmod(azimuth,2*pi);
    a=azimuth+spread/2; b=azimuth-spread/2;
    h=cos(elevation); vertical=z*sin(elevation);
    left=.5*(w+h*(x*cos(a)+y*sin(a))+vertical);
    right=.5*(w+h*(x*cos(b)+y*sin(b))+vertical);
    /* No hard clip; reject values that cannot be represented as floats. */
    if (fabs(left)>FLT_MAX || fabs(right)>FLT_MAX) return 0;
    output[0]=(float)left; output[1]=(float)right;
    return 1;
}
