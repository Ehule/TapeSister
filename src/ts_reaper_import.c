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
    unsigned source_depth = 0, sources = 0, seen = 0;
    int root_seen = 0, root_closed = 0, extra_take = 0;
    if (!file || !visit) return 0;
    while (fgets(line, sizeof(line), file)) {
        const char *p, *v;
        double a, b, c;
        size_t n = strlen(line);
        if (n && line[n-1] != '\n' && !feof(file)) return 0;
        p = skip_space(line);
        if (!root_seen && n >= 3 && (unsigned char)line[0] == 0xef &&
            (unsigned char)line[1] == 0xbb && (unsigned char)line[2] == 0xbf)
            p = skip_space(line+3);
        if (!*p) continue;
        if (root_closed) return 0;
        if (*p == '<') {
            if (!depth) {
                if (root_seen || !field(p,"<REAPER_PROJECT")) return 0;
                root_seen = 1;
            } else if (depth == 1 && field(p,"<TRACK")) {
                ++track; track_depth = depth+1; track_name[0] = 0;
            } else if (track_depth && depth == track_depth && field(p,"<ITEM")) {
                memset(&item,0,sizeof(item));
                item.track = track; item.rate = item.gain = 1;
                memcpy(item.track_name,track_name,sizeof(track_name));
                item_depth = depth+1; source_depth = sources = seen = 0; extra_take = 0;
            } else if (item_depth && depth == item_depth && field(p,"<SOURCE")) {
                ++sources; source_depth = depth+1;
                if (sources > 1) item.flags |= TS_RPP_MULTIPLE_TAKES;
                if (!extra_take && sources == 1) {
                    if (!word(field(p,"<SOURCE"),item.source_type,sizeof(item.source_type)))
                        item.flags |= TS_RPP_INVALID_ITEM;
                    if (!supported_audio(item.source_type))
                        item.flags |= TS_RPP_UNSUPPORTED_SOURCE;
                }
            } else if (item_depth && depth == item_depth && field(p,"<TAKE")) {
                item.flags |= TS_RPP_MULTIPLE_TAKES; extra_take = 1;
            } else if (source_depth && field(p,"<SOURCE")) {
                item.flags |= TS_RPP_COMPLEX_SOURCE;
            }
            if (++depth > 256) return 0;
            continue;
        }
        if (*p == '>' && !*skip_space(p+1)) {
            if (!depth) return 0;
            if (depth == source_depth) source_depth = 0;
            if (depth == item_depth) {
                if (seen != 3 || item.position < 0 || item.length <= 0 ||
                    item.source_offset < 0 || item.rate <= 0 || !item.path[0] ||
                    item.fade_in < 0 || item.fade_out < 0)
                    item.flags |= TS_RPP_INVALID_ITEM;
                if (!sources) item.flags |= TS_RPP_UNSUPPORTED_SOURCE;
                if (!visit(&item, userdata)) return 0;
                item_depth = 0;
            }
            if (depth == track_depth) track_depth = 0;
            if (!--depth) root_closed = 1;
            continue;
        }
        if (!depth) return 0;
        if (track_depth && depth == track_depth && (v=field(p,"NAME"))) {
            if (!word(v,track_name,sizeof(track_name))) return 0;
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
                if (number(&v,&a) && a != 1) item.flags |= TS_RPP_TAKE_TRANSFORM;
            } else if ((v=field(p,"FADEIN")) || (v=field(p,"FADEOUT"))) {
                int in = field(p,"FADEIN") != NULL;
                if (!number(&v,&a) || !number(&v,&b) || a < 0 || a > 255 || b < 0) {
                    item.flags |= TS_RPP_INVALID_ITEM; continue;
                }
                c = 0; (void)number(&v,&c);
                if (in) { item.fade_in_shape=(int)a; item.fade_in=b; item.auto_in=c; }
                else { item.fade_out_shape=(int)a; item.fade_out=b; item.auto_out=c; }
            } else if ((v=field(p,"LOOP")) || (v=field(p,"MUTE"))) {
                if (!number(&v,&a)) item.flags |= TS_RPP_INVALID_ITEM;
                else if (field(p,"LOOP")) item.loop = a != 0;
                else item.mute = a != 0;
            } else if ((v=field(p,"CHANMODE"))) {
                if (!number(&v,&a) || a != 0) item.flags |= TS_RPP_TAKE_TRANSFORM;
            } else if (field(p,"SM") || field(p,"TAKEVOLPAN")) {
                item.flags |= TS_RPP_TAKE_TRANSFORM;
            }
        } else if (source_depth && depth == source_depth && !extra_take && sources == 1) {
            if ((v=field(p,"FILE"))) {
                if (item.path[0] || !word(v,item.path,sizeof(item.path)))
                    item.flags |= TS_RPP_INVALID_ITEM;
            }
        }
    }
    return !ferror(file) && root_seen && root_closed && !depth;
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
