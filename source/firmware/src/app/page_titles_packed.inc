static void packed_text_to(char *out,unsigned capacity,unsigned index);
static ARP_UI_COLD void add_page_packed(unsigned index,pref_t a,pref_t b,pref_t c,pref_t d){
 unsigned before=pg.n;add_page("",a,b,c,d);if(pg.n!=before)packed_text_to(pg.title[before],sizeof pg.title[before],index);
}
static POLY_COLD void build_pages(void)
{
#ifdef X0X_SYNTH_DRUM_FIRMWARE
    if(ui.mixsel>=UI_PARTS)ui.mixsel=0;
#endif
    int p = ui.part, b = bidx();
    pg.n = pg.nmore = 0;
    pg_grp = GR_NONE;
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(p==PART_BRK && (ui.view==V_PART || ui.view==V_SEQ || ui.view==V_GEN)){
        add_page_packed(144,NONE,NONE,NONE,NONE);return;
    }
#endif
    switch (ui.view) {
#ifdef X0X_COMPOSITION_REVIEW_UI
    case V_REVIEW:review_pages();break;
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
    case V_RLOCK:
        pg_grp=GR_SOUND;
        add_page_packed(145,PR(R_RLOCK,0,0,0),PR(R_RLOCK,0,0,1),PR(R_RLOCK,0,0,2),PR(R_RLOCK,0,0,3));
        add_page_packed(146,PR(R_RLOCK,0,0,5),PR(R_RLOCK,0,0,6),PR(R_RLOCK,0,0,7),PR(R_RLOCK,0,0,8));
        add_page_packed(147,PR(R_RLOCK,0,0,4),PR(R_RLOCK,0,0,9),PR(R_RLOCK,0,0,13),PR(R_RLOCK,0,0,10));
        add_page_packed(148,PR(R_RLOCK,0,0,10),PR(R_RLOCK,0,0,11),PR(R_RLOCK,0,0,12),PR(R_RLOCK,0,0,18));
        add_page_packed(149,PR(R_RLOCK,0,0,14),PR(R_RLOCK,0,0,15),PR(R_RLOCK,0,0,16),PR(R_RLOCK,0,0,19));
        break;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    case V_CNST:
        pg_grp=GR_SOUND;
        add_page_packed(150,PR(R_CNST,0,0,0),PR(R_CNST,0,0,1),PR(R_CNST,0,0,2),PR(R_CNST,0,0,3));
        add_page_packed(151,PR(R_CNST,0,0,4),PR(R_CNST,0,0,7),PR(R_CNST,0,0,8),PR(R_CNST,0,0,9));
        add_page_packed(152,PR(R_CNST,0,0,6),PR(R_CNST,0,1,6),PR(R_CNST,0,2,6),PR(R_CNST,0,3,6));
        add_page_packed(153,PR(R_CNST,0,0,5),PR(R_CNST,0,1,5),PR(R_CNST,0,2,5),PR(R_CNST,0,3,5));
        add_page_packed(154,PR(R_CNST,0,4,5),PR(R_CNST,0,5,5),NONE,NONE);
        break;
#endif
#ifdef X0X_MODULATION_PROJECT
    case V_MOD:
        if(!is_303()){add_page_packed(155,NONE,NONE,NONE,NONE);break;}
        pg_grp=GR_SOUND;
        add_page_packed(156,PR(R_MOD,b,0,0),PR(R_MODSTAT,b,0,0),PR(R_MODSTAT,b,0,1),NONE);
        add_page_packed(157,PR(R_MOD,b,0,1),PR(R_MOD,b,0,3),PR(R_MOD,b,0,4),PR(R_MOD,b,0,2));
        add_page_packed(158,PR(R_MOD,b,0,5),PR(R_MOD,b,0,7),PR(R_MOD,b,0,8),PR(R_MOD,b,0,6));
        add_page_packed(159,PR(R_MOD,b,1,2),PR(R_MOD,b,2,2),PR(R_MOD,b,1,6),PR(R_MOD,b,2,6));
        for(unsigned route=0;route<3;route++)add_page_packed(route==0?160:route==1?161:162,PR(R_MOD,b,0,9+route*3),PR(R_MOD,b,0,10+route*3),PR(R_MOD,b,0,11+route*3),NONE);
        add_page("PITCH LFO",PR(R_MOD,b,0,58),PR(R_MOD,b,0,59),PR(R_MOD,b,0,60),NONE);
        add_page("PITCH LIMITS",PR(R_MOD,b,0,61),PR(R_MOD,b,0,62),PR(R_MOD,b,0,63),NONE);
        add_page_packed(163,PR(R_MOD,b,0,18),PR(R_MOD,b,0,19),PR(R_MOD,b,0,20),PR(R_MOD,b,0,21));
        add_page_packed(164,PR(R_MOD,b,0,22),PR(R_MOD,b,0,23),PR(R_MOD,b,0,24),PR(R_MOD,b,0,25));
        add_page_packed(165,PR(R_MOD,b,1,21),PR(R_MOD,b,1,23),PR(R_MOD,b,1,24),PR(R_MOD,b,2,24));
        for(unsigned page=0;page<8;page++){char t[12];put_i(put_s(t,"ENV "),page*4+1);add_page(t,PR(R_MOD,b,0,26+page*4),PR(R_MOD,b,0,27+page*4),PR(R_MOD,b,0,28+page*4),PR(R_MOD,b,0,29+page*4));}
        break;
#endif
    case V_HOME:                                       /* the pattern: how the parts run through it */
    case V_GLO:
        add_page_packed(166, PR(R_TEMPO, 0, 0, 0), PR(R_SWING, 0, 0, 0), PR(R_ENG, T_MST, 0, MST_DJF),
                 PR(R_ENG, T_MST, 0, MST_PUMP));
        break;
    case V_SEQ:                                        /* the part's steps: how its pattern runs */
        pg_grp = GR_PAT;
        if (is_drum())
            add_page_packed(167, PR(R_DLEN, p, 0, 0), PR(R_DRATE, p, 0, 0), NONE, NONE);   /* (the swing: HOME's, all parts') */
        else if (is_303())
        {
            add_page_packed(167, PR(R_BLEN, b, 0, 0), PR(R_BRATE, b, 0, 0), PR(R_BDIR, b, 0, 0), PR(R_BTRANS, b, 0, 0));
            pg_grp = GR_NONE;                          /* (not the pattern's: no P1 in its name) */
            add_page_packed(168, PR(R_FREEPLAY, b, 0, 0), NONE, NONE, NONE);
        }
        else UI_SAMPLER_IF {
            add_page_packed(169, PR(R_BRKSET, 0, 0, BRK_COMPLEX), PR(R_BRKSET, 0, 0, BRK_ANCHOR),
                     PR(R_BRKSET, 0, 0, BRK_ROLL), PR(R_BRKSET, 0, 0, BRK_FILL));
            add_page_packed(170, PR(R_BRKSET, 0, 0, BRK_R2), PR(R_BRKSET, 0, 0, BRK_R3), PR(R_BRKSET, 0, 0, BRK_R4),
                     PR(R_BRKSET, 0, 0, BRK_R8));
            more(PR(R_BRKSET, 0, 0, BRK_PHRASE));
            more(PR(R_BRKSET, 0, 0, BRK_ALEN));
            more(PR(R_BRKSET, 0, 0, BRK_BLEN));
        }
        {
            int lane=is_drum()?p*11+ui.sel[p]:is_303()?22+b:24;
            if(UI_SAMPLER_AND ui.part==PART_BRK && poly_expanded((const uint8_t *)&proj.sound))add_page_packed(171,PR(R_RATEEXACT,lane,0,0),NONE,NONE,NONE);
            add_page_packed(172,PR(R_RATEENABLE,lane,0,0),PR(R_SYNCLOCAL,lane,0,0),PR(R_RATEBOUNDARY,lane,0,0),PR(R_RATEHYST,lane,0,0));
        }
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        if(is_drum()||is_303()){
          le_ui_pages();
        }
#endif
        break;
    case V_PART:                                       /* the part's sound */
        if (!is_drum() || ui.sel[p] < 11) {
            int lane = is_drum() ? p * 11 + ui.sel[p] : is_303() ? 22 + b : 24;
            pg_grp = GR_NONE;
            add_page_packed(173,PR(R_STRIPFLAG,lane,0,0),PR(R_STRIPDEFAULT,lane,0,0),PR(R_STRIPDEFAULT,lane,0,1),NONE);
        }
        if (is_drum()) {
            int t = p == PART_909 ? T_909 : T_808;
            add_track_pages(t, ui.sel[p]);
            if(p==PART_808&&ui.sel[p]==0){
             static const char *const titles[]={"KICK RAM","WAVE SHAPE","VELOCITY MOD","SYNTH ENV","WAVE ENV","ENV CURVES","CLICK","CLICK FX"};
             static const uint8_t fields[8][4]={{0,1,2,17},{3,4,5,7},{8,9,10,11},{HK_SENV,HK_SA,HK_SH,HK_SD},{HK_WENV,HK_WA,HK_WH,HK_WD},{HK_SC,HK_WC,HK_ATTACK,HK_PUNCH},{HK_CLICK,HK_CTONE,HK_CLEN,HK_CRUNCH},{HK_SMOOTH,HK_PTIME,HK_TAIL,HK_LEVEL}};
             static const uint8_t extras[]={HK_LOW,HK_MID,HK_HIGH,HK_CHANCE,HK_RANGE,HK_FILTER,HK_VPUNCH,HK_TIERS};
             int k;pg_grp=GR_TRACK;for(k=0;k<8;k++)add_page(titles[k],PR(R_KICK,0,0,fields[k][0]),PR(R_KICK,0,0,fields[k][1]),PR(R_KICK,0,0,fields[k][2]),k?PR(R_KICK,0,0,fields[k][3]):PR(R_KVEL,0,0,0));
             for(k=0;k<8;k++)more(PR(R_KICK,0,0,extras[k]));
            }

            pg_grp = GR_KIT;
            if (p == PART_909)                         /* (the kit's gain: the mixer's level does it) */
                add_page_packed(174, PR(R_ENG, T_909, NDRUM, 1), NONE, NONE, NONE);
            else
                add_page_packed(174, PR(R_ENG, T_808, NDRUM, 1),ui.sel[p]==0?PR(R_KPRESET,0,0,0):NONE,ui.sel[p]==0?PR(R_KPRESET,0,0,1):NONE,ui.sel[p]==0?PR(R_KPRESET,0,0,2):NONE);
        } else if (is_303()) {
            pg_grp = GR_SOUND;
#ifdef X0X_MODULATION_PROJECT
            more(PR(R_ACT,ACT_MODULATION,0,0));
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
            add_page_packed(b?175:176,PR(R_PHASE,b?0:1,0,0),PR(R_PHASE,b?0:1,0,1),PR(R_PHASE,b?0:1,0,2),PR(R_PHASE,b?0:1,0,3));
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
            add_page_packed(177,PR(R_FOLD,b,0,0),PR(R_FOLD,b,0,1),PR(R_FOLD,b,0,2),PR(R_FOLD,b,0,3));
#ifdef X0X_ARP_PROTOTYPE
            add_page_packed(178,PR(R_ARP,b,0,0),PR(R_ARP,b,0,5),PR(R_NONE,0,0,0),PR(R_NONE,0,0,0));
            add_page_packed(179,PR(R_ARP,b,0,1),PR(R_ARP,b,0,2),PR(R_ARP,b,0,3),PR(R_ARP,b,0,4));
#endif
#endif
            if(!engine_synth_get((unsigned)b,0)){
#else
            if(b==1)add_page_packed(180,PR(R_PHASE,0,0,0),PR(R_PHASE,0,0,1),PR(R_PHASE,0,0,2),PR(R_PHASE,0,0,3));
            if(b==0 || !engine_phase_get(0)){
#endif
            add_page_packed(181, PR(R_ENG, T_303, b, BASS303_CUTOFF), PR(R_ENG, T_303, b, BASS303_RESO),
                     PR(R_ENG, T_303, b, BASS303_ENVMOD), PR(R_ENG, T_303, b, BASS303_DECAY));
            add_page_packed(182, PR(R_ENG, T_303, b, BASS303_ACCENT), PR(R_ENG, T_303, b, BASS303_WAVE),
                     PR(R_ENG, T_303, b, BASS303_DRIVE), PR(R_ENG, T_303, b, BASS303_SLIDE));
            more(PR(R_ENG, T_303, b, BASS303_TUNE));
            more(PR(R_ENG, T_303, b, BASS303_VOLUME));
            more(PR(R_ENG, T_303, b, BASS303_DRVTYPE));
            more(PR(R_ENG, T_303, b, BASS303_ACCDEC));
            }
        } else UI_SAMPLER_IF {
            pg_grp = GR_PAT;                           /* (its groove and retrigs: SEQ) */
            add_page_packed(183, PR(R_BRKSLOT, 0, 0, 0), PR(R_BRKSLOT, 1, 0, 0), PR(R_BRKSET, 0, 0, BRK_BCHANCE),
                     PR(R_ENG, T_BRK, 0, 1));
            more(PR(R_ENG, T_BRK, 0, 0));
        }
        if(!is_drum() || ui.sel[p]<11){
            int lane=is_drum()?p*11+ui.sel[p]:is_303()?22+b:24;
            pg_grp=GR_NONE;
            add_page_packed(184,PR(R_STRIP,lane,0,0),PR(R_STRIP,lane,0,1),PR(R_STRIPFLAG,lane,0,1),PR(R_STRIPFLAG,lane,0,2));
            add_page_packed(185,PR(R_STRIP,lane,0,2),PR(R_STRIP,lane,0,3),PR(R_STRIP,lane,0,4),PR(R_STRIPFLAG,lane,0,3));
            add_page_packed(186,PR(R_SYNCLOCAL,lane,0,0),
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
                     (is_drum()||is_303())?PR(R_LEVOICE,0,0,0):NONE,
#else
                     NONE,
#endif
                     NONE,NONE);
        }
        break;
    case V_GEN:
        pg_grp = GR_PAT;
        if(is_drum()){
            add_page_packed(187,PR(R_DRUMGEN,0,0,0),PR(R_DRUMGEN,0,0,1),PR(R_DRUMGEN,0,0,2),PR(R_DRUMGEN,0,0,3));
            add_page_packed(188,PR(R_VARIATION,0,0,0),PR(R_VARIATION,0,0,1),PR(R_VARIATION,0,0,2),PR(R_VARIATION,0,0,3));
            add_page_packed(189,PR(R_VARIATION,0,0,4),PR(R_VARIATION,0,0,5),PR(R_VARIATION,0,0,6),PR(R_VARIATION,0,0,7));
            add_page_packed(190,PR(R_CAPTURE,0,0,0),NONE,NONE,NONE);
            add_page_packed(191,PR(R_RANDOM,0,0,0),NONE,NONE,NONE);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        le_ui_pages();
#elif defined(X0X_EUCLIDEAN_PROJECT)
            add_page_packed(192,PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),PR(R_DLEN,p,0,0),PR(R_DRATE,p,0,0));
        add_page_packed(193,PR(R_EUCLIDEAN,0,0,2),PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),NONE);
#endif
            break;}
        add_page_packed(194, PR(R_GEN, b, 0, G_DENS), PR(R_GEN, b, 0, G_ACC), PR(R_GEN, b, 0, G_SLIDE),
                 PR(R_GEN, b, 0, G_OCTS));
        add_page_packed(195, PR(R_GEN, b, 0, G_ROOT), PR(R_GEN, b, 0, G_SCALE), PR(R_GEN, b, 0, G_BASE),
                 PR(R_GEN, b, 0, G_MUT));
        add_page_packed(196,PR(R_NEWGEN,b,0,0),PR(R_NEWGEN,b,0,1),PR(R_RANDOM,0,0,0),PR(R_RANDOM,0,0,1));
        add_page_packed(188,PR(R_VARIATION,1,0,0),PR(R_VARIATION,1,0,1),PR(R_VARIATION,1,0,2),PR(R_VARIATION,1,0,3));
        add_page_packed(189,PR(R_VARIATION,1,0,4),PR(R_VARIATION,1,0,5),PR(R_VARIATION,1,0,6),PR(R_NEWGEN,b,0,0));
        add_page_packed(190,PR(R_CAPTURE,0,0,0),NONE,NONE,NONE);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        le_ui_pages();
#elif defined(X0X_EUCLIDEAN_PROJECT)
        add_page_packed(192,PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),PR(R_BLEN,b,0,0),PR(R_BRATE,b,0,0));
        add_page_packed(193,PR(R_EUCLIDEAN,0,0,2),PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),NONE);
