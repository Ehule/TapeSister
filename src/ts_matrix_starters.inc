/* Small, fully editable graphs. Keep the first three cards in audio
   order and the Modulator last. No device, performance or sample references. */
static const char *const starter_names[]={"Snowstorm Choir","Three Five Seven","Iron Garden","Afterimage"};
static const char *const starter_notes[]={
    "Partial Choir / Chord Grain / Beauty",
    "Wavesets / Chord Grain / SunVox Echo",
    "Tile Scan / Beast / Beauty",
    "Send a key to Modulator / KEEP ALL to play the chord"
};
enum { TS_STARTER_COUNT=sizeof starter_names/sizeof *starter_names };
static int starter_map(TsMatrixControls *c,int lane,int slot,unsigned field,float low,float high,const char *name)
{
    TsModControls *m=&c->effect[3].modulation;
    TsMatrixEffectControls *to=c->effect+slot;
    TsModMap *map=m->map+m->map_count++;
    *map=(TsModMap){.target=to->id,.type=to->type,.field=field,.lane=lane,.enabled=1,.low=low,.high=high};
    snprintf(m->lane[lane].name,sizeof m->lane[lane].name,"%s",name);
    return ts_mod_bind(to,map);
}
static int starter_build(TsMatrixControls *c,int index)
{
    static const int types[TS_STARTER_COUNT][3]={
        {TS_MATRIX_FX_PARTIALS,TS_MATRIX_FX_CHORD_GRAIN,TS_MATRIX_FX_BEAUTY},
        {TS_MATRIX_FX_WAVESET,TS_MATRIX_FX_CHORD_GRAIN,TS_MATRIX_FX_SUNVOX},
        {TS_MATRIX_FX_TILE_SCAN,TS_MATRIX_FX_BEAST,TS_MATRIX_FX_BEAUTY},
        {TS_MATRIX_FX_PARTIALS,TS_MATRIX_FX_DISPERSION,TS_MATRIX_FX_BEAUTY}
    };
    if((unsigned)index>=TS_STARTER_COUNT)return 0;
    ts_matrix_default(c);c->enabled=1;
    for(int i=0;i<TS_MATRIX_ROWS;i++)c->row[i]=(TsSourceRoute){.matrix_enabled=1};
    for(int i=0;i<4;i++)if(ts_matrix_port_add(c,i==3?TS_MATRIX_FX_MODULATOR:types[index][i])!=i)return 0;
    TsMatrixEffectControls *v=c->effect;
    TsModControls *m=&v[3].modulation;
    for(int j=0;j<4;j++){
        m->lane[j].seconds=7+4*j;m->lane[j].frequency=1/m->lane[j].seconds;
    }
    if(!index){
        v[0].mix=.97f;v[0].a=1.f/3;v[0].b=.68f;
        v[1].mix=.51f;v[1].c=.5f;
        v[2].mix=.49f;v[2].b=.77f;
        if(!starter_map(c,0,0,TS_MOD_C,.1f,.94f,"WIDTH") ||
           !starter_map(c,1,1,TS_MOD_B,.38f,.84f,"CLOUD") ||
           !starter_map(c,2,1,TS_MOD_A,.04f,.8f,"PAST") ||
           !starter_map(c,3,2,TS_MOD_C,.8f,.16f,"AIR"))return 0;
    }else if(index==1){
        v[0].mix=.6f;v[0].a=.13f;v[0].b=.17f;
        v[1].mix=.42f;v[1].c=.25f;v[2].gain_db=-3;
        int at=0;
        while(at<ts_sunvox_factory_count() && (strcmp(ts_sunvox_factory_category(at),"Standard effects") ||
              strcmp(ts_sunvox_factory_name(at),"Echo")))at++;
        if(!ts_sunvox_select(&v[2].sunvox,at))return 0;
        /* The SDK publishes its control descriptors when the first instance
           is constructed. Resolve Wet here, outside audio exclusion. */
        if(!ts_sunvox_parameter_count(&v[2].sunvox)){
            TsSunVoxEngine *probe=ts_sunvox_new(&v[2].sunvox,48000);
            if(!probe)return 0;
            ts_sunvox_free(probe);
        }
        TsSunVoxParameter wet;
        if(!ts_sunvox_parameter(&v[2].sunvox,1,&wet) || strcmp(wet.name,"Wet"))return 0;
        for(unsigned j=0;j<3;j++)
            if(!ts_mod_rhythm(m->lane+j,TS_RHYTHM_EUCLID,3+2*j,3+2*j,0,100))return 0;
        if(!starter_map(c,0,0,TS_MOD_GAIN,.5f,.1f,"DUCK") ||
           !starter_map(c,1,1,TS_MOD_B,.19f,.88f,"GRAINS") ||
           !starter_map(c,2,2,TS_MOD_SUNVOX+1,.04f,.53f,"ECHO WET") ||
           !starter_map(c,3,0,TS_MOD_C,.04f,.69f,"REPEATS"))return 0;
    }else if(index==2){
        v[0].mix=.89f;v[0].c=.67f;
        v[1].mix=.56f;v[1].c=.46f;
        v[2].mix=.54f;v[2].b=.73f;
        if(!starter_map(c,0,0,TS_MOD_A,0,1,"SCAN") ||
           !starter_map(c,1,1,TS_MOD_A,.21f,.55f,"READ") ||
           !starter_map(c,2,1,TS_MOD_B,.28f,.65f,"WRITE") ||
           !starter_map(c,3,2,TS_MOD_A,.32f,.53f,"BLOOM"))return 0;
    }else{
        static const char *const band[]={"LOW","BODY","EDGE","AIR"};
        static const float rise[]={.48f,.32f,.21f,.12f};
        static const float fall[]={.61f,.52f,.39f,.31f};
        static const char *const title[]={"BREATH","METAL","DUSK","HALO"};
        static const float tone[][4]={{.16f,.31f,.11f,.41f},{.08f,.22f,.52f,.62f},
                                      {.71f,.46f,.12f,.02f},{.36f,.44f,.58f,.42f}};
        v[0].mix=1;v[0].a=1.f/3;v[0].b=.25f;v[0].c=.73f;
        v[0].tuning.custom=1;
        v[1].mix=.42f;v[2].mix=.39f;v[2].b=.61f;
        m->surface.stored=15;
        for(int i=0;i<4;i++){
            m->lane[i].band=i+1;m->lane[i].response=1;
            m->lane[i].attack=rise[i];m->lane[i].release=fall[i];
            strcpy(m->surface.title[i],title[i]);
            memcpy(m->surface.corner[i],tone[i],sizeof(tone[i]));
            if(!starter_map(c,i,0,TS_MOD_PAIR+i,0,1,band[i]))return 0;
        }
    }
    return ts_matrix_connect(c,TS_MATRIX_EFFECT_BASE,TS_MATRIX_EFFECT_BASE+1,1000)==1 &&
        ts_matrix_connect(c,TS_MATRIX_EFFECT_BASE+1,TS_MATRIX_EFFECT_BASE+2,1000)==1 &&
        ts_matrix_valid(c);
}
