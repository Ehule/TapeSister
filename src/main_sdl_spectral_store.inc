/* One machine-local bank, with explicit saves. Read into a staging bank so
   broken or partial files cannot disturb a running performance. */
static int sp_save_bank(FILE *f)
{
    if(fprintf(f,"SP2 %d %d %d %u\n",sp.bank.selected,sp.bank.length,sp.bank.overlay,sp.bank.random)<0)return 0;
    for(int i=0;i<TS_SP_PADS;i++){
        const SpPad *pad=&sp.bank.pad[i];
        const TsSpectralRecipe *p=&pad->p;
        const TsSpectralPhoto *fr=pad->frozen.width?&pad->frozen:i==sp.bank.selected?sp_input(pad):NULL;
        int w=fr?fr->width:0,h=fr?fr->height:0;
        if(fprintf(f,"%u %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",p->seed,p->mask,
           p->root,p->scale,p->blend,p->fm,p->mix,p->projector,p->volume,p->seconds,p->automatic,
           p->drone,p->detail,pad->locked,w,h)<0)return 0;
        if(fr && fwrite(fr->rgb,4,w*h,f)!=(size_t)(w*h))return 0;
    }
    return 1;
}
static int sp_load_bank(FILE *f,SpBank *b)
{
    char version[4];
    if(fscanf(f,"%3s",version)!=1)return 0;
    if(!strcmp(version,"SP1")){
        /* Earlier single-instrument presets used the moving voice algorithm. */
        *b=sp.bank;b->selected=0;
        SpPad *pad=&b->pad[0];
        TsSpectralRecipe *p=&pad->p;
        int image=0;
        p->drone=0;p->detail=2;
        if(fscanf(f,"%10u %4u %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d",&p->seed,&p->mask,&p->root,
          &p->scale,&p->blend,&p->fm,&p->mix,&p->projector,&p->volume,&p->seconds,&p->automatic,&image)!=12 ||
          fgetc(f)!='\n' || !ts_spectral_valid(p) || (unsigned)image>1)return 0;
        pad->locked=0;pad->frozen.width=image*48;pad->frozen.height=image*24;
        for(int i=0;i<image*TS_SP_N;i++){
            int x=fgetc(f);if(x==EOF)return 0;
            pad->frozen.rgb[i]=0xff000000u+x*0x10101u;
        }
    }else{
        if(strcmp(version,"SP2") || fscanf(f,"%3d %3d %3d %10u",&b->selected,&b->length,&b->overlay,&b->random)!=4 ||
           (unsigned)b->selected>=TS_SP_PADS || (unsigned)b->overlay>100 || b->length<1 || b->length>32)return 0;
        for(int i=0;i<TS_SP_PADS;i++){
            SpPad *pad=&b->pad[i];TsSpectralRecipe *p=&pad->p;
            int w,h;
            if(fscanf(f,"%10u %4u %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d %3d",
               &p->seed,&p->mask,&p->root,&p->scale,&p->blend,&p->fm,&p->mix,&p->projector,
               &p->volume,&p->seconds,&p->automatic,&p->drone,&p->detail,&pad->locked,&w,&h)!=16 ||
               fgetc(f)!='\n' || !ts_spectral_valid(p) || (unsigned)pad->locked>1 ||
               !((w==0 && h==0) || (w==48 && h==24) || (w==384 && h==216)))return 0;
            pad->frozen.width=w;pad->frozen.height=h;
            if(fread(pad->frozen.rgb,4,w*h,f)!=(size_t)(w*h))return 0;
        }
    }
    return fgetc(f)==EOF && !ferror(f);
}
static void sp_preset(int save,SDL_AudioDeviceID device,AudioState *a)
{
    char path[TS_RUNTIME_PATH_MAX+40],tmp[TS_RUNTIME_PATH_MAX+60],why[128];
    int len=snprintf(path,sizeof path,"%s.spectral",config_file_path());
    if(len<=0 || (size_t)len>=sizeof path)return;
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    int ok=0;
    FILE *f=fopen(save?tmp:path,save?"wb":"rb");
    if(f && save){
        ok=sp_save_bank(f);
        if(fclose(f))ok=0;
        if(ok)ok=finish_atomic_file(tmp,path,why,sizeof why);
        if(!ok)remove(tmp);
    }else if(f){
        SpBank *staged=calloc(1,sizeof *staged);
        ok=staged && sp_load_bank(f,staged);
        fclose(f);
        if(ok){
            sp.run=0;sp_publish(device,a,0);
            sp.bank=*staged;sp_prepare(SP_ALL);
        }
        free(staged);
    }
    snprintf(sp.notice,sizeof sp.notice,"%s",save?(ok?"BANK SAVED / CURRENT PHOTO INCLUDED":"SAVE FAILED"):
        ok?"BANK RECALLED / PLAY A PAD":"NO VALID SAVED BANK");
}

