/* Mosaic deals are local to this window. Only prepared textures, stable
   scene IDs and the sorted group table reach the audio callback. */

static void cw_shuffle(int *v,int n)
{
    if(!cw.links.random)cw.links.random=(uint32_t)fm_session_seed_root();
    while(n>1){
        int j=cw_random_sound(&cw.links.random)%n;
        int t=v[--n];v[n]=v[j];v[j]=t;
    }
}

static int cw_pool(int mode,int *slots)
{
    TsMosaic *m=cw.ui->mosaic;
    if(!m)return 0;
    int n=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;i++){
        const TsMosaicEvent *e=m->events+i;
        if(!e->id || !e->source || e->source->video_path[0])continue;
        if((cw.links.selected&(1u<<mode)) && !mosaic_chosen(cw.ui,i))continue;
        if(mode==CW_DEAL_SOUNDS && (e->source->pattern || !e->source->sample.data ||
           e->first>=e->last || e->last>e->source->sample.frames))continue;
        if(slots)slots[n]=i;
        n++;
    }
    return n;
}

static void cw_deal_sounds(SDL_AudioDeviceID device,int *slots,int n)
{
    if(cw.job){
        cw.links.pending=cw.links.automatic&(1u<<CW_DEAL_SOUNDS);
        cw_note(cw.links.pending?"AUTO LINKS WAITING FOR BANK":"WAIT FOR THE CURRENT BANK");
        return;
    }
    CwBankJob job={.recipe=cw.recipe,.rate=cw.sound.program.rate};
    int next=0;
    /* Count sounds on locked materials as already drawn for the first pass. */
    for(int i=0;i<CW_SLOTS;i++)if(job.recipe.locked&job.recipe.cards&(1u<<i)){
        for(int k=next;k<n;k++)if(cw.ui->mosaic->events[slots[k]].id==job.recipe.reference[i]){
            int slot=slots[k];slots[k]=slots[next];slots[next++]=slot;break;
        }
    }
    for(int i=0;i<CW_SLOTS;i++){
        unsigned bit=1u<<i;
        if(job.recipe.locked&bit)continue;
        /* Use each playable trim once before recycling a small pool. Remove
           silent cards from this deal so a bad trim never replaces a voice. */
        while(n){
            if(next==n)next=0;
            const TsMosaicEvent *e=cw.ui->mosaic->events+slots[next];
            if(!cw_bank_prepare(&job.bank,i,&e->source->sample,e->first,e->last,job.rate)){
                slots[next]=slots[--n];continue;
            }
            job.recipe.parent[i]=job.recipe.variation[i]=0;
            job.recipe.reference[i]=e->id;job.recipe.cards|=bit;
            job.replace|=bit;next++;break;
        }
    }
    if(!job.replace){cw_note(n?"ALL MATERIALS LOCKED":"NO AUDIBLE CARD STARTS / BANK KEPT");return;}
    job.recipe.source=CW_LIBRARY;
    if(!job.recipe.seed)job.recipe.seed=cw_random_sound(&cw.links.random);
    cw_bank_publish(device,&job);
    cw_bank_free(&job.bank);
    cw_note(cw.route==CW_FILTER?"FILTER ACTIVE / U FOR HYBRID OR INSTRUMENT":"CARD SOUNDS READY / SPACE PLAYS THE BOARD");
}

static int cw_linkable_cube(int i)
{
    const TsCwLayout *a=&cw.game.board;
    return i>0 && i<a->count && !(a->cleared&(1u<<i)) && a->piece[i].material<CW_PLAYER;
}

/* A manual + Card always wins. On a drop only fill gaps, leaving the
   connections of moving pieces undisturbed. Clear removes our links only. */
