#include "tapesister/sunvox_fx.h"
#include "sundog.h"
#define SVH_INLINES
#include "sunvox_engine_helper.h"
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cmath>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

const char *g_app_config[] = { nullptr };
const char *g_app_log = nullptr;
const char *g_app_name = "TapeSister";
const char *g_app_name_short = "TapeSister";
int app_global_init() { return sunvox_global_init(); }
int app_global_deinit() { return sunvox_global_deinit(); }

struct TsSunVoxFactory {
    const char *name, *category;
    const unsigned char *data;
    size_t size;
};
#include "sunvox_catalog.inc"

namespace {
// SYNX Stereo_Magix exposes eight SDK controls. Append a host-only slider
// to this exact factory revision. Unset (-1) keeps saved mixes unchanged.
constexpr uint64_t magix_patch=UINT64_C(0x6154f18c891264a1);
constexpr int magix_balance=8;
constexpr int patch_count=sizeof(factories)/sizeof(factories[0]);
const char *standard_effects[]={"Amplifier","Compressor","DC Blocker","Delay",
    "Distortion","Echo","EQ","FFT","Filter","Filter Pro","Flanger","LFO",
    "Loop","Modulator","Pitch shifter","Reverb","Smooth","Vocal filter","Vibrato","WaveShaper"};
constexpr int standard_count=sizeof(standard_effects)/sizeof(standard_effects[0]);
constexpr size_t max_patch=8*1024*1024, max_imports=128*1024*1024;
struct Resource {
    uint64_t key=0;
    std::string name, category;
    const unsigned char *data=nullptr;
    size_t size=0, received=0;
    std::vector<unsigned char> owned;
    std::vector<TsSunVoxParameter> params;
    bool complete=false, described=false;
    int factory=-1;
};
std::mutex resources_mutex;
std::once_flag globals_once;
std::vector<std::unique_ptr<Resource>> resources;
size_t imported_bytes=0;

uint64_t hash_bytes(const unsigned char *data,size_t size) {
    uint64_t h=UINT64_C(14695981039346656037);
    for(size_t i=0;i<size;++i) h=(h^data[i])*UINT64_C(1099511628211);
    return h;
}
void globals() {
    std::call_once(globals_once,[] {
        sundog_global_init();
        slog_disable(1,1);
        for(size_t i=0;i<sizeof(factories)/sizeof(factories[0]);++i) {
            const auto &f=factories[i];
            std::unique_ptr<Resource> r(new Resource);
            r->key=hash_bytes(f.data,f.size);r->name=f.name;r->category=f.category;
            r->data=f.data;r->size=f.size;r->complete=true;r->factory=(int)i;
            resources.push_back(std::move(r));
        }
        for(int i=0;i<standard_count;++i) {
            std::unique_ptr<Resource> r(new Resource);
            r->name=standard_effects[i];r->category="Standard effects";
            const unsigned char header[]={'S','S','Y','N',0,0,0,0};
            r->owned.assign(header,header+8);
            auto block=[&](const char *tag,const char *value) {
                unsigned n=value?(unsigned)strlen(value)+1:0;
                r->owned.insert(r->owned.end(),tag,tag+4);
                for(int b=0;b<4;++b)r->owned.push_back((n>>(8*b))&255);
                if(n)r->owned.insert(r->owned.end(),value,value+n);
            };
            block("STYP",standard_effects[i]);block("SNAM",standard_effects[i]);block("SEND",nullptr);
            r->data=r->owned.data();r->size=r->owned.size();r->key=hash_bytes(r->data,r->size);
            r->complete=true;r->factory=patch_count+i;resources.push_back(std::move(r));
        }
    });
}
Resource *find_resource(uint64_t key) {
    for(auto &r:resources) if(r->key==key) return r.get();
    return nullptr;
}
bool patch_shape(const unsigned char *data,size_t size) {
    if(size<16 || size>max_patch || memcmp(data,"SSYN\0\0\0\0",8))return false;
    size_t at=8;bool type=false,finish=false;int chunks=0,chunk=-1;
    while(at+8<=size) {
        uint32_t len=(uint32_t)data[at+4]|((uint32_t)data[at+5]<<8)|
            ((uint32_t)data[at+6]<<16)|((uint32_t)data[at+7]<<24);
        if(len>size-at-8)return false;
        const unsigned char *v=data+at+8;
        const char *scalar[]={"VERS","SFFF","SFIN","SREL","SSCL","SVPR","SMII","SMIC","SMIB","SMIP","CVAL","CHNK","CHNM","CHFF","CHFR"};
        for(const char *tag:scalar)if(!memcmp(data+at,tag,4) && len!=4)return false;
        if(!memcmp(data+at,"SCOL",4) && len!=3)return false;
        if(!memcmp(data+at,"SMIN",4) && (!len || v[len-1]))return false;
        if(!memcmp(data+at,"STYP",4))type=len>1 && v[len-1]==0;
        if(!memcmp(data+at,"CHNK",4)) {
            uint32_t n=(uint32_t)v[0]|((uint32_t)v[1]<<8)|((uint32_t)v[2]<<16)|((uint32_t)v[3]<<24);
            if(n>4096 || chunks)return false;chunks=(int)n;
        }
        if(!memcmp(data+at,"CHNM",4)) {
            uint32_t n=(uint32_t)v[0]|((uint32_t)v[1]<<8)|((uint32_t)v[2]<<16)|((uint32_t)v[3]<<24);
            if(n>=(uint32_t)chunks)return false;chunk=(int)n;
        }
        if((!memcmp(data+at,"CHDT",4) || !memcmp(data+at,"CHFF",4) || !memcmp(data+at,"CHFR",4)) && chunk<0)return false;
        if(!memcmp(data+at,"SEND",4)){if(len || at+8!=size)return false;finish=true;}
        at+=8+len;
    }
    return at==size && type && finish;
}
void select_resource(TsSunVoxControls *c,const Resource *r) {
    memset(c,0,sizeof(*c));c->patch=r->key;c->note=60;c->velocity=128;c->ready=1;c->quantum=TS_SUNVOX_DEFAULT_QUANTUM;
    std::fill(c->value,c->value+TS_SUNVOX_CONTROLS,-1);
}
int stream_control(sunvox_stream_command,void *,sunvox_engine *) { return 0; }
uint32_t read_u32(const unsigned char *p) {
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
std::string patch_name(const unsigned char *data,size_t size) {
    for(size_t at=8;at+8<=size;) {
        uint32_t n=read_u32(data+at+4);
        if(!memcmp(data+at,"SNAM",4)) {
            std::string name;
            for(size_t i=0;i<n && name.size()<79 && data[at+8+i];++i) {
                unsigned char ch=data[at+8+i];
                if(ch>=32 && ch!=127)name+=(char)ch;
            }
            if(!name.empty())return name;
        }
        at+=8+n;
    }
    return "Imported SunVox patch";
}
}
struct TsSunVoxEngine {
    sunvox_engine engine{};
    TsSunVoxControls requested{}, applied{};
    unsigned rate=0, cursor=0, quantum=TS_SUNVOX_QUANTUM;
    int patch=-1, input=-1;
    uint64_t frames=0;
    float input_buffer[TS_SUNVOX_MAX_QUANTUM*2]{};
    float output_buffer[TS_SUNVOX_MAX_QUANTUM*2]{};
    float dry_buffer[TS_SUNVOX_MAX_QUANTUM*2]{};
    size_t patch_bytes=0;
    int initial[TS_SUNVOX_CONTROLS]{};
    unsigned parallel_cost=0;
    bool magix=false;
    struct {
        struct Power { double dd=0,ww=0,dw=0; } channel[2];
        double average=0,slew=0,trim=1;
    } balance;
};
// Read-only inspection hook in the pinned MetaModule translation unit.
sunvox_engine *tapesister_metamodule_engine(psynth_module *mod);
static unsigned parallel_cost(psynth_net *net,unsigned depth=0)
{
#ifdef DENORMAL_NUMBERS
    // This SDK configuration uses process-global noise state in DSP loops.
    (void)net;(void)depth;return 0;
#else
    if(!net || depth>32)return 0;
    unsigned total=0;
    for(int i=1;i<net->mods_num;++i) {
        psynth_module *m=&net->mods[i];if(!(m->flags&PSYNTH_FLAG_EXISTS))continue;
        if(!m->handler)return 0;
        psynth_event e{};e.command=PS_CMD_GET_NAME;
        const char *name=(const char *)m->handler(i,&e,net);if(!name)return 0;
        if(!strcmp(name,"MetaModule")) {
            sunvox_engine *child=tapesister_metamodule_engine(m);
            unsigned nested=child?parallel_cost(child->net,depth+1):0;
            if(!nested)return 0;total+=nested;
        } else if(!strcmp(name,"Reverb"))total+=32;
        else if(!strcmp(name,"Echo") || !strcmp(name,"Delay"))total+=4;
        else if(!strcmp(name,"Amplifier") || !strcmp(name,"Pitch2Ctl") || !strcmp(name,"MultiSynth") || !strcmp(name,"MultiCtl"))++total;
        else if(strcmp(name,"Input"))return 0;
        // Unknown modules and filters stay serial: some filter LFO modes
        // consume the SDK's process-global random generator.
    }
    return total;
#endif
}
unsigned ts_sunvox_parallel_cost(const TsSunVoxEngine *s)
{
    // Weight admission by work per wake-up. A single 256-frame Reverb is
    // cheaper inline in repeated measurements; larger nested graphs may qualify.
    return s && s->quantum>=256?s->parallel_cost*(s->quantum/256)/4:0;
}

int ts_sunvox_factory_count() { return patch_count+standard_count; }
const char *ts_sunvox_factory_name(int i) {
    return i>=0 && i<patch_count?factories[i].name:i>=patch_count && i<ts_sunvox_factory_count()?standard_effects[i-patch_count]:"";
}
const char *ts_sunvox_factory_category(int i) {
    return i>=0 && i<patch_count?factories[i].category:i>=patch_count && i<ts_sunvox_factory_count()?"Standard effects":"";
}
int ts_sunvox_select(TsSunVoxControls *c,int i) {
    if(!c || i<0 || i>=ts_sunvox_factory_count())return 0;
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    select_resource(c,resources[i].get());return 1;
}
void ts_sunvox_default(TsSunVoxControls *c) {
    int at=0;
    for(int i=0;i<ts_sunvox_factory_count();++i)
        if(!strcmp(ts_sunvox_factory_name(i),"cube48 ShimmerClassic"))at=i;
    ts_sunvox_select(c,at);
}
int ts_sunvox_import(TsSunVoxControls *c,const char *path) {
    return ts_sunvox_import_ex(c,path,nullptr,0);
}
int ts_sunvox_import_ex(TsSunVoxControls *c,const char *path,char *error,size_t error_size) {
    if(error && error_size)error[0]=0;
    auto fail=[&](const char *message)->int {
        if(error && error_size)snprintf(error,error_size,"%s",message);
        return 0;
    };
    if(!c)return fail("No SunVox effect selected.");
    try {
    std::string filename=path?path:"";
    size_t first=filename.find_first_not_of(" \t\r\n"),last=filename.find_last_not_of(" \t\r\n");
    filename=first==std::string::npos?"":filename.substr(first,last-first+1);
    if(filename.size()>=2 && ((filename.front()=='\"' && filename.back()=='\"') ||
        (filename.front()=='\'' && filename.back()=='\'')))filename=filename.substr(1,filename.size()-2);
    if(filename.empty())return fail("Choose a .sunsynth file with BROWSE, paste its path, or drop it here.");
#ifdef _WIN32
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,filename.c_str(),-1,nullptr,0);
    if(!count)return fail("The patch path is not valid UTF-8. Choose the file again.");
    std::vector<wchar_t> wide((size_t)count);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,filename.c_str(),-1,wide.data(),count);
    FILE *f=_wfopen(wide.data(),L"rb");
#else
    FILE *f=fopen(filename.c_str(),"rb");
#endif
    if(!f)return fail(errno==ENOENT?"Patch file not found. Check the path or choose it with BROWSE.":
        errno==EACCES?"Permission denied reading the patch file.":"Cannot open the patch file for reading.");
    std::unique_ptr<FILE,decltype(&fclose)> file(f,fclose);
    if(fseek(f,0,SEEK_END))return fail("Cannot read the patch file. Choose a regular .sunsynth file.");
    long bytes=ftell(f);rewind(f);
    if(bytes<0)return fail("Cannot determine the patch file size.");
    if((size_t)bytes>max_patch)return fail("Patch exceeds the 8 MiB per-file limit.");
    if(bytes<16)return fail("Patch is empty or truncated; expected a .sunsynth module.");
    std::vector<unsigned char> data((size_t)bytes);
    if(fread(data.data(),1,data.size(),f)!=data.size())return fail("Could not read the complete patch file.");
    if(!memcmp(data.data(),"SVOX",4))return fail("This is a .sunvox song. Export it as a .sunsynth MetaModule first.");
    if(!patch_shape(data.data(),data.size()))return fail("Invalid or truncated .sunsynth module. Export it again from SunVox.");
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    uint64_t key=hash_bytes(data.data(),data.size());Resource *r=find_resource(key);
    if(r && (r->size!=data.size() || (r->complete && memcmp(r->data,data.data(),data.size()))))
        return fail("Patch identity conflicts with a cached file. Save your project and restart TapeSister.");
    if(!r) {
        if(imported_bytes+data.size()>max_imports)return fail("Imported patches reached the 128 MiB cache limit. Save your project and restart TapeSister.");
        std::unique_ptr<Resource> next(new Resource);r=next.get();
        r->key=key;r->name=patch_name(data.data(),data.size());r->category="Imported";
        r->size=data.size();r->owned=std::move(data);r->data=r->owned.data();r->complete=true;
        resources.push_back(std::move(next));imported_bytes+=r->size;
    } else if(!r->complete) {
        // A failed project load may have reserved this key with partial bytes.
        // A fully validated import repairs it without charging the cache twice.
        r->name=patch_name(data.data(),data.size());r->owned=std::move(data);
        r->data=r->owned.data();r->received=0;r->complete=true;
    }
    select_resource(c,r);return 1;
    } catch(const std::bad_alloc &) {
        return fail("Not enough memory to import this patch.");
    }
}
const char *ts_sunvox_name(const TsSunVoxControls *c) {
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);return r && r->complete?r->name.c_str():"SunVox FX";
}
const char *ts_sunvox_category(const TsSunVoxControls *c) {
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);return r && r->complete?r->category.c_str():"";
}
unsigned ts_sunvox_quantum(const TsSunVoxControls *c) {
    return c && c->quantum?(unsigned)c->quantum:TS_SUNVOX_QUANTUM;
}
int ts_sunvox_valid(const TsSunVoxControls *c) {
    if(!c || !c->patch || !c->ready || c->note<0 || c->note>119 || c->velocity<0 || c->velocity>256 ||
        c->held<0 || c->held>1 ||
        (c->quantum && c->quantum!=64 && c->quantum!=256 && c->quantum!=1024))return 0;
    for(int v:c->value)if(v < -1 || v>32768)return 0;
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);return r && r->complete;
}
int ts_sunvox_parameter_count(const TsSunVoxControls *c) {
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);return r?(int)r->params.size():0;
}
int ts_sunvox_parameter(const TsSunVoxControls *c,int i,TsSunVoxParameter *out) {
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);
    if(!r || i<0 || i>=(int)r->params.size())return 0;
    *out=r->params[i];return 1;
}
TsSunVoxEngine *ts_sunvox_new(const TsSunVoxControls *c,unsigned rate) {
    if(!ts_sunvox_valid(c) || rate<8000 || rate>192000)return nullptr;
    Resource *r;
    {std::lock_guard<std::mutex> guard(resources_mutex);r=find_resource(c->patch);}
    std::unique_ptr<TsSunVoxEngine> s(new TsSunVoxEngine);
    s->rate=rate;s->quantum=ts_sunvox_quantum(c);s->patch_bytes=r->size;
    sunvox_engine_init(SUNVOX_FLAG_CREATE_MODULES|SUNVOX_FLAG_ONE_THREAD|SUNVOX_FLAG_MAIN|
        SUNVOX_FLAG_NO_GUI|SUNVOX_FLAG_NO_SCOPE|SUNVOX_FLAG_NO_MIDI,rate,
        nullptr,nullptr,stream_control,nullptr,&s->engine);
    sfs_file file=sfs_open_in_memory((void *)r->data,r->size);
    s->patch=sunvox_load_module_from_fd(-1,0,0,0,file,0,&s->engine);sfs_close(file);
    if(s->patch<1){sunvox_engine_close(&s->engine);return nullptr;}
    s->input=psynth_add_module(-1,get_module_handler_by_name("Input",&s->engine),"Input",0,
        0,0,0,s->engine.bpm,s->engine.speed,s->engine.net);
    if(s->input<1){sunvox_engine_close(&s->engine);return nullptr;}
    psynth_do_command(s->input,PS_CMD_SETUP_FINISHED,s->engine.net);
    psynth_make_link(s->patch,s->input,s->engine.net);
    psynth_make_link(0,s->patch,s->engine.net);
    s->engine.net->global_volume=256;
    // Input defaults to mono in SunVox. Set stereo before the first audio frame.
    psynth_module *input=psynth_get_module(s->input,s->engine.net);
    *input->ctls[1].val=1;
    psynth_module *mod=psynth_get_module(s->patch,s->engine.net);
    s->magix=c->patch==magix_patch && r->factory>=0 && mod->ctls_num==magix_balance;
    if(s->magix) {
        s->balance.average=1.0-std::exp(-1.0/(0.120*rate));
        s->balance.slew=1.0-std::exp(-1.0/(0.030*rate));
    }
    {
        std::lock_guard<std::mutex> guard(resources_mutex);
        if(!r->described) {
            int count=std::min<int>(TS_SUNVOX_CONTROLS,mod->ctls_num);
            for(int i=0;i<count;++i) {
                TsSunVoxParameter p{};auto &ctl=mod->ctls[i];
                snprintf(p.name,sizeof(p.name),"%s",ctl.name?ctl.name:"Control");
                snprintf(p.unit,sizeof(p.unit),"%s",ctl.label?ctl.label:"");
                p.minimum=ctl.min;p.maximum=ctl.max;p.initial=*ctl.val;p.offset=ctl.show_offset;p.discrete=ctl.type==1;
                r->params.push_back(p);
            }
            if(s->magix) {
                TsSunVoxParameter p{"Mix balance","%",0,100,0,0,0};
                r->params.push_back(p);
            }
            r->described=true;
        }
    }
    for(int i=0;i<std::min<int>(TS_SUNVOX_CONTROLS,mod->ctls_num);++i) {
        auto &ctl=mod->ctls[i];
        s->initial[i]=ctl.type==1?*ctl.val:ctl.max==ctl.min?0:
            (int)((int64_t)(*ctl.val-ctl.min)*32768/(ctl.max-ctl.min));
    }
    s->requested=*c;s->applied=*c;
    std::fill(s->applied.value,s->applied.value+TS_SUNVOX_CONTROLS,-2);
    s->applied.held=0;
    s->parallel_cost=parallel_cost(s->engine.net);
    return s.release();
}
void ts_sunvox_free(TsSunVoxEngine *s) {
    if(s){sunvox_engine_close(&s->engine);delete s;}
}
void ts_sunvox_set(TsSunVoxEngine *s,const TsSunVoxControls *c) { if(s)s->requested=*c; }
// Compare the interference in each channel with its own dry + wet power.
// The expected L/R ratio can be anything, including an intentional pan.
// Keep the estimator on the audio thread, separate from queued SDK renders.
void ts_sunvox_mix_frame(TsSunVoxEngine *s,const float dry[2],const float wet[2],
                         float gain,float mix,float out[2]) {
    out[0]=dry[0]+(wet[0]*gain-dry[0])*mix;
    out[1]=dry[1]+(wet[1]*gain-dry[1])*mix;
    if(!s || !s->magix)return;
    auto &b=s->balance;
    const int control=s->requested.value[magix_balance];
    if(control<=0 && b.trim==1.0)return;

    const double a=1.0-mix,w=(double)mix*gain;
    double ratio[2],power[2];
    for(int i=0;i<2;++i) {
        auto &p=b.channel[i];
        const double d=dry[i],v=wet[i];
        p.dd+=b.average*(d*d-p.dd);
        p.ww+=b.average*(v*v-p.ww);
        p.dw+=b.average*(d*v-p.dw);
        // Re-evaluate at the current mix so bypass and automation don't
        // inherit an old cross term. Regularize near silence and deep nulls.
        power[i]=a*a*p.dd+w*w*p.ww;
        ratio[i]=1.0+2.0*a*w*p.dw/(power[i]+1e-10);
    }
    double target=1.0;
    if(control>0 && power[0]>1e-10 && power[1]>1e-10) {
        // Reciprocal gains split the dB correction. Bound either side to
        // +/-3.01 dB even when one side cancels almost completely.
        const double relative=(ratio[1]+1e-6)/(ratio[0]+1e-6);
        target+=(std::sqrt(std::sqrt(std::max(0.25,std::min(4.0,relative))))-1.0)*(control/32768.0);
    }
    b.trim+=b.slew*(target-b.trim);
    if(control<=0 && std::fabs(b.trim-1.0)<1e-6) {
        b.trim=1.0;
        for(auto &p:b.channel)p={};
        return;
    }
    if(mix<=0 || mix>=1 || gain==0)return;
    // Fade any residual trim smoothly at the ends of a fast mix sweep.
    const double depth=std::min(1.0,20.0*std::min(a,(double)mix));
    const double trim=1.0+(b.trim-1.0)*depth;
    out[0]=(float)(out[0]*trim);
    out[1]=(float)(out[1]/trim);
}
unsigned ts_sunvox_span_limit(const TsSunVoxEngine *s) {
    return s && s->cursor<s->quantum?s->quantum-s->cursor:1;
}
int ts_sunvox_stage_span(TsSunVoxEngine *s,const float *input,float *wet,float *dry,unsigned frames) {
    if(!s || !frames || frames>s->quantum-s->cursor)return 0;
    unsigned at=s->cursor*2;
    memcpy(wet,s->output_buffer+at,frames*2*sizeof(float));
    memcpy(dry,s->dry_buffer+at,frames*2*sizeof(float));
    for(unsigned i=0;i<frames*2;++i)s->input_buffer[at+i]=std::isfinite(input[i])?input[i]:0;
    s->cursor+=frames;
    return s->cursor==s->quantum;
}
int ts_sunvox_stage_frame(TsSunVoxEngine *s,float l,float r,float wet[2],float dry[2]) {
    // Defensive serial drain for callers that did not finish their prior batch.
    if(s->cursor==s->quantum)ts_sunvox_render_pending(s);
    unsigned at=s->cursor*2;
    wet[0]=s->output_buffer[at];wet[1]=s->output_buffer[at+1];
    dry[0]=s->dry_buffer[at];dry[1]=s->dry_buffer[at+1];
    s->input_buffer[at]=std::isfinite(l)?l:0;s->input_buffer[at+1]=std::isfinite(r)?r:0;
    return ++s->cursor==s->quantum;
}
void ts_sunvox_process(TsSunVoxEngine *s,float l,float r,float wet[2],float dry[2]) {
    if(ts_sunvox_stage_frame(s,l,r,wet,dry))ts_sunvox_render_pending(s);
}
void ts_sunvox_render_pending(TsSunVoxEngine *s) {
    if(!s || s->cursor!=s->quantum)return;
    s->cursor=0;
    stime_ticks_t t=(stime_ticks_t)(s->frames*stime_ticks_per_second()/s->rate);
    psynth_module *m=psynth_get_module(s->patch,s->engine.net);
    for(int i=0;i<std::min<int>(TS_SUNVOX_CONTROLS,m->ctls_num);++i) {
        int v=s->requested.value[i];
        if(v!=s->applied.value[i] && (v>=0 || s->applied.value[i]>=0)) {
            psynth_event event{};event.command=PS_CMD_SET_GLOBAL_CONTROLLER;
            event.controller.ctl_num=i;event.controller.ctl_val=v;
            // SunVox controller events use raw values for enum controls.
            if(v<0)event.controller.ctl_val=s->initial[i];
            else if(m->ctls[i].type==1)
                event.controller.ctl_val=m->ctls[i].min+(int)((int64_t)v*(m->ctls[i].max-m->ctls[i].min)/32768);
            sunvox_add_psynth_event_UNSAFE(s->patch,&event,&s->engine);
        }
    }
    if(s->requested.held!=s->applied.held ||
       (s->requested.held && s->requested.note!=s->applied.note)) {
        if(s->applied.held)svh_send_event(&s->engine,t,0,128,0,s->patch+1,0,0);
        if(s->requested.held)svh_send_event(&s->engine,t,0,s->requested.note+1,s->requested.velocity,s->patch+1,0,0);
    }
    s->applied=s->requested;
    sunvox_render_data data{};
    data.in_type=sound_buffer_float32;data.in_buffer=s->input_buffer;data.in_channels=2;
    data.buffer_type=sound_buffer_float32;data.buffer=s->output_buffer;
    data.frames=s->quantum;data.channels=2;data.out_time=t;
    if(!sunvox_render_piece_of_sound(&data,&s->engine) || data.silence)
        memset(s->output_buffer,0,s->quantum*2*sizeof(float));
    for(unsigned i=0;i<s->quantum*2;++i)
        if(!std::isfinite(s->output_buffer[i]))s->output_buffer[i]=0;
    memcpy(s->dry_buffer,s->input_buffer,s->quantum*2*sizeof(float));
    s->frames+=s->quantum;
}
size_t ts_sunvox_memory(const TsSunVoxEngine *s) { return s?sizeof(*s)+s->patch_bytes:0; }