#endif
        break;
    case V_FX:                                         /* (each part's sends: MIX's PARTS) */
        add_page_packed(197, PR(R_ENG, T_FX, 0, FX_RV_DECAY), PR(R_ENG, T_FX, 0, FX_RV_TONE), NONE, NONE);
        add_page_packed(198, PR(R_ENG, T_FX, 0, FX_DL_TIME), PR(R_ENG, T_FX, 0, FX_DL_FDBK),
                 PR(R_ENG, T_FX, 0, FX_DL_TONE), PR(R_TAPE, 0, 0, 0));
        more(PR(R_ENG, T_FX, 0, FX_RV_HPF));
        more(PR(R_ENG, T_FX, 0, FX_RV_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_HPF));
        more(PR(R_ENG, T_FX, 0, FX_DL_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_PING));
        break;
    case V_MIX:                                        /* a channel picked with a black key, its four knobs */
        add_page_packed(199, PR(R_ENG, T_MIX, ui.mixsel, MX_LEVEL), PR(R_ENG, T_MIX, ui.mixsel, MX_PAN),
                 PR(R_ENG, T_MIX, ui.mixsel, MX_REV), PR(R_ENG, T_MIX, ui.mixsel, MX_DLY));
        for (p = 0; p < NKIT; p++) {                    /* each drum machine's tracks: LEVEL, PAN, REV, DLY */
            int t = p ? T_808 : T_909, v = ui.sel[p];
            add_page_packed(p ? 200 : 201, find_ref(t, v, "Level"), find_ref(t, v, "Pan"), find_ref(t, v, "Rev"),
                     find_ref(t, v, "Dly"));
        }
        add_page_packed(202, PR(R_ENG, T_FX, 0, FX_DRIVE), PR(R_ENG, T_MST, 0, MST_COMP1), PR(R_ENG, T_MST, 0, MST_PUMP),
                 PR(R_ENG, T_MST, 0, MST_DJF));
        more(PR(R_ENG, T_MST, 0, MST_THRESH));
        more(PR(R_ENG, T_MST, 0, MST_RATIO));
        more(PR(R_ENG, T_MST, 0, MST_ATTACK));
        more(PR(R_ENG, T_MST, 0, MST_RELEASE));
        more(PR(R_ENG, T_MST, 0, MST_MAKEUP));
        more(PR(R_ENG, T_MST, 0, MST_MIX));
        more(PR(R_ENG, T_MST, 0, MST_PUMPSRC));
        more(PR(R_ENG, T_MST, 0, MST_RESO));
        more(PR(R_ENG, T_MST, 0, MST_LIMIT));
        more(PR(R_ENG, T_FX, 0, FX_DIST));
        more(PR(R_ENG, T_FX, 0, FX_COMP));
        more(PR(R_ENG, T_FX, 0, FX_VOLUME));
        break;
    case V_PERF:
        add_page_packed(203, PR(R_STALLS, 0, 0, 0), NONE, NONE, NONE);
        break;
    case V_SONG:
        add_page_packed(arrangement_panel_locked()?204:205, PR(R_SBAR, 0, 0, 0), PR(R_SPAT, PART_909, 0, 0), PR(R_SPAT, PART_808, 0, 0),
                 PR(R_SPAT, PART_303A, 0, 0));
        add_page_packed(arrangement_panel_locked()?204:205, PR(R_SBAR, 0, 0, 0), PR(R_SPAT, PART_303B, 0, 0),
#ifdef X0X_SYNTH_DRUM_FIRMWARE
                 NONE,
#else
                 PR(R_SPAT, PART_BRK, 0, 0),
#endif
                 PR(R_SREP, 0, 0, 0));
        add_page_packed(204,PR(R_SBAR,0,0,0),PR(R_BMODE,0,0,0),PR(R_BDEGREE,0,0,0),PR(R_SLEN,0,0,0));
        break;
    default: break;
    }
    if (pg.n == 0)
        add_page_packed(206, NONE, NONE, NONE, NONE);
    if (*page_of(ui.view) >= pg.n)
        *page_of(ui.view) = 0;
}
