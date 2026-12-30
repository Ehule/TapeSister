/* Only the UI touches the project. Generated parents are reproducible from
   seeds. Workers own their staging buffers until joined by the UI. */
static uint32_t cw_random_sound(uint32_t *s)
{
    uint32_t x=*s?*s:0x893fd83bu;
    x^=x<<13;x^=x>>17;x^=x<<5;
    return *s=x;
}

static void cw_bank_free(TsCwBank *bank)
{
    for(int i=0;i<CW_SLOTS;i++)free(bank->texture[i].data);
    *bank=(TsCwBank){0};
}

/* The release keeps its original bank even if a new render finishes
   in the middle of a fade. No allocation, render or disposal on the DSP. */
static void cw_crossfade(SDL_AudioDeviceID device)
{
    if(device)SDL_LockAudioDevice(device);
    ts_cw_transition(&cw.sound,&cw.release,cw.game.fade_seconds);
    if(cw.sound.previous && cw.release.bank){
        cw.fading=cw.materials;
        cw.release.bank=&cw.fading;
    }
    if(device)SDL_UnlockAudioDevice(device);
    cw_bank_free(&cw.retired);
}

static int cw_bank_prepare(TsCwBank *bank,int i,const TsSample *sample,
                           size_t first,size_t last,unsigned rate)
{
    TsCwTexture t={0};
    if(!ts_cw_texture(&t,sample,first,last,rate))return 0;
    double power=0;
    for(unsigned j=0;j<t.frames;j++)power+=t.data[j]*t.data[j];
    if(power<1.e-10*t.frames){free(t.data);return 0;}
    /* Keep dynamics inside a sound. Bound makeup on quiet recordings. */
    bank->gain[i]=(float)fmin(3.,.20/sqrt(power/t.frames));
    bank->texture[i]=t;
    return 1;
}

static int cw_bank_worker(void *ptr)
{
    CwBankJob *job=ptr;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    static const unsigned direction[CW_SLOTS]={
        TS_FM_DIRECTION_PERC,TS_FM_DIRECTION_MELODIC,TS_FM_DIRECTION_PERC,TS_FM_DIRECTION_DRONE,
        TS_FM_DIRECTION_EXPERIMENTAL,TS_FM_DIRECTION_MELODIC,TS_FM_DIRECTION_PERC,
        TS_FM_DIRECTION_EXPERIMENTAL,TS_FM_DIRECTION_DRONE,TS_FM_DIRECTION_EXPERIMENTAL,
        TS_FM_DIRECTION_DRONE,TS_FM_DIRECTION_MELODIC
    };
    for(int i=0;i<CW_SLOTS;i++)if((job->make&(1u<<i)) && !SDL_AtomicGet(&job->cancel)){
        TsFmPatch patch;
        uint32_t seed=job->recipe.parent[i],vary=job->recipe.variation[i];
        ts_fm_patch_directed(&patch,seed,direction[i]);
        if(vary){
            TsFmPatch parent=patch;
            ts_fm_patch_vary(&parent,vary,.4f,&patch);
        }
        TsSample sample={0};char error[128];
        if(ts_fm_render_sample(&sample,&patch,1.25f,261.625565f,32000,vary?vary:seed,error,sizeof error))
            cw_bank_prepare(&job->bank,i,&sample,0,sample.frames,job->rate);
        ts_sample_free(&sample);
        SDL_AtomicAdd(&job->done,1);
    }
    SDL_AtomicSet(&job->finished,1);
    return 0;
}

static void cw_bank_discard(void)
{
    if(cw.job){
        SDL_AtomicSet(&cw.job->cancel,1);
        if(cw.job->thread)SDL_WaitThread(cw.job->thread,NULL);
        cw_bank_free(&cw.job->bank);free(cw.job);cw.job=NULL;
    }
}

