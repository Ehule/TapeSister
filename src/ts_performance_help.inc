/* Delayed footer help leaves performance controls and operation messages intact. */
static const char *performance_help(const TsUiState *ui,int x,int y)
{
#define H(X,Y,W,H,T) if(x>=(X) && x<(X)+(W) && y>=(Y) && y<(Y)+(H))return (T)
    if(ts_ui_cpu_contains(ui,x,y))return "CPU: AUDIO BUFFER TIME USED / CLICK: MODULE USAGE IN AUDIO HEALTH";
    if(ui->router_open)return router_help(ui,x,y);
    if(ui->master_eq_open) {
        static char morph_help[160];
        ts_ui_eq_morph_help(ui,x,y,morph_help,sizeof(morph_help));
        if(morph_help[0])return morph_help;
        if(!ui->canvas_eq_open) {
            H(128,44,88,24,"SWITCH BETWEEN FIVE BAND AND PROGRAM EQ. EACH MODE REMEMBERS ITS SETTINGS.");
        }
        if(!ui->canvas_eq_open && ui->config.master_eq.mode==TS_EQ_PROGRAM) {
            H(224,44,78,24,"ZERO BOOST AND ATTENUATION TO HEAR THE INSERTION CURVE.");
            H(484,44,96,24,"RESET PROGRAM DIALS AND BYPASS EQ. CLICK AGAIN TO CONFIRM.");
            H(20,252,600,78,"DRAG OR WHEEL DIALS. CLICK FREQUENCIES TO STEP FORWARD, RIGHT-CLICK TO STEP BACK.");
        }
        H(224,44,78,24,"EQ PRESETS: LOAD A STARTING SHAPE; LIMITER, OUT, TILES AND EFFECTS STAY SET");
        H(312,44,76,24,"LIVE STEREO SPECTRUM AFTER EQ, BEFORE LIMITER/OUT; RIGHT SCALE IS DBFS; TOGGLE OFF");
        H(528,340,88,25,"OPEN GLOBAL ROUTER; F9 ALSO OPENS/CLOSES ROUTING");
        H(396,44,78,24,"BYPASS ALL EQ BANDS FOR COMPARISON; YOUR SETTINGS ARE RETAINED");
        H(484,44,96,24,"RESET EQ: CLICK TWICE FOR FLAT BANDS AND BYPASS. A/B CAPTURES STAY SAVED; MIDDLE-CLICK EACH CAP TO CLEAR.");
        H(596,44,24,24,"CLOSE EQ; PROCESSING AND PLAYBACK CONTINUE");
        if(x>=35 && x<606 && y>=70 && y<245 && ts_ui_master_eq_node(ui,x,y)>=0)
            return "DRAG: FREQUENCY/GAIN; WHEEL: Q; SHIFT: FINE; MIDDLE: BYPASS; RIGHT: ZERO GAIN";
        H(43,78,555,156,"AMBER: EQ RESPONSE (LEFT DB); TEAL: LIVE POST-EQ SPECTRUM (RIGHT DBFS)");
        for(int i=0;i<5;++i) {
            H(20+i*88,252,76,24,"CLICK: BAND BYPASS; CTRL-CLICK: SOLO THIS FILTER / RESTORE ALL BANDS");
        }
        H(90,278,112,23,"FILTER TYPE: LEFT/RIGHT CLICK CYCLES BELL, SHELVES, PASSES AND NOTCH");
        H(20,303,188,27,"BAND FREQUENCY: DRAG OR WHEEL; SHIFT FOR FINE ADJUSTMENTS; RIGHT-CLICK RESETS");
        H(224,303,188,27,ts_master_eq_has_gain(ui->config.master_eq.band[ui->master_eq_band].type)?
          "BAND GAIN: CUT/BOOST UP TO 12 DB; WHEEL ADJUSTS; SHIFT: FINE; RIGHT: ZERO DB":
          "GAIN DOES NOT APPLY TO HIGH/LOW PASS OR NOTCH; ADJUST FREQUENCY AND Q");
        H(428,303,188,27,"Q: HIGHER IS NARROWER / MORE RESONANT; WHEEL ADJUSTS; SHIFT: FINE; RIGHT: RESET");
        H(20,341,104,23,"TOGGLE THE LINKED STEREO LIMITER AFTER EQ; BOOSTS CAN INCREASE GAIN REDUCTION");
        H(328,337,182,29,"FINAL OUTPUT LEVEL AFTER EQ AND LIMITER; ALSO AFFECTS FILE OUT RECORDING");
        return "";
    }
    if(!ui->mosaic_open && !ui->tracker_open && !ui->external_record_bank &&
       !ui->show_recipes && !ui->show_ingredients) {
        if(ui->show_keyboard) {
            H(298,313,76,17,"CAPTURE TO NEW TILE; RIGHT: OUT/DRY/EXT/FM; SHIFT+RIGHT: LENGTH; PLAYBACK CONTINUES");
        } else {
            H(536,313,94,17,"CAPTURE TO NEW TILE; RIGHT: OUT/DRY/EXT/FM; SHIFT+RIGHT: LENGTH; PLAYBACK CONTINUES");
            H(10,330,612,49,"RIGHT: ROUTING; MIDDLE: RENAME; SHIFT OCCUPIED: GROUP; SHIFT EMPTY: COPY");
        }
    }
    if(!ts_ui_keyboard_sequence_visible(ui))return "";
    H(10,313,46,17,"SHOW/HIDE ARP CONTROLS; SHIFT+SPACE STARTS/STOPS ARP EVEN WITH THE PANEL CLOSED");
    if(ui->show_keyboard) {
        H(10,330,612,49,ui->keyboard_sequence_open && ui->keyboard_sequence_edit ?
          "EDIT: CLICK OR TYPE TO SELECT ARP NOTES; TURN EDIT OFF TO PLAY / DRAG ACROSS KEYS" :
          "DRAG TO PLAY ACROSS KEYS; SHIFT-CLICK/HOLD: CHORD; SHIFT-WHEEL: MOVE RANGE; CTRL-CLICK: ARP");
    }
    if(!ui->keyboard_sequence_open)return "";
    if(ui->fm_open)y-=TS_ARP_PANEL_FM_OFFSET;
    H(20,134,64,23,"COPY THE HIGHLIGHTED SLOT'S NOTES, ORDER, TIMING, GATE, VOLUME AND LFO; PLAYBACK CONTINUES");
    H(90,134,64,23,"PASTE OVER THE HIGHLIGHTED SLOT; EDIT ON; PLAYING RESTARTS ITS PATTERN/HOLD, STOPPED STAYS STOPPED");
    H(164,134,100,23,"CLEAR ALL 16 ARP SLOTS: CLICK AGAIN WITHIN 3 SECONDS; STOPS ARP ONLY; CLIPBOARD AND HELD NOTES STAY");
    H(20,164,90,26,"SLOT SEQUENCE: ADVANCE SAVED PATTERNS WHILE ARP PLAYS; OFF KEEPS THE CURRENT PATTERN PLAYING");
    H(116,164,100,26,"SLOT ORDER: UP / DOWN / BOUNCE; ORDER FOLLOWS CREATION; RANDOM SHUFFLES EACH PASS; SKIPS EMPTY");
    H(226,164,200,26,"SLOT TIME: 50 MS TO 4 MIN DEFAULT; INI arp_slot_max_seconds EXTENDS RANGE; EDIT APPLIES NEXT SLOT");
    H(436,164,80,26,"LOOP ON REPEATS THE SLOT CYCLE; OFF STOPS ARP AFTER ONE COMPLETE PASS; NOTE LOOP IS SEPARATE");
    H(20,198,592,17,"PLAYING + EMPTY SLOT: COPY WITHOUT RESTART, EDIT ON; SAVED SLOT: SWITCH LIVE; STOPPED + EMPTY: DEFAULTS");
    H(20,220,188,26,"ARP VOLUME ONLY: 0-200%; HELD DRONES KEEP THEIR LEVEL; WHEEL / SHIFT: FINE; RIGHT: 100%");
    H(220,220,64,23,"TOGGLE SINE VOLUME LFO FOR ARP ONLY; ITS CLOCK CONTINUES WITH THE PANEL CLOSED");
    H(296,220,164,26,"LFO CYCLE: 50 MS TO 1 HOUR; INDEPENDENT OF STEP TIME; WHEEL / SHIFT: FINE; RIGHT: 4 SEC");
    H(476,220,144,26,"LFO DEPTH: 0% STEADY, 100% FADES TO SILENCE; VOLUME IS THE PEAK; RIGHT: 50%");
    H(20,252,64,23,"START/STOP ARP ONLY; HELD NOTES AND MIDI KEEP PLAYING; SHIFT+SPACE ALSO TOGGLES");
    H(90,252,100,23,"NOTE ORDER: UP, DOWN, UP/DOWN, ORDER OR RANDOM; RIGHT-CLICK CYCLES BACKWARD");
    H(196,252,58,23,"RESET TO THE FIRST STEP; A STOPPED SEQUENCE STAYS SILENT");
    H(260,252,58,23,"CLEAR THIS SLOT'S NOTES; THE SLOT SEQUENCE CONTINUES TO ITS NEXT SAVED PATTERN; HELD NOTES STAY");
    H(324,252,100,23,"COPY YOUR HELD QWERTY CHORD INTO ARP WITHOUT RELEASING THE ORIGINAL NOTES");
    H(430,252,80,23,"EDIT ON: KEYS SET NOTE ORDER; EDIT OFF: PLAY LIVE; CTRL-CLICK ALWAYS SELECTS");
    H(516,252,64,23,"LOOP REPEATS THE SEQUENCE; ONCE PLAYS ONE TRAVERSAL THEN STOPS");
    H(586,252,34,23,"CLOSE ARP CONTROLS; SEQUENCING CONTINUES; SHIFT+SPACE STARTS/STOPS");
    H(20,281,248,26,"STEP: TIME BETWEEN NOTES, 30 MS TO 1 HOUR; WHEEL ADJUSTS; SHIFT: FINE; RIGHT: RESET");
    H(282,281,136,26,"GATE: HOW MUCH OF EACH STEP SOUNDS, 5-100%; WHEEL ADJUSTS; RIGHT-CLICK: 80%");
#undef H
    return "";
}

