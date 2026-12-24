/* Position follows the rendered programme rather than each section's source time. */
static void test_score_transport(void)
{
    TsMosaicGallery *g=sequence_fixture();
    char e[160];double at,duration;int playing;
    g->sequence.loop=0;
    assert(ts_gallery_transport(g,&at,&duration,&playing) && playing);
    assert(at==0 && fabs(duration-1.9)<1e-8);
    render(g,910);
    assert(ts_gallery_transport(g,&at,&duration,&playing));
    assert(g->active==1 && fabs(at-.91)<1e-7);
    ts_gallery_sequence_pause(g,1);render(g,33);
    assert(ts_gallery_transport(g,&at,&duration,&playing) && !playing && fabs(at-.91)<1e-7);
    ts_gallery_sequence_pause(g,0);render(g,1000);
    assert(ts_gallery_transport(g,&at,&duration,&playing) && !playing && fabs(at-1.9)<1e-7);
    ts_gallery_sequence_stop(g);
    assert(ts_gallery_transport(g,&at,&duration,&playing) && at==0 && !playing);
    g->sequence.step[0].repeats=2;
    g->canvas[0].scene->speed=2;
    assert(ts_gallery_sequence_play(g,1,e,sizeof(e)));
    assert(ts_gallery_transport(g,&at,&duration,&playing));
    assert(fabs(at-.8)<1e-7 && fabs(duration-1.8)<1e-7);
    ts_gallery_sequence_stop(g);
    g->sequence.loop=1;
    assert(ts_gallery_sequence_play(g,0,e,sizeof(e)));
    render(g,425);
    assert(ts_gallery_transport(g,&at,&duration,&playing) && duration==0);
    assert(g->player.visit==2 && fabs(at-.425)<.002);
    free_gallery(g);
}