static void cw_bank_publish(SDL_AudioDeviceID device,CwBankJob *job)
{
    TsCwBank retired={0};
    unsigned missing=0;
    if(device)SDL_LockAudioDevice(device);
    for(int i=0;i<CW_SLOTS;i++)if(job->replace&(1u<<i)){
        if(!job->bank.texture[i].data){
            missing++;
            if(!job->restore){
                job->recipe.parent[i]=cw.recipe.parent[i];
                job->recipe.variation[i]=cw.recipe.variation[i];
                job->recipe.reference[i]=cw.recipe.reference[i];
                job->recipe.cards=(job->recipe.cards&~(1u<<i))|(cw.recipe.cards&(1u<<i));
                continue;
            }
        }
        if(cw.sound.previous && cw.release.bank==&cw.fading &&
           cw.fading.texture[i].data==cw.materials.texture[i].data)
            cw.retired.texture[i]=cw.materials.texture[i];
        else retired.texture[i]=cw.materials.texture[i];
        cw.materials.texture[i]=job->bank.texture[i];
        cw.materials.gain[i]=job->bank.gain[i];
        job->bank.texture[i]=(TsCwTexture){0};
    }
    cw.recipe=job->recipe;
    cw.sound.bank=cw.recipe.source==CW_NATIVE?NULL:&cw.materials;
    for(int i=0;i<CW_PIECES;i++){
        TsCwVoice *v=cw.sound.voice+i;
        v->from=v->last_sample;v->blend=1;
    }
    if(device)SDL_UnlockAudioDevice(device);
    cw_bank_free(&retired);
    if(job->automatic && !missing){cw.dirty=1;return;}
    cw_note(missing?"SOME SOURCES MISSING OR SILENT / EXISTING SOUND OR PLATE KEPT":
        cw.recipe.source==CW_NATIVE?"PLATE / AUTO FM":"BANK READY / PLAY OR PRESS P");
}

static void cw_bank_level(SDL_AudioDeviceID device);
static void cw_bank_finish(SDL_AudioDeviceID device)
{
    CwBankJob *job=cw.job;
    if(!job || !SDL_AtomicGet(&job->finished))return;
    SDL_WaitThread(job->thread,NULL);job->thread=NULL;
    if(!SDL_AtomicGet(&job->cancel) && job->rate==cw.sound.program.rate)cw_bank_publish(device,job);
    cw_bank_discard();
    if(cw.level_pending)cw_bank_level(device);
}

static const TsBankSlot *cw_find_tile(const TsInstrument *bank,uint64_t ref)
{
    if(!bank)return NULL;
    if(cw_pages)return ts_sample_pages_find_tile(cw_pages,bank,ref,NULL);
    for(int j=0;j<TS_BANK_SLOT_COUNT;j++)
        if(bank->bank[j].occupied && bank->bank[j].tile_id==ref)return &bank->bank[j];
    return NULL;
}

static void cw_bank_request(SDL_AudioDeviceID device,TsCwBankRecipe recipe,unsigned mask,
                           const TsInstrument *bank,int restore)
{
    if(cw.job){cw_note("BANK IS RENDERING");return;}
    CwBankJob *job=calloc(1,sizeof(*job));
    if(!job){cw_note("NOT ENOUGH MEMORY / ORIGINAL BANK KEPT");return;}
    job->rate=cw.sound.program.rate;job->recipe=recipe;job->restore=restore;
    for(int i=0;i<CW_SLOTS;i++)if(mask&(1u<<i)){
        uint64_t ref=recipe.reference[i];
        if(!ref && !recipe.parent[i])continue;
        job->replace|=1u<<i;
        if(!ref)job->make|=1u<<i;
        else if(recipe.cards&(1u<<i)){
            TsMosaicEvent *e=cw.ui->mosaic?ts_mosaic_find(cw.ui->mosaic,ref):NULL;
            if(e && e->source && !e->source->input_first && !e->source->pattern && !e->source->video_path[0])
                cw_bank_prepare(&job->bank,i,&e->source->sample,e->first,e->last,job->rate);
        }else{
            const TsBankSlot *slot=cw_find_tile(bank,ref);
            if(slot)cw_bank_prepare(&job->bank,i,&slot->sample,0,slot->sample.frames,job->rate);
        }
    }
    if(!job->make){
        cw_bank_publish(device,job);cw_bank_free(&job->bank);free(job);return;
    }
    cw.job=job;job->thread=SDL_CreateThread(cw_bank_worker,"cw-materials",job);
    if(!job->thread){cw_bank_discard();cw_note("COULD NOT START BANK WORKER");return;}
    cw_note("CREATING MATERIALS / CURRENT SOUND STAYS LIVE");
}