void ts_ui_performance_hover(TsUiState *ui,int x,int y,uint32_t now,int blocked)
{
    if(!ui)return;
    if(blocked || x<0 || y<0 || ui->master_eq_drag || ui->keyboard_sequence_drag ||
       ui->master_output_dragging || ui->midi_learn_active || ui->file_busy ||
       ui->browser.mode!=TS_BROWSER_CLOSED || ui->portal.open || ui->import_preview_open ||
       ui->config_open || ui->palette_open || ui->transform_open || ui->drone_open ||
       ui->mosaic_edit_choice || ui->exit_confirm_open || ui->project_overwrite_confirm_open ||
       ui->overdub_confirm_open || ui->load_selection_choice_open || ui->export_choice_open ||
       ui->fm_bank_choice_open || ui->fm_full_choice_open || ui->renaming_bank_slot>=0 ||
       ui->renaming_recipe_slot>=0 || ui->exchange_dialog!=TS_UI_EXCHANGE_NONE) {
        ui->performance_tooltip[0]=ui->performance_hover[0]=0;return;
    }
    const char *help=performance_help(ui,x,y);
    if(strcmp(help,ui->performance_hover)) {
        snprintf(ui->performance_hover,sizeof(ui->performance_hover),"%s",help);
        snprintf(ui->performance_hover_status,sizeof(ui->performance_hover_status),"%s",ui->status);
        ui->performance_hover_due=now+600u;ui->performance_tooltip[0]=0;
    } else if(strcmp(ui->performance_hover_status,ui->status)) {
        snprintf(ui->performance_hover_status,sizeof(ui->performance_hover_status),"%s",ui->status);
        ui->performance_hover_due=now+2400u;ui->performance_tooltip[0]=0;
    }
    if(*help && (int32_t)(now-ui->performance_hover_due)>=0)
        snprintf(ui->performance_tooltip,sizeof(ui->performance_tooltip),"%s",help);
}
