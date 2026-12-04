#include "tapesister/reaper_import.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr,"check failed at line %d: %s\n",__LINE__,#c); exit(1); } } while (0)

typedef struct { TsRppItem items[8]; unsigned count; } Inventory;
static int collect(const TsRppItem *item, void *data)
{
    Inventory *inv = data;
    if (inv->count == 8) return 0;
    inv->items[inv->count++] = *item; return 1;
}
static int scan(const char *project, Inventory *inv)
{
    FILE *f = tmpfile();
    int ok;
    CHECK(f != NULL);
    CHECK(fputs(project,f) >= 0);
    rewind(f);
    ok = ts_rpp_scan(f,collect,inv);
    fclose(f);
    return ok;
}
static int near(double a, double b) { return fabs(a-b) < 1e-6; }

int main(void)
{
    Inventory inv = {0};
    const char *project =
        "<REAPER_PROJECT 0.1 \"7.0\" 0\r\n"
        " <TRACK {123}\r\n"
        "  NAME \"Atmosphere 1\"\r\n"
        "  NCHAN 8\r\n  PEAKCOL 27691313\r\n  VOLPAN 0.5 0 -1 -1 1\r\n"
        "  <FXCHAIN\r\n"
        "   <JS ATK/FOA/Encode/Stereo \"\"\r\n   >\r\n"
        "   <JS ATK/FOA/Transform/RotateTiltTumble \"\"\r\n   >\r\n"
        "   <ITEM\r\n    POSITION 99\r\n   >\r\n  >\r\n"
        "  <ITEM\r\n"
        "   POSITION 2.5\r\n   LENGTH 10.25\r\n"
        "   NAME \"Wind\"\r\n   SOFFS 3.25\r\n"
        "   VOLPAN 0.75 -0.2 2.5 -1\r\n"
        "   PLAYRATE 1 1 0 -1\r\n"
        "   FADEIN 1 0.25 0.1\r\n   FADEOUT 5.1 1.5 0\r\n"
        "   <SOURCE WAVE\r\n"
        "    FILE \"C:\\Archive\\B format\\wind.wav\"\r\n"
        "   >\r\n  >\r\n"
        "  <ITEM\r\n   POSITION 4\r\n   LENGTH 2\r\n"
        "   <SOURCE WAVE\r\n    FILE \"Media/other.wav\"\r\n   >\r\n"
        "   TAKE SEL\r\n   SOFFS 3\r\n"
        "   <SOURCE WAVE\r\n    FILE \"Media/active.wav\"\r\n   >\r\n  >\r\n"
        " >\r\n"
        " <TRACK\r\n  NAME Music\r\n"
        "  <ITEM\r\n   POSITION 4\r\n   LENGTH 2\r\n"
        "   <SOURCE SECTION\r\n    LENGTH 0\r\n    MODE 3\r\n    STARTPOS 0\r\n    OVERLAP 0.01\r\n    <SOURCE WAVE\r\n"
        "     FILE \"reverse.wav\"\r\n    >\r\n   >\r\n  >\r\n"
        "  <ITEM\r\n   POSITION 8\r\n   LENGTH 1\r\n"
        "   <SOURCE MIDI\r\n   >\r\n  >\r\n"
        "  <ITEM\r\n   POSITION 12\r\n   LENGTH 2\r\n"
        "   LOOP 1\r\n   MUTE 1\r\n   PLAYRATE 2 1 0 -1\r\n"
        "   <SOURCE FLAC\r\n    FILE \"Media/loop.flac\"\r\n   >\r\n  >\r\n"
        " >\r\n>\r\n";
    CHECK(scan(project,&inv));
    CHECK(inv.count == 5);
    CHECK(inv.items[0].flags == 0 && inv.items[0].track == 1);
    CHECK(!strcmp(inv.items[0].track_name,"Atmosphere 1"));
    CHECK(!strcmp(inv.items[0].path,"C:\\Archive\\B format\\wind.wav"));
    CHECK(!strcmp(inv.items[0].name,"Wind"));
    CHECK(near(inv.items[0].position,2.5) && near(inv.items[0].length,10.25));
    CHECK(near(inv.items[0].source_offset,3.25));
    CHECK(near(inv.items[0].gain,.75) && near(inv.items[0].pan,-.2));
    CHECK(near(inv.items[0].take_gain,2.5) && near(inv.items[0].track_gain,.5));
    CHECK(inv.items[0].track_channels==8 && inv.items[0].track_color==27691313);
    CHECK(inv.items[0].atk_hints==(TS_RPP_ATK_ENCODE|TS_RPP_ATK_TRANSFORM));
    CHECK(near(inv.items[0].fade_in,.25) && near(inv.items[0].fade_out,1.5));
    CHECK(near(inv.items[0].auto_in,.1) && near(inv.items[0].fade_out_shape,5.1));
    CHECK(inv.items[1].flags & TS_RPP_MULTIPLE_TAKES);
    CHECK(!strcmp(inv.items[1].path,"Media/other.wav"));
    CHECK(inv.items[2].track == 2 && (inv.items[2].flags & TS_RPP_COMPLEX_SOURCE));
    CHECK(inv.items[2].flags==TS_RPP_COMPLEX_SOURCE);
    CHECK(inv.items[2].section_mode==3 && near(inv.items[2].section_overlap,.01));
    CHECK(!strcmp(inv.items[2].path,"reverse.wav"));
    CHECK(!inv.items[2].atk_hints && !inv.items[2].track_channels);
    CHECK(inv.items[3].flags & TS_RPP_UNSUPPORTED_SOURCE);
    CHECK(inv.items[4].flags & TS_RPP_TAKE_TRANSFORM);
    CHECK(inv.items[4].loop && inv.items[4].mute);
    inv.count=0;
    CHECK(!scan("<REAPER_PROJECT\n <TRACK\n",&inv));
    inv.count=0;
    CHECK(scan("<REAPER_PROJECT\n <TRACK\n <ITEM\n POSITION nan\n LENGTH 1\n"
               " <SOURCE WAVE\n FILE foo.wav\n >\n >\n >\n>\n",&inv));
    CHECK(inv.count==1 && (inv.items[0].flags & TS_RPP_INVALID_ITEM));

    const double pi=3.14159265358979323846;
    float fuma[4]={.7071067811865475f,.3f,.2f,.1f};
    float ambix[4]={1,.2f,.1f,.3f};
    float a[2], b[2];
    CHECK(ts_foa_stereo_frame(fuma,TS_FOA_FUMA,.3,.2,pi/2,a));
    CHECK(ts_foa_stereo_frame(ambix,TS_FOA_AMBIX_SN3D,.3,.2,pi/2,b));
    CHECK(near(a[0],b[0]) && near(a[1],b[1]));
    const float y[4]={0,0,1,0};
    CHECK(ts_foa_stereo_frame(y,TS_FOA_FUMA,0,0,pi,a));
    CHECK(near(a[0],.5) && near(a[1],-.5));
    CHECK(ts_foa_stereo_frame(y,TS_FOA_FUMA,pi,0,pi,a));
    CHECK(near(a[0],-.5) && near(a[1],.5));
    const float z[4]={0,0,0,1};
    CHECK(ts_foa_stereo_frame(z,TS_FOA_FUMA,0,pi/2,pi/2,a));
    CHECK(near(a[0],.5) && near(a[1],.5));
    CHECK(!ts_foa_stereo_frame(z,TS_FOA_FUMA,0,0,-1,a));
    CHECK(near(a[0],.5) && near(a[1],.5));
    puts("REAPER inventory and FOA stereo tests passed");
    return 0;
}
