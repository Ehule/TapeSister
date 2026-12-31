/* Storm journal and the forecast strip. Move the clock here or let it
   run outside. Each portrait is also a numbered tram stop. */
static const Color sky_ink[SKY_COUNT]={0xffc17b,0x74ccea,0xd79bff,0xbfc2d9};
static void forecast(Market *m)
{
    const Weather *s=&m->weather;
    const Walker *p=&m->player;
    int clock=p->clock,sky=sky_at(clock),storm=sky==SKY_STORM;
    Color c=sky_ink[sky];
    char str[96],when[12];
    fade_scene(m,166,202);
    enamel(m,10,10,620,340,NIGHT);
    rect(m,24,22,3,25,c);
    label(m,36,23,3,"THE LEAKING SKY",CREAM);
    snprintf(str,sizeof str,"DAY %d  /  %s",1+clock/CITY_DAY,s->hold?"HELD":"CITY TIME");
    label(m,342,24,1,str,HUSH);
    time_text(when,sizeof when,clock);
    snprintf(str,sizeof str,"%s  %s",when,sky_names[sky]);
    label(m,341,37,2,str,c);
    label(m,536,29,1,"Y / ESC  BACK",MINT);

    /* Four successive fronts, including a precise end to the storm. */
    int at=clock;
    for(int i=0;i<4;i++){
        int x=25+i*149,kind=sky_at(at);
        Color ink=sky_ink[kind];
        rect(m,x,65,144,i?2:4,ink);
        time_text(when,sizeof when,at);
        snprintf(str,sizeof str,"%s  %s",i?when:"NOW",sky_names[kind]);
        label(m,x+4,76,1,str,i?HUSH:ink);
        at=next_front(at,0);
    }
    time_text(when,sizeof when,next_front(clock,!storm));
    snprintf(str,sizeof str,storm?"STORM ENDS AT %s":"NEXT STORM AT %s",when);
    label(m,29,100,1,str,GOLD);
    label(m,183,100,1,"T  NEXT STORM     F  NEXT WEATHER     D  TIME OF DAY",MINT);
    label(m,523,100,1,s->hold?"P  RESUME":"P  HOLD TIME",GOLD);
    for(int i=0;i<STORM_PARTS;i++){
        int id=circuit_voice[i].person,x=25+199*i,have=s->heard&(1<<i);
        int lead=s->heard && s->lead==i;
        Color ink=circuit_voice[i].color;
        enamel(m,x,120,191,94,mix(NIGHT,ink,lead?57:25));
        rect(m,x,120,191,2,ink);
        east_icon(m,EAST_FOLK,id,x+1,129,69);
        snprintf(str,sizeof str,"%d %s",east_number(id),east_name(id));
        label(m,x+70,134,2,str,CREAM);
        label(m,x+71,158,1,appointment(clock,id).place,HUSH);
        label(m,x+71,177,1,circuit_voice[i].name,ink);
        rect(m,x+10,195,170,1,PLUM);
        label(m,x+12,201,1,lead?"LEAD":have?"TAPED":storm?"ON AIR":"WAIT FOR STORM",have?MINT:ink);
        for(int k=0;k<12;k++){
            int h=storm || have?2+(int)((.5f+.5f*sinf(m->time*(storm?6:0)+i*3+k*1.29f))*(lead?10:6)):1;
            rect(m,x+117+5*k,207-h,3,h,have?ink:HUSH);
        }
        if(lead)focus_ring(m,x-2,118,195,98);
    }
    if(s->flash>0)SDL_strlcpy(str,s->note,sizeof str);
    else if(s->failed)SDL_strlcpy(str,"STORM PROGRESS UNSAVED   /   CHECK SAVE FOLDER",sizeof str);
    else if(s->playing)SDL_strlcpy(str,"USE LEFT AND RIGHT TO BRING A VOICE FORWARD. K STOPS THE MIX ON THE STREET.",sizeof str);
    else if(s->heard==STORM_FULL)
        SDL_strlcpy(str,"ALL THREE TAPES FOUND. IN A STORM PRESS K AT THE ECHO COURT RING.",sizeof str);
    else snprintf(str,sizeof str,"%d/3   %s",bit_count(s->heard),circuit_voice[voice_of(storm_next(s))].clue);
    label(m,29,228,1,str,CREAM);
    if(!storm)SDL_strlcpy(str,"ENTER   WAIT FOR THUNDER",sizeof str);
    else if(s->playing)SDL_strlcpy(str,"Y   RETURN TO YOUR MIX",sizeof str);
    else snprintf(str,sizeof str,"ENTER   TRAM TO %s",east_name(storm_next(s)));
    enamel(m,24,246,352,35,storm?MINT:c);
    label(m,37,256,2,str,NIGHT);
    label(m,393,250,1,"K   CATCH A VOICE ON THE STREET",GOLD);
    label(m,393,268,1,"0   ECHO COURT     2 5 7   RESIDENTS",MINT);
    label(m,29,297,1,s->heard?"LEFT / RIGHT   CHANGE LEAD":"THE GRID SINGS DURING THUNDER",HUSH);
    label(m,249,297,1,m->muted==7 && m->quiet_tiles?"M   UNMUTE ALL":s->quiet?"A   ENABLE SKY AUDIO":"A   MUTE SKY AUDIO",s->quiet?GOLD:HUSH);
    label(m,437,297,1,"F2   RECORD   /   F3   TAKES",HUSH);
    rect(m,25,315,590,1,PLUM);
    snprintf(str,sizeof str,"SHIFT 1-4   PACE    /    %d %s    /    CTRL   SLOW    SHIFT   SPRINT",p->pace+1,pace_names[p->pace]);
    label(m,29,327,1,str,MINT);
    label(m,501,327,1,"L   TRAM ON STREET",GOLD);
}
static void weather_hud(Market *m)
{
    const Walker *p=&m->player;
    const Weather *s=&m->weather;
    if(s->page){forecast(m);return;}
    if(m->east.page || m->score.page || m->map || m->help || p->talk || m->materials.picking)return;
    int sky=sky_at(p->clock),who=east_near(p),part=voice_of(who);
    int slim=m->score.album && !p->room && !p->driver && !p->auto_walk && near_station(p)<0 && !in_court(p);
    int y=slim || p->room?62:p->held || p->placed?117:90;
    char line[84],when[12];
    time_text(when,sizeof when,p->clock);
    panel(m,14,y,slim?161:159,24);
    snprintf(line,sizeof line,"Y %s %s",when,sky_names[sky]);
    label(m,23,y+8,1,line,sky_ink[sky]);
    snprintf(line,sizeof line,"%d %s",p->pace+1,pace_names[p->pace]);
    label(m,123,y+8,1,p->driver?"VAN":line,MINT);
    if(!p->room && !p->driver && !p->auto_walk && !p->held && !p->placed && m->time<12){
        panel(m,14,y+26,159,19);
        label(m,23,y+32,1,"Y FORECAST   SHIFT 1-4",GOLD);
    }
    if(s->hold)rect(m,16,y+22,88,2,GOLD);
    Color ink=GOLD;
    if(s->flash>0)SDL_strlcpy(line,s->note,sizeof line);
    else if(sky!=SKY_STORM || p->room || p->driver || p->auto_walk || m->east.show)return;
    else if(s->quiet || (m->muted==7 && m->quiet_tiles))
        SDL_strlcpy(line,s->quiet?"Y THEN A   /   UNMUTE SKY AUDIO":"M   /   UNMUTE CITY",sizeof line);
    else if(s->playing){
        snprintf(line,sizeof line,"K  STOP   /   LEAD  %s   /   Y  MIX",circuit_voice[s->lead].name);
        ink=circuit_voice[s->lead].color;
    }else if(part>=0){
        snprintf(line,sizeof line,"K  %s %s    /    %d OF 3",s->heard&(1<<part)?"LEAD WITH":"CATCH",circuit_voice[part].name,bit_count(s->heard));
        ink=circuit_voice[part].color;
    }else if(s->heard==STORM_FULL)
        SDL_strlcpy(line,who==EAST_COURT?"K  PLAY THE LEAKING SKY":"Y THEN 0   /   PLAY AT ECHO COURT",sizeof line);
    else snprintf(line,sizeof line,"Y  STORM   /   %d OF 3   /   FIND %s",bit_count(s->heard),east_name(storm_next(s)));
    int half=(int)strlen(line)*13/4+13;
    panel(m,320-half,235,2*half,22);
    label(m,320-(int)strlen(line)*3,242,1,line,ink);
}