/* A manual render always finishes. If rooms change faster than rendering,
   discard a stale automatic result and keep only the latest request. */
static void cw_bank_level(SDL_AudioDeviceID device)
{
    cw.level_pending=0;
    if(cw.job && cw.job->automatic)SDL_AtomicSet(&cw.job->cancel,1);
    if(!cw.per_level || (cw.links.automatic&(1u<<CW_DEAL_SOUNDS)))return;
    if(cw.job){cw.level_pending=1;return;}
    TsCwBankRecipe r=cw.recipe;
    unsigned mask=0;
    if(!r.seed)r.seed=(uint32_t)fm_session_seed_root()|1u;
    for(int i=0;i<CW_SLOTS;i++){
        unsigned bit=1u<<i;
        /* Keep hand-chosen tile and card assignments even when unlocked. */
        if(r.reference[i] || (r.locked&bit))continue;
        if(cw.per_level==CW_LEVEL_NEW || !r.parent[i]){
            r.parent[i]=cw_random_sound(&r.seed);
            r.variation[i]=0;
        }else r.variation[i]=cw_random_sound(&r.seed);
        mask|=bit;
    }
    if(!mask)return;
    r.source=CW_GENERATE;
    for(int i=0;i<CW_SLOTS;i++)if(r.reference[i])r.source=CW_LIBRARY;
    cw_bank_request(device,r,mask,cw_library,0);
    if(cw.job)cw.job->automatic=1;
}

/* A keep publishes only a new tile or EVENT ONCE. It never steals the
   selected editor, replaces locked audio, or moves the playhead. */
static int cw_keep(SDL_AudioDeviceID device,TsUiState *ui,int i,int card)
{
    TsCwTexture tex=cw.materials.texture[i];
    if(!tex.frames)return 0;
    TsSample sample={.data=tex.data,.frames=tex.frames,.sample_rate=cw.sound.program.rate,.channels=1};
    snprintf(sample.name,sizeof sample.name,"CW %s",ts_cw_material[i]);
    char error[160]={0};
    if(card){
        TsMosaic *m=ui->mosaic;
        if(!m || ui->mosaic_editing || ui->mosaic_recording || !mosaic_record_has_space(m))return 0;
        TsMosaicSource *source=ts_mosaic_source(m,&sample,error,sizeof error);
        if(!source)return 0;
        if(device)SDL_LockAudioDevice(device);
        ts_mosaic_checkpoint(m);
        TsMosaicEvent *e=ts_mosaic_add(m,source,m->time,ui->mosaic_xscroll);
        if(e)e->looping=0;
        if(device)SDL_UnlockAudioDevice(device);
        if(!e)return 0;
    }else{
        if(!cw_destination)return 0;
        TsInstrument *staged=malloc(sizeof(*staged));
        if(!staged)return 0;
        ts_instrument_init(staged);
        int page=0,slot=0,fresh=0;
        TsBankSlot *to=NULL;
        if(ts_instrument_import_sample(staged,&sample,0,0,0,TS_LOOP_FORWARD,error,sizeof error))
            to=mosaic_bank_destination(cw_pages,cw_destination,&page,&slot,&fresh,error,sizeof error);
        if(to){
            if(device)SDL_LockAudioDevice(device);
            if(fresh){*cw_pages->pages[page]=*staged;ts_instrument_init(staged);}
            else{
                *to=staged->bank[staged->selected_slot];
                memset(&staged->bank[staged->selected_slot],0,sizeof(*to));
            }
            if(device)SDL_UnlockAudioDevice(device);
            if(cw_pages)ui->sample_page_count=(int)ts_sample_pages_count(cw_pages);
        }
        ts_instrument_free(staged);free(staged);
        if(!to)return 0;
    }
    ui->project_modified=1;
    return 1;
}