static void cw_deal_pieces(SDL_AudioDeviceID device,int *slots,int n,int fill)
{
    TsMosaic *m=cw.ui->mosaic;
    unsigned change=fill?0:cw.links.pieces;
    int targets[CW_PIECES],count=0,used=0;
    const TsMosaicEvent *pick[CW_PIECES]={0};
    for(int i=1;i<cw.game.board.count;i++)
        if(cw_linkable_cube(i) && (!cw.sound.link[i].id || (change&(1u<<i))))targets[count++]=i;
    if(n)cw_shuffle(targets,count);
    for(int k=0;k<n && used<count;k++){
        const TsMosaicEvent *e=m->events+slots[k];
        int taken=0;
        for(int j=0;j<CW_PIECES;j++)
            if(!(change&(1u<<j)) && cw.sound.link[j].epoch==m->epoch &&
               cw.sound.link[j].id==e->id){taken=1;break;}
        if(taken)continue;
        int i=targets[used++];
        pick[i]=e;
        snprintf(cw.card_name[i],sizeof cw.card_name[i],"#%llu %.13s",(unsigned long long)e->id,e->name);
    }
    if(!used && n){
        if(!fill)cw_note("NO FREE PIECES OR CARDS / MANUAL LINKS KEPT");
        return;
    }
    if(!used && !change)return;
    if(device)SDL_LockAudioDevice(device);
    cw.links.pieces&=~change;
    for(int i=1;i<CW_PIECES;i++){
        if(change&(1u<<i))cw.sound.link[i].id=0;
        if(!pick[i])continue;
        cw.sound.link[i].epoch=m->epoch;cw.sound.link[i].id=pick[i]->id;
        cw.links.pieces|=1u<<i;
    }
    cw.card_seen=cw.sound.card_seen=0;
    if(device)SDL_UnlockAudioDevice(device);
    cw.dirty=1;
}

static void cw_deal_groups(SDL_AudioDeviceID device,int *slots,int n)
{
    TsMosaic *m=cw.ui->mosaic;
    if(!m)return;
    int mats[CW_SLOTS],count=0;
    unsigned active=0;
    const TsCwLayout *a=&cw.game.board;
    for(int i=1;i<a->count;i++)if(cw_linkable_cube(i))
        for(int k=0;k<ts_cw_units(a,i);k++)active|=1u<<ts_cw_layer(a,i,k);
    for(int i=0;i<CW_SLOTS;i++)if(active&(1u<<i))mats[count++]=i;
    if(n && !count){cw_note("ADD A MATERIAL TO THE BOARD FIRST");return;}
    if(n)cw_shuffle(mats,count);
    TsCwBinding *list=cw.bindings[cw.bank^1];
    int size=0,added=0;
    for(int i=0;i<TS_MOSAIC_EVENTS;i++){
        const TsMosaicEvent *e=m->events+i;
        if(!e->id || !e->source || e->source->video_path[0])continue;
        const TsCwBinding *b=cw_binding(m,e->id);
        if(b && !b->shuffled)list[size++]=*b;
    }
    for(int i=0;i<n;i++){
        uint64_t id=m->events[slots[i]].id;
        const TsCwBinding *b=cw_binding(m,id);
        if(b && !b->shuffled)continue;
        list[size++]=(TsCwBinding){id,mats[added++%count],1};
    }
    if(n && !added){cw_note("ALL CARDS ALREADY LINKED MANUALLY");return;}
    cw_publish_groups(device,m->epoch,size);
}

static void cw_deal(SDL_AudioDeviceID device,int mode,int fill)
{
    int slots[TS_MOSAIC_EVENTS];
    int n=cw_pool(mode,slots);
    if(!n){
        if(!fill)cw_note(cw.links.selected&(1u<<mode)?"SELECT AUDIO CARDS IN MOSAIC / LINKS KEPT":
                        "NO ELIGIBLE MOSAIC AUDIO CARDS / LINKS KEPT");
        return;
    }
    cw_shuffle(slots,n);
    if(mode==CW_DEAL_SOUNDS)cw_deal_sounds(device,slots,n);
    else if(mode==CW_DEAL_PIECES)cw_deal_pieces(device,slots,n,fill);
    else cw_deal_groups(device,slots,n);
}

static void cw_links_room(SDL_AudioDeviceID device)
{
    cw_bank_level(device);
    for(int i=0;i<CW_DEALS;i++)
        if(cw.links.automatic&(1u<<i))cw_deal(device,i,0);
}

static void cw_links_fill(SDL_AudioDeviceID device)
{
    if(cw.links.automatic&(1u<<CW_DEAL_PIECES))cw_deal(device,CW_DEAL_PIECES,1);
}