int ts_sunvox_write(FILE *file,const char *prefix,const TsSunVoxControls *c) {
    if(!file || !prefix || !ts_sunvox_valid(c))return 0;
    std::lock_guard<std::mutex> guard(resources_mutex);
    Resource *r=find_resource(c->patch);
    if(fprintf(file,"%s.Format=1\n%s.Patch=%016llx\n",prefix,prefix,(unsigned long long)c->patch)<0)return 0;
    if(r->factory<0) {
        if(fprintf(file,"%s.Size=%zu\n",prefix,r->size)<0)return 0;
        for(size_t at=0;at<r->size;at+=256) {
            if(fprintf(file,"%s.Data%zu=",prefix,at)<0)return 0;
            for(size_t i=at;i<std::min(at+256,r->size);++i)
                if(fprintf(file,"%02x",r->data[i])<0)return 0;
            if(fputc('\n',file)==EOF)return 0;
        }
        if(fprintf(file,"%s.Complete=1\n",prefix)<0)return 0;
    }
    if(ts_sunvox_quantum(c)!=TS_SUNVOX_QUANTUM &&
       fprintf(file,"%s.Quantum=%u\n",prefix,ts_sunvox_quantum(c))<0)return 0;
    for(int i=0;i<TS_SUNVOX_CONTROLS;++i)
        if(c->value[i]>=0 && fprintf(file,"%s.Ctl%d=%d\n",prefix,i,c->value[i])<0)return 0;
    return fprintf(file,"%s.Note=%d,%d,%d\n",prefix,c->note,c->velocity,c->held)>=0;
}
int ts_sunvox_read(TsSunVoxControls *c,const char *key,const char *value) {
    globals();std::lock_guard<std::mutex> guard(resources_mutex);
    if(!strcmp(key,"Format")) {
        if(strcmp(value,"1"))return -1;
        memset(c,0,sizeof(*c));std::fill(c->value,c->value+TS_SUNVOX_CONTROLS,-1);
        c->note=60;c->velocity=128;c->quantum=TS_SUNVOX_QUANTUM;return 1;
    }
    char extra;unsigned long long number=0;
    if(!strcmp(key,"Patch")) {
        if(strlen(value)!=16 || sscanf(value,"%16llx%c",&number,&extra)!=1 || !number)return -1;
        c->patch=number;
        Resource *r=find_resource(c->patch);c->ready=r && r->factory>=0;
        return 1;
    }
    if(!strcmp(key,"Size")) {
        if(sscanf(value,"%llu%c",&number,&extra)!=1 || number<16 || number>max_patch || !c->patch)return -1;
        c->ready=0;c->received=0;
        Resource *r=find_resource(c->patch);
        if(r) {
            if(r->size!=number)return -1;
            if(!r->complete)r->received=0;
        } else {
            if(imported_bytes+number>max_imports)return -1;
            std::unique_ptr<Resource> next(new Resource);r=next.get();
            r->key=c->patch;r->size=(size_t)number;r->owned.resize(r->size);r->data=r->owned.data();
            r->category="Imported";imported_bytes+=r->size;resources.push_back(std::move(next));
        }
        return 1;
    }
    if(!strncmp(key,"Data",4)) {
        if(sscanf(key+4,"%llu%c",&number,&extra)!=1)return -1;
        Resource *r=find_resource(c->patch);size_t n=strlen(value);
        if(!r || !n || n%2 || n>512 || number>r->size || n/2>r->size-number ||
            number!=c->received)return -1;
        auto nibble=[](char ch)->int {
            if(ch>='0' && ch<='9')return ch-'0';
            if(ch>='a' && ch<='f')return ch-'a'+10;
            return -1;
        };
        for(size_t i=0;i<n;i+=2) {
            int a=nibble(value[i]),b=nibble(value[i+1]);if(a<0 || b<0)return -1;
            unsigned char byte=(unsigned char)(a*16+b);
            if(r->complete){if(r->data[number+i/2]!=byte)return -1;}
            else r->owned[number+i/2]=byte;
        }
        if(!r->complete)r->received+=n/2;
        c->received+=n/2;
        return 1;
    }
    if(!strcmp(key,"Complete")) {
        Resource *r=find_resource(c->patch);
        if(strcmp(value,"1") || !r || c->received!=r->size)return -1;
        if(!r->complete) {
            if(r->received!=r->size || !patch_shape(r->data,r->size) || hash_bytes(r->data,r->size)!=r->key)return -1;
            r->name=patch_name(r->data,r->size);r->complete=true;
        }
        c->ready=1;c->received=0;return 1;
    }
    if(!strncmp(key,"Ctl",3)) {
        int at=-1,v=-1;
        if(sscanf(key+3,"%d%c",&at,&extra)!=1 || at<0 || at>=TS_SUNVOX_CONTROLS ||
            sscanf(value,"%d%c",&v,&extra)!=1 || v<0 || v>32768)return -1;
        c->value[at]=v;return 1;
    }
    if(!strcmp(key,"Quantum")) {
        int v;
        if(sscanf(value,"%d%c",&v,&extra)!=1 || (v!=64 && v!=256 && v!=1024))return -1;
        c->quantum=v;return 1;
    }
    if(!strcmp(key,"Note")) {
        int note,velocity,held;
        if(sscanf(value,"%d,%d,%d%c",&note,&velocity,&held,&extra)!=3 ||
            note<0 || note>119 || velocity<0 || velocity>256 || held<0 || held>1)return -1;
        c->note=note;c->velocity=velocity;c->held=held;return 1;
    }
    return -1;
}

float ts_sunvox_normalized(const TsSunVoxControls *c,int index)
{
    if(!c || index<0 || index>=TS_SUNVOX_CONTROLS)return 0;
    if(c->value[index]>=0)return c->value[index]/32768.f;
    TsSunVoxParameter p;if(!ts_sunvox_parameter(c,index,&p) || p.maximum==p.minimum)return 0;
    return (p.initial-p.minimum)/(float)(p.maximum-p.minimum);
}
