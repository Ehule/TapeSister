#include "game_session.inc"

/* Snapshot the active remix. A .cwscore retains its original reference semantics. */
static int cw_export_session(char *path,size_t capacity)
{
    CwScore *s=&cw.score;
    if(cw.job || s->recording || !s->duration || !s->count || cw.writer){
        cw_note("FINISH A SCORE AND BANK BEFORE EXPORT");return 0;
    }
    char error[120]={0};
    if(capacity<32 || !ts_capture_archive_unique_path(capture_archive_directory(),
        "COUNTERWEIGHT-SESSION",path,capacity-12,error,sizeof error)){
        cw_note("CANNOT CREATE SESSION IN CAPTURES");return 0;
    }
    char *suffix=strrchr(path,'.');
    if(!suffix)return 0;
    strcpy(suffix,".cwsession");
    FILE *f=fopen(path,"wbx");
    if(!f){cw_note("CANNOT CREATE SESSION / TRY AGAIN");return 0;}
    TsCwPatch p;ts_cw_patch_default(&p);
    p.bank=cw.recipe;
    /* Project IDs have no meaning on another machine. */
    memset(p.bank.reference,0,sizeof p.bank.reference);
    p.bank.cards=0;
    p.root=cw.game.root;p.scale=cw.game.scale;p.octave=cw.game.octave;
    p.tone=cw.game.tone;p.bpm=cw.game.bpm;p.quiet=cw.game.quiet_robot;
    p.level=lroundf(cw.game.level*100);p.resonance=lroundf(cw.game.resonance*100);
    unsigned char header[12]="CWPACK\1";
    cw_put(header+8,cw.sound.program.rate,4);
    int ok=fwrite(header,1,12,f)==12;
    for(int i=0;ok && i<CW_SLOTS;i++){
        TsCwTexture t=cw.materials.texture[i];
        float gain=cw.materials.gain[i];
        ok=game_clip(f,&t.data,&t.frames,&gain,cw.sound.program.rate,1);
    }
    unsigned char score[16]="CWSCORE\2";
    cw_put(score+8,s->count,4);cw_put(score+12,s->duration,4);
    ok=ok && fwrite(score,1,16,f)==16 && ts_cw_patch_write(f,"Bank",&p) &&
        fwrite(s->cue,CW_CUE_SIZE,s->count,f)==s->count;
    if(fclose(f))ok=0;
    if(!ok)remove(path);
    cw_note(ok?"SESSION IN CAPTURES / DROP ON COUNTERWEIGHT":"SESSION EXPORT FAILED");
    return ok;
}

static int cw_import_session(const char *path,SDL_AudioDeviceID device,AudioState *a)
{
    if(cw.job || cw.writer || cw.score.recording || cw.score.home || cw.score.unsaved){
        cw_note("FINISH RECORDING, REPLAY OR BANK BEFORE IMPORT");return 0;
    }
    FILE *f=fopen(path,"rb");
    unsigned char header[12];
    CwBankJob job={0};
    CwScore temp={0};
    TsCwPatch p={0};
    int ok=f && fread(header,1,12,f)==12 && !memcmp(header,"CWPACK\1",8);
    unsigned rate=ok?(unsigned)cw_get(header+8,4):0;
    ok=ok && rate>=8000 && rate<=384000;
    for(int i=0;ok && i<CW_SLOTS;i++){
        TsCwTexture *t=job.bank.texture+i;
        ok=game_clip(f,&t->data,&t->frames,job.bank.gain+i,rate,0);
        if(ok && t->frames && rate!=cw.sound.program.rate){
            TsSample sample={.channels=1,.data=t->data,.frames=t->frames,.sample_rate=rate};
            TsCwTexture next={0};
            ok=ts_cw_texture(&next,&sample,0,t->frames,cw.sound.program.rate);
            free(t->data);*t=next;
        }
    }
    ok=ok && cw_score_stream(f,path,&temp,&p) && temp.has_bank;
    if(f)fclose(f);
    for(int i=0;ok && i<CW_SLOTS;i++)if(p.bank.reference[i])ok=0;
    if(!ok){
        free(temp.cue);cw_bank_free(&job.bank);
        cw_note("INVALID OR INCOMPLETE SESSION");return 0;
    }
    free(cw.score.cue);cw.score=temp;
    job.replace=(1u<<CW_SLOTS)-1;job.restore=1;job.recipe=p.bank;
    cw_bank_publish(device,&job);
    cw.game.root=p.root;cw.game.scale=p.scale;cw.game.octave=p.octave;
    cw.game.tone=p.tone;cw.game.bpm=p.bpm;cw.game.quiet_robot=p.quiet;
    cw.game.level=.01f*p.level;cw.game.resonance=.01f*p.resonance;
    cw_publish(device,a,NULL);
    cw.panel=3;cw.help=0;cw_note("SESSION LOADED / REPLAY OR KEEP MATERIALS");
    return 1;
}