static void cw_links_action(int action,SDL_AudioDeviceID device)
{
    int mode=cw.links.tab;
    unsigned bit=1u<<mode;
    if(action==CW_SOUND_LINKS || action==CW_BANK_LINKS)cw.panel=4;
    else if(action>=CW_LINK_SOUNDS && action<=CW_LINK_GROUPS)cw.links.tab=action-CW_LINK_SOUNDS;
    else if(action==CW_LINK_POOL)cw.links.selected^=bit;
    else if(action==CW_LINK_ROLL)cw_deal(device,mode,0);
    else if(action==CW_LINK_AUTO){
        cw.links.automatic^=bit;
        if(cw.links.automatic&bit){
            if(mode==CW_DEAL_SOUNDS)cw_bank_level(device);
            cw_deal(device,mode,0);
        }
        else if(mode==CW_DEAL_SOUNDS)cw.links.pending=0;
    }else if(action==CW_LINK_MANAGE){
        if(mode==CW_DEAL_SOUNDS){cw.panel=2;return;}
        cw.links.automatic&=~bit;
        if(mode==CW_DEAL_PIECES)cw_deal_pieces(device,NULL,0,0);
        else cw_deal_groups(device,NULL,0);
        cw_note("SHUFFLED LINKS CLEARED / MANUAL LINKS KEPT");
    }
}

/* Retire deleted and replaced cards by scene and ID. Never follow a new
   event just because it occupies the same Mosaic slot. Bank audio is owned. */
static void cw_links_refresh(SDL_AudioDeviceID device)
{
    if(!cw.job && cw.links.pending){
        cw.links.pending=0;cw_deal(device,CW_DEAL_SOUNDS,0);
    }
    TsMosaic *m=cw.ui->mosaic;
    uint64_t epoch=m?m->epoch:0,revision=m?m->revision:0;
    if(epoch==cw.links.epoch && revision==cw.links.revision)return;
    cw.links.epoch=epoch;cw.links.revision=revision;
    if(cw.panel==4)cw.dirty=1;
    unsigned gone=0;
    for(int i=0;i<CW_PIECES;i++)if(cw.sound.link[i].id){
        const TsMosaicEvent *e=m && cw.sound.link[i].epoch==epoch?ts_mosaic_find(m,cw.sound.link[i].id):NULL;
        if(!e || !e->source || e->source->video_path[0])gone|=1u<<i;
    }
    if(gone){
        if(device)SDL_LockAudioDevice(device);
        for(int i=0;i<CW_PIECES;i++)if(gone&(1u<<i))cw.sound.link[i].id=0;
        cw.card_seen&=~gone;cw.sound.card_seen&=~gone;
        if(device)SDL_UnlockAudioDevice(device);
        cw.links.pieces&=~gone;cw.dirty=1;
    }
    if(!cw.sound.binding_count)return;
    TsCwBinding *list=cw.bindings[cw.bank^1];
    int n=0;
    if(m && epoch==cw.sound.binding_epoch)for(int i=0;i<TS_MOSAIC_EVENTS;i++){
        const TsMosaicEvent *e=m->events+i;
        if(!e->id || !e->source || e->source->video_path[0])continue;
        const TsCwBinding *b=cw_binding(m,e->id);
        if(b)list[n++]=*b;
    }
    if(n!=cw.sound.binding_count)cw_publish_groups(device,epoch,n);
}

