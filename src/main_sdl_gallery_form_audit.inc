/* Opt-in application smoke test with only synthesized audio. Setup is done
   before starting the output device. Both takes share a timeline and ending. */
static int gallery_form_audit(TsMosaicGallery *g,unsigned seed)
{
    char error[160]={0};
    float tone[8000];
    if(!g || g->count!=1 || ts_mosaic_end(g->root)>0)return 0;
    for(int c=0;c<3;c++){
        if(c && !ts_gallery_add(g,error,sizeof error))return 0;
        TsMosaic *m=g->canvas[c].scene;
        for(int j=0;j<3;j++){
            int hz=(110+55*c)*(j+1);
            for(int k=0;k<8000;k++)tone[k]=.07f*sinf((float)(2*M_PI*hz*k/8000));
            TsSample sample={.data=tone,.sample_rate=8000,.channels=1,.frames=8000};
            TsMosaicSource *src=ts_mosaic_source(m,&sample,error,sizeof error);
            TsMosaicEvent *ev=src?ts_mosaic_add(m,src,0,j*60):NULL;
            if(!ev)return 0;
            ev->looping=1;ev->duration=1.25;
        }
    }
    TsGallerySequence *s=&g->sequence;
    ts_gallery_sequence_default(s,1);s->length=4;s->last=3;
    ts_gallery_form_default(&s->form);
    s->form.seed=seed;s->form.min_chance=100;s->form.max_cards=3;
    for(int i=0;i<4;i++){
        s->step[i].canvas_id=g->canvas[i<2?i:2].id;
        s->step[i].fade_seconds=.125;
        s->step[i].role=i<2?TS_FORM_MEMORY:i==2?TS_FORM_RETURN:TS_FORM_PIN;
    }
    TsGallerySequence take;
    if(!ts_gallery_form_plan(g,s,&take,error,sizeof error) ||
       !ts_gallery_shuffle_preview(g,&take,error,sizeof error) ||
       !ts_gallery_set_keep(g,"Form audit",error,sizeof error)){
        fprintf(stderr,"Gallery form failed: %s\n",error);return 0;
    }
    printf("Gallery form seed %u / returned %d / duration %.3f s / set bytes %zu\n",
        seed,take.step[2].returned,ts_gallery_duration(g,s),sizeof(TsGallerySet));
    return 1;
}