static void cw_bank_action(int action,int dir,SDL_AudioDeviceID device,TsUiState *ui,const TsInstrument *bank)
{
    int i=cw.material;
    unsigned bit=1u<<i;
    TsCwBankRecipe r=cw.recipe;
    if(action==CW_PICK_MAT){cw.material=(i+CW_SLOTS+dir)%CW_SLOTS;return;}
    if(action==CW_LEVEL_BANK){
        cw.per_level=(cw.per_level+CW_LEVEL_MODES+dir)%CW_LEVEL_MODES;
        if(!cw.track.id)ui->config.counterweight_per_level=cw.per_level;
        cw_bank_level(device);
        cw.dirty=1;
        return;
    }
    if(cw.job){cw_note("WAIT FOR THE CURRENT BANK");return;}
    if(action==CW_BANK_LOCK){cw.recipe.locked^=bit;return;}
    if(action==CW_KEEP || action==CW_KEEP_CARD || action==CW_POPULATE){
        int count=0,expected=0;
        for(int j=0;j<CW_SLOTS;j++)if((j==i || action==CW_POPULATE) && cw.materials.texture[j].frames){
            expected++;count+=cw_keep(device,ui,j,action==CW_KEEP_CARD);
        }
        char line[74];snprintf(line,sizeof line,"KEPT %d OF %d %s",count,expected,
            action==CW_KEEP_CARD?"MOSAIC CARDS":"SAMPLE TILES");
        cw_note(!expected?"NO MATERIAL TO KEEP":count==expected?line:
                !count?"NO FREE DESTINATION / FINISH ANY ACTIVE EDIT":line);
        return;
    }
    if(action==CW_SOURCE){
        if(r.source)r.source=CW_NATIVE;
        else{
            r.source=CW_GENERATE;
            for(int j=0;j<CW_SLOTS;j++)if(r.reference[j])r.source=CW_LIBRARY;
        }
        if(r.source && !r.seed){cw_note("ROLL A BANK OR PICK LIBRARY FIRST");return;}
        cw_bank_request(device,r,0,bank,0);return;
    }
    unsigned mask=(action==CW_ROLL || action==CW_EVOLVE || action==CW_FROM_LIBRARY)?
                  ((1u<<CW_SLOTS)-1)&~r.locked:bit&~r.locked;
    if(!mask){cw_note("MATERIAL LOCKED");return;}
    if(!r.seed)r.seed=(uint32_t)fm_session_seed_root()|1u;
    if(action==CW_REPLACE_TILE || action==CW_REPLACE_CARD || action==CW_FROM_LIBRARY){
        uint64_t ids[TS_BANK_SLOT_COUNT]={0};int n=0;
        if(action==CW_REPLACE_CARD){
            TsMosaicEvent *e=ui->mosaic?ts_mosaic_find(ui->mosaic,ui->mosaic_selected):NULL;
            if(e && e->source && !e->source->input_first && !e->source->pattern && !e->source->video_path[0])ids[n++]=e->id;
        }else if(bank)for(int j=0;j<TS_BANK_SLOT_COUNT;j++){
            const TsBankSlot *s=&bank->bank[j];
            if((action==CW_FROM_LIBRARY || j==bank->selected_slot) && s->occupied && s->sample.data)
                ids[n++]=s->tile_id;
        }
        if(!n){cw_note(action==CW_REPLACE_CARD?"SELECT A MOSAIC AUDIO CARD FIRST":"SELECT A SAMPLE TILE FIRST");return;}
        for(int j=0;j<CW_SLOTS;j++)if(mask&(1u<<j)){
            r.parent[j]=r.variation[j]=0;r.reference[j]=ids[cw_random_sound(&r.seed)%n];
            if(action==CW_REPLACE_CARD)r.cards|=1u<<j;else r.cards&=~(1u<<j);
        }
        r.source=CW_LIBRARY;
    }else{
        for(int j=0;j<CW_SLOTS;j++)if(mask&(1u<<j)){
            if(action==CW_ROLL || action==CW_NEW_PARENT){
                r.parent[j]=cw_random_sound(&r.seed);r.variation[j]=0;
                r.reference[j]=0;r.cards&=~(1u<<j);
            }else if(r.parent[j])r.variation[j]=cw_random_sound(&r.seed);
            else mask&=~(1u<<j);
        }
        if(!mask){cw_note("VARY NEEDS AN UNLOCKED GENERATED PARENT");return;}
        r.source=CW_GENERATE;
    }
    cw_bank_request(device,r,mask,bank,0);
}