static void cw_links_draw(void)
{
    const char *tabs[]={"SOUNDS","PIECES","GROUPS"};
    const char *desc[]={"PLAY THE CARD AUDIO AS EACH MATERIAL'S VOICE",
        "MOVE A PIECE TO PAN AND TRIM ITS MOSAIC CARD",
        "MORE LAYERS OF A MATERIAL RAISE ITS CARDS' LEVEL"};
    int tab=cw.links.tab;
    unsigned bit=1u<<tab;
    char line[72];
    cw_box(122,77,728,506,CW_EDGE);cw_box(125,80,722,500,CW_INK);
    cw_box(125,80,722,3,CW_MINT);
    cw_text(150,101,"MOSAIC   /   CARD LINKS",CW_MINT);
    cw_text(551,101,"SHIFT + L",CW_SILVER);
    cw_button(CW_DISMISS,"BACK",0);
    for(int i=0;i<CW_DEALS;i++){
        snprintf(line,sizeof line,"%s%s",tabs[i],cw.links.automatic&(1u<<i)?"  AUTO":"");
        cw_button(CW_LINK_SOUNDS+i,line,i==tab);
    }
    cw_text(150,188,desc[tab],CW_WHITE);
    snprintf(line,sizeof line,"%s  %d",cw.links.selected&bit?"SELECTED":"ALL CARDS",cw_pool(tab,NULL));
    cw_button(CW_LINK_POOL,line,cw.links.selected&bit);
    cw_button(CW_LINK_ROLL,"SHUFFLE",0);
    cw_button(CW_LINK_AUTO,cw.links.automatic&bit?"AUTO ON":"AUTO OFF",cw.links.automatic&bit);
    cw_text(150,269,"AUTO SHUFFLES NOW AND ON EACH NEW ROOM",CW_SILVER);
    cw_box(150,295,671,2,CW_EDGE);
    int pieces=tab==CW_DEAL_PIECES;
    int rows=pieces?8:6;
    for(int j=0;j<rows*2;j++){
        int x=150+(j/rows)*343,y=310+(j%rows)*(pieces?24:32);
        int color=CW_MINT;
        if(pieces){
            int i=j+1;
            if(!cw_linkable_cube(i))continue;
            const char *name=cw.sound.link[i].id?cw.card_name[i]:"-";
            if(!cw.sound.link[i].id)color=CW_SILVER;
            else if(!(cw.links.pieces&(1u<<i)))color=CW_AMBER;
            snprintf(line,sizeof line,"%02d %-8s %.14s",i,ts_cw_material[cw.game.board.piece[i].material],name);
        }else if(tab==CW_DEAL_GROUPS){
            if(!cw.bound[j])color=CW_SILVER;
            snprintf(line,sizeof line,"%-8s %4d CARD%c %3d%%",ts_cw_material[j],cw.bound[j],
                     cw.bound[j]==1?' ':'S',
                     40+10*SDL_min(6,cw.sound.program.units[j]));
        }else{
            unsigned mask=1u<<j;
            int locked=cw.recipe.locked&mask;
            uint64_t id=cw.recipe.reference[j];
            char name[48];
            if(cw.recipe.cards&mask){
                TsMosaicEvent *e=cw.ui->mosaic?ts_mosaic_find(cw.ui->mosaic,id):NULL;
                snprintf(name,sizeof name,"#%llu %.12s",(unsigned long long)id,e?e->name:"SNAPSHOT");
            }else{
                snprintf(name,sizeof name,"%s",cw.recipe.parent[j]?"GENERATED":id?"TILE":"PLATE");
                color=CW_SILVER;
            }
            if(locked)color=CW_AMBER;
            snprintf(line,sizeof line,"%c%-8s %.16s",locked?'*':' ',ts_cw_material[j],name);
        }
        cw_text(x,y,line,color);
    }
    cw_box(150,502,671,2,CW_EDGE);
    if(tab==CW_DEAL_SOUNDS){
        cw_text(150,516,"* LOCKED   /   UP TO 4 SECONDS FROM EACH CARD TRIM",CW_SILVER);
        cw_text(150,546,cw.route==CW_FILTER?"FILTER ON / USE HYBRID FOR SOUNDS":
                !cw.sound.bank?"SHUFFLE TO PLAY CARD SOUNDS":"PLAY BOARD / MOSAIC CAN STAY STOPPED",CW_AMBER);
        cw_button(CW_LINK_MANAGE,"U MATERIALS",0);
    }else{
        cw_text(150,516,pieces?"AMBER LINKS WERE SET MANUALLY":"40% BASE   /   +10% PER LAYER UP TO 100%",CW_SILVER);
        cw_text(150,546,"PLAY BOTH MOSAIC AND THE BOARD",CW_AMBER);
        cw_button(CW_LINK_MANAGE,"CLEAR SHUFFLED",0);
    }
}
