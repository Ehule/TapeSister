/* Selected stereo passage, with loud material outside the selection. */
static void behavior_test(TsModControls *m)
{
    TsSample *s=&bank.current;
    ts_sample_free(s);
    s->frames=105600;s->channels=2;s->sample_rate=48000;
    s->data=calloc(s->frames*2,sizeof(float));assert(s->data);
    for(int i=0;i<105600;i++){
        int j=i-4800;
        if(j<0 || j>=96000)s->data[2*i]=.99f;
        else if(j>=9600 && j<14400)s->data[2*i]=.8f;
        else if(j>=24000 && j<28800)s->data[2*i+1]=.4f;
        else if(j>=67200 && j<72000)s->data[2*i]=.6f;
    }
    uint64_t original=ts_sample_hash(s);
    bank.has_selection=1;bank.selection_first=4800;bank.selection_last=100800;
    assert(!behavior_read(&behavior.source,s,0,10));
    TsModLane before=m->lane[0];
    ts_note_bank_init(&audio.notes);
    click(700,540);assert(behavior_open && !m->map_count);
    TsModLane *levels=&behavior.lane[1],*hits=&behavior.lane[0],*pan=&behavior.lane[2];
    assert(levels->seconds==2 && ts_mod_value(levels,0)==0 && ts_mod_value(levels,1)==0);
    assert(ts_mod_value(hits,.10)>.99f && fabsf(ts_mod_value(hits,.25)-.5f)<.01f);
    assert(ts_mod_value(hits,.5)<.01f && ts_mod_value(hits,.70)>.74f);
    assert(ts_mod_value(levels,.12)>.99f && fabsf(ts_mod_value(levels,.27)-.5f)<.01f);
    assert(ts_mod_value(pan,.12)<.01f && ts_mod_value(pan,.27)>.99f && ts_mod_value(pan,.5)==.5f);
    for(int k=0;k<3;k++){
        click(320,180+k*96);assert(ts_note_bank_count(&audio.notes)==1);
        assert(behavior_tone.frames==16000);
        click(950,92);assert(!ts_note_bank_count(&audio.notes));
    }
    drag(452,440,648,440);assert(levels->seconds==1.5f);
    click(790,480);assert(fabsf(ts_mod_value(levels,1)-.5f)<.01f);
    click(930,480);assert(ts_mod_value(levels,0)==1);
    click(1150,480);assert(levels->seconds==2 && ts_mod_value(levels,0)==0);
    drag(650,160,250,500);assert(behavior_open && !m->map_count);
    if(SDL_getenv("TS_BEHAVIOR_SHOT"))shot(SDL_getenv("TS_BEHAVIOR_SHOT"));
    key(SDLK_ESCAPE,0);assert(!behavior_open && !m->map_count && !memcmp(&before,&m->lane[0],sizeof before));
    click(700,540);
    BehaviorTargets targets;
    behavior_targets(m,&targets);
    int gain=-1;
    for(int i=0;i<targets.count;i++)if(targets.map[i].field==TS_MOD_GAIN)gain=i;
    assert(gain>=0 && gain<8);
    int x=320+gain%4*236,y=600+gain/4*44;
    drag(550,250,x,y);
    assert(!behavior_open && m->map_count==1 && m->map[0].field==TS_MOD_GAIN);
    assert(!memcmp(&m->lane[0],levels,sizeof *levels) && ts_matrix_valid(&matrix_window.controls));
    assert(ui.config.matrix.effect[0].modulation.map_count==1);
    key(SDLK_z,KMOD_CTRL);assert(!m->map_count && !memcmp(&before,&m->lane[0],sizeof before));
    key(SDLK_y,KMOD_CTRL);assert(m->map_count==1);
    click(700,540);drag(550,160,320,600);
    assert(m->map_count==1 && !memcmp(&m->lane[0],hits,sizeof *hits));
    click(1180,612);assert(!m->map[0].enabled);click(1180,612);
    assert(m->map[0].enabled && ts_sample_hash(s)==original && bank.selection_first==4800 && bank.selection_last==100800);
    printf("Behavior controller / workspace %zu bytes, preview %zu bytes max\n",sizeof behavior,(size_t)60*8000*8);
}