/* Render the selected recipe against a fixed frame, including a short
   preroll and wrap crossfade. No changes to Current or playing sources. */
static int sp_to_sample(SDL_AudioDeviceID device,TsUiState *ui,TsInstrument *bank,TsSamplePages *pages)
{
    if(!bank || !pages || !pages->active_live || ui->external_record_bank || ui->mosaic_editing ||
       ui->quick_capture_active || ui->mosaic_recording){
        snprintf(sp.notice,sizeof sp.notice,"RETURN TO SAMPLE BANK / FINISH RECORDING");return 0;
    }
    TsSpectral s={0};
    ts_spectral_attach(&s,&sp_current()->p,&sp.field[sp.bank.selected]);
    ts_spectral_run(&s,1);
    const int rate=48000,fade=rate/10;
    TsSample sample={.frames=(size_t)sp.bank.length*rate,.sample_rate=rate,.channels=2};
    snprintf(sample.name,sizeof sample.name,"SPEC %02d %08X",sp.bank.selected+1,s.recipe.seed);
    sample.data=malloc(sample.frames*2*sizeof(float));
    TsInstrument *stage=malloc(sizeof *stage);
    if(!sample.data || !stage){
        free(sample.data);free(stage);snprintf(sp.notice,sizeof sp.notice,"NOT ENOUGH MEMORY");return 0;
    }
    ts_instrument_init(stage);
    float l,r;
    for(int j=0;j<rate/3;j++)ts_spectral_sample(&s,rate,&l,&r);
    for(size_t i=0;i<sample.frames+(size_t)fade;i++){
        ts_spectral_sample(&s,rate,&l,&r);
        size_t j=i%sample.frames;
        float amount=i<sample.frames?0:(float)j/fade;
        if(i<sample.frames){sample.data[2*j]=tanhf(l);sample.data[2*j+1]=tanhf(r);}
        else{
            sample.data[2*j]=amount*sample.data[2*j]+(1-amount)*tanhf(l);
            sample.data[2*j+1]=amount*sample.data[2*j+1]+(1-amount)*tanhf(r);
        }
    }
    char why[160]="NO EMPTY TILE";
    int page=0,slot=0,fresh=0;
    int ok=ts_instrument_import_sample(stage,&sample,1,0,sample.frames,TS_LOOP_FORWARD,why,sizeof why);
    ts_sample_free(&sample);
    TsBankSlot *dest=ok?mosaic_bank_destination(pages,bank,&page,&slot,&fresh,why,sizeof why):NULL;
    if(dest){
        TsBankSlot *src=&stage->bank[stage->selected_slot];
        src->relation=TS_FAMILY_CAPTURED;src->parent_slot=-1;
        if(device)SDL_LockAudioDevice(device);
        if(fresh){*pages->pages[page]=*stage;ts_instrument_init(stage);}
        else {*dest=*src;memset(src,0,sizeof *src);}
        if(device)SDL_UnlockAudioDevice(device);
        ui->sample_page_count=(int)ts_sample_pages_count(pages);
        ui->captured_tile_page=page;ui->captured_tile_slot=slot;
        ui->captured_tile_until_ms=SDL_GetTicks()+8000u;
        snprintf(sp.notice,sizeof sp.notice,"PAD %02d TO SAMPLE %02d / TILE %02d",sp.bank.selected+1,page+1,slot+1);
        snprintf(ui->status,sizeof ui->status,"%s",sp.notice);
    }else snprintf(sp.notice,sizeof sp.notice,"SAMPLE FAILED / %.42s",why);
    ts_instrument_free(stage);free(stage);
    return dest!=NULL;
}
