/* Read-only presentation metadata for admitted review records. No live owner,
 * transport, saved layout or CC access. Caller owns descriptor/text outputs. */
enum {RL_NUMBER,RL_SIGNED,RL_FLOAT,RL_BOOL,RL_TRANSPOSE,RL_ATTENUATION,RL_TENTHS,RL_LENGTH,RL_FLAGS};
typedef struct {const char *name,*unit,*group;const char *const *choices;
#ifdef X0X_PARAM_DICTIONARY
const x0x_param_t *choice_param;
#endif
int32_t minimum;uint32_t maximum,lanes;uint16_t pattern,block,step,ordinal;uint8_t type,mask;} review_label;
static review_label rl_empty(void){review_label l={0};l.group="Review";l.maximum=127;l.pattern=l.block=l.step=65535;l.mask=1;return l;}
static void rl_param_choices(review_label *l,const x0x_param_t *p){
#ifdef X0X_PARAM_DICTIONARY
 l->choice_param=p;l->choices=0;
#else
 l->choices=xp_legacy_names(p);
#endif
}
static int rl_has_choices(const review_label *l){
#ifdef X0X_PARAM_DICTIONARY
 if(l->choice_param)return xp_has_names(l->choice_param);
#endif
 return l->choices!=0;
}
static const char *rl_choice(const review_label *l,unsigned value){
#ifdef X0X_PARAM_DICTIONARY
 if(l->choice_param)return xp_choice(l->choice_param,value);
#endif
 return l->choices[value];
}
static void rl_param(review_label *l,const x0x_param_t *p){l->name=xp_name(p);l->maximum=xp_max(p);rl_param_choices(l,p);}
static int rl_special(unsigned c,review_label *l){
 if(c>=SX_RECORDS)return 0;const sx_node *n=&sx_nodes[c];l->lanes=LOCK_NODE_LANES(n);l->pattern=SX_NODE_PATTERN(n);
 if(c<24){unsigned f=c%12;l->group=f<4?"Engine":f<7?"Octave fold":"Arpeggiator";static const char *const names[]={"Engine","Phase wave","Phase shape","Phase envelope","Octave fold","Fold low note","Fold high note","Arpeggiator","Arp note","Arp note","Arp note","Arp note"};static const char *const engines[]={"303","PHASE"};static const char *const waves[]={"SAW","SQUARE","PULSE","DBL SINE","SAW PLS","RES SAW","RES TRI","RES TRAP"};l->name=names[f];
  if(f==0){l->maximum=1;l->choices=engines;}else if(f==1){l->maximum=7;l->choices=waves;}else if(f==3)l->maximum=15;else if(f==4||f==7){l->type=RL_BOOL;l->maximum=1;}else if(f==5||f==6||f>=8){l->unit="MIDI";if(f>=8)l->ordinal=(uint16_t)(f-7);}return 1;
 }
 if(c<179){unsigned h=c-24;if(h<39){l->group="Hybrid kick";const x0x_param_t *v=engine_kick_param(h);if(!v)return 0;rl_param(l,v);return 1;}unsigned f=(h-39)%MOD_FIELDS;l->group=f<9?"LFO":f<18?"Modulation route":"Pattern envelope";if((f<9&&f&&(f-1)%4!=1&&(f-1)%4!=3)||(f>=9&&f<18&&(f-9)%3!=2)||f==19)rl_param_choices(l,mod_ui_desc(f,0));
  if(!f){l->name="Modulation";l->type=RL_BOOL;l->maximum=1;}
  else if(f<9){static const char *const names[]={"LFO wave","LFO rate","LFO sync","LFO retrigger"};unsigned k=(f-1)%4;l->name=names[k];l->ordinal=(uint16_t)(1+(f-1)/4);l->maximum=k==0?2:k==1?20000:k==2?8:1;if(k==1){l->minimum=20;l->unit="mHz";}if(k==3)l->type=RL_BOOL;}
  else if(f<18){unsigned k=(f-9)%3;static const char *const names[]={"Route source","Route destination","Route depth"};l->name=names[k];l->ordinal=(uint16_t)(1+(f-9)/3);l->maximum=k==0?2:k==1?MOD_DESTS-1:127;if(k==2){l->type=RL_SIGNED;l->minimum=-127;}}
  else {static const char *const names[]={"Pattern envelope","Pattern mode","Pattern length","Env cutoff","Env resonance","Env attack","Env decay","Env depth"};if(f<26)l->name=names[f-18];else{l->name="Envelope step";l->ordinal=(uint16_t)(f-25);}if(f==18){l->type=RL_BOOL;l->maximum=1;}else if(f==19)l->maximum=1;else if(f==20){l->type=RL_LENGTH;l->minimum=16;l->maximum=32;l->unit="steps";}else if(f==21){l->minimum=30;l->maximum=10000;l->unit="Hz";}else if(f==23){l->minimum=1;l->maximum=2000;l->unit="ms";}else if(f==24){l->minimum=5;l->maximum=8000;l->unit="ms";}else if(f==25){l->maximum=6;l->unit="octaves";}}
  return 1;
 }
 if(c<353){unsigned f=c-179;l->group=f<6?"Note constraints":f<14?"Arrangement":"Pattern";if(f<6){static const char *const names[]={"Note constraints","Lowest note","Highest note","Note capacity","Selection policy","Constraint seed"};l->name=names[f];l->maximum=f==0?1:f<3?127:f==3?3:f==4?2:0xffffffffu;if(f==0)l->type=RL_BOOL;if(f==1||f==2)l->unit="MIDI";if(f==3){l->minimum=1;l->unit="voices";}if(f==4)rl_param_choices(l,nc_ui_desc(4,0));return 1;}
  if(f<14){static const char *const names[]={"Key","Scale","Follow mode","Bass low note","Bass high note","Follow mode","Bass low note","Bass high note"};l->name=names[f-6];l->maximum=f==6?11:f==7?9:(f-8)%3==0?3:127;if(f==6)l->choices=ROOT_N;if(f==7){static const char *const scales[]={"IONIAN","DORIAN","PHRYGIAN","LYDIAN","MIXOLYDIAN","AEOLIAN","LOCRIAN","MAJ PENT","MIN PENT","CHROMATIC"};l->choices=scales;}if(f>=8&&(f-8)%3==0){static const char *const follow[]={"OFF","ROOT","CHORD","SCALE"};l->choices=follow;}if(f>=8&&(f-8)%3)l->unit="MIDI";return 1;}
  unsigned k=(f-14)%5;l->name=k==0?"Swing":k&1u?"Direction":"Transpose";l->maximum=k==0?100:k&1u?3:48;if(!k)l->unit="%";else if(k&1u)l->choices=DIR_N;else{l->type=RL_TRANSPOSE;l->unit="st";}return 1;
 }
 if(c==353){l->group="Global";l->name="Tempo";l->type=RL_FLOAT;l->unit="BPM";l->minimum=20;l->maximum=300;return 1;}
 l->group="Timing";unsigned t=c-354;if(t>=TP_CONTROLS)return 0;l->maximum=tp_max(t);
 if(t==96){l->name="Sync rate mode";l->choices=SYNC_MODE_N;}
 else{static const char *const names[]={"Rate family","Rate boundary","CC hysteresis","Local rate mode"};l->name=names[t%4];l->choices=t%4==0?RATE_FAMILY_N:t%4==1?RATE_BOUNDARY_N:t%4==3?SYNC_LOCAL_N:0;}
 return 1;
}
static int rl_extended(unsigned c,review_label *l){
 if(c>=MX_RECORDS)return 0;const mx_node *n=&mx_nodes[c];l->lanes=MX_NODE_LANES(n);l->pattern=MX_NODE_PATTERN(n);
 if(c<267){EP_METADATA_LOCAL(m,c);l->group=m->target==T_FX?"Effects":m->target==T_MST?"Master":m->target==T_MIX?"Mixer":m->target==T_303?"Synth":"Voice";const x0x_param_t *v=engine_param(m->target,m->voice,m->index);if(!v)return 0;rl_param(l,v);return 1;}
 if(c<483){l->group="Sound strip";unsigned f=(c-267)%9;static const char *const names[]={"High-pass cutoff","Low-pass cutoff","Boost","Ceiling","Release","Sound strip","High-pass filter","Low-pass filter","Limiter"};l->name=names[f];l->minimum=(int32_t)sp_min(f);l->maximum=sp_max(f);if(f<2)l->unit="Hz";else if(f==2)l->unit="dB";else if(f==3){l->type=RL_ATTENUATION;l->unit="dBFS";}else if(f==4)l->unit="ms";else{l->type=RL_BOOL;l->mask=MX_NODE_MASK(n);l->maximum=MX_NODE_MASK(n);}return 1;}
 if(c<1059){l->group="Generator";unsigned f=(c-483)%9;l->name=f<8?xp_name(&GEN_P[f]):"Generator seed";l->minimum=f==3?1:0;l->maximum=f<3?100:f==3?3:f==4?11:f==5?TB3PO_NSCALES-1:f==6?4:f==7?16:0xffffffffu;if(f<3)l->unit="%";if(f==4)l->choices=ROOT_N;if(f==5)l->choices=TB3PO_SCALE_NAMES;if(f==7)l->unit="bars";return 1;}
 l->group="Effects";l->name="Tape macro";return 1;
}
POLY_COLD int composition_control_label(unsigned domain,unsigned control,review_label *out){
 if(!out)return VR_INVALID;review_label l=rl_empty();int ok=0;
 if(domain==PD_VOICE&&control<24)ok=rl_special(control,&l);
 else if(domain==PD_HYBRID&&control<HM_CONTROLS)ok=rl_special(24+control,&l);
 else if(domain==PD_NOTE&&control<NP_CONTROLS)ok=rl_special(179+control,&l);
 else if(domain==PD_TIMING&&control<TP_CONTROLS)ok=rl_special(354+control,&l);
 else if(domain==PD_ENGINE&&control<EP_CONTROLS)ok=rl_extended(ep_record(control),&l);
 else if(domain==PD_STRIP&&control<216)ok=rl_extended(267+control,&l);
 else if(domain==PD_GENERATOR&&control<576)ok=rl_extended(483+control,&l);
 else if(domain==PD_TEMPO&&control==0){ok=rl_special(353,&l);l.type=RL_TENTHS;l.minimum=200;l.maximum=3000;}
 else if(domain==PD_PROGRESSION&&control<384){l.group="Arrangement";l.name=control%2?"Block duration":"Chord degree";l.block=(uint16_t)(control/2);l.lanes=control%2?0xffffffu:0xc00000u;l.maximum=control%2?32:7;l.minimum=control%2?1:0;l.unit=control%2?"bars":0;ok=1;}
 else if(domain==PD_CONTENT&&control<32*24){l.group="Sequence";l.name=control%24<22?"Drum rhythm":"Bass notes";l.pattern=(uint16_t)(control/24);l.lanes=1u<<(control%24);l.maximum=64;l.unit="steps";ok=1;}
 if(!ok||!l.name)return VR_INVALID;*out=l;return VR_OK;
}
POLY_COLD int composition_change_label(const cr_change *c,review_label *out){
 if(!c||!out||c->reserved||c->field||c->value_kind>CR_FLOAT||ud_overlap(c,sizeof *c,out,sizeof *out))return VR_INVALID;review_label l=rl_empty();int ok=0;
 if(c->kind==CR_SPECIAL&&c->record!=353)ok=rl_special(c->record,&l);
 else if(c->kind==CR_EXTENDED)ok=rl_extended(c->record,&l);
 else if(c->kind==CR_GLOBAL){l.group="Arrangement";l.name="Arrangement mode";l.mask=ARR_ENABLED|ARR_EXTENDED|POLY_FLAG;l.maximum=l.mask;l.type=RL_FLAGS;l.lanes=0xffffffu;ok=1;}
 else if(c->kind==CR_DEGREE||c->kind==CR_DURATION){if(c->block<192&&composition_control_label(PD_PROGRESSION,c->block*2+(c->kind==CR_DURATION),&l)==VR_OK)ok=1;}
 else if(c->kind==CR_TEMPO_LIVE||c->kind==CR_TEMPO_SAVED){ok=rl_special(353,&l);if(c->kind==CR_TEMPO_SAVED){l.type=RL_TENTHS;l.minimum=200;l.maximum=3000;l.name="Saved tempo";}}
 else if(c->kind>=CR_DRUM_HIT&&c->kind<=CR_BASS_SLIDE){if(c->pattern>=32||c->step>=64||!c->lanes||(c->lanes&(c->lanes-1))||(c->lanes&~0xffffffu))return VR_INVALID;unsigned lane=0;while(!(c->lanes&(1u<<lane)))lane++;if((c->kind==CR_DRUM_HIT)!=(lane<22))return VR_INVALID;l.group="Sequence";static const char *const names[]={"Hit","Note","Gate","Accent","Slide"};static const char *const gates[]={"REST","NOTE","TIE"};l.name=names[c->kind-CR_DRUM_HIT];l.pattern=c->pattern;l.step=c->step;l.lanes=c->lanes;if(c->kind==CR_BASS_NOTE)l.unit="MIDI";else if(c->kind==CR_BASS_GATE){l.maximum=2;l.choices=gates;}else{l.maximum=1;l.type=RL_BOOL;}ok=1;}
 if(!ok||l.lanes!=c->lanes||l.pattern!=c->pattern||l.block!=c->block||l.step!=c->step)return VR_INVALID;*out=l;return VR_OK;
}
/* Appended detail IDs refine existing read-only records; zero stays generic. */
typedef struct {const char *name,*reason;uint32_t lanes;} rl_fault;
static POLY_COLD int rl_final_detail(const pd_event *e,review_label *label,const char **text){
 if(e->domain!=PD_FINAL||!e->detail)return 0;
 static const rl_fault schema[]={
  {"Saved synth settings","Invalid saved synth settings",0xc00000u},
  {"Musical settings","Invalid saved musical settings",0xffffffu},
  {"Phase settings","Invalid Phase settings",0xc00000u},
  {"Hybrid kick settings","Invalid hybrid kick settings",1u<<11},
  {"Song arrangement","Invalid song arrangement",0xffffffu}};
 static const rl_fault locked[]={
  {"System settings","System settings are protected",0xffffffu},
  {"Synth lock map","Synth locks must be preserved",0xc00000u},
  {"Note constraint locks","Note locks must be preserved",0xc00000u}};
 static const rl_fault poly[]={
  {"Polymetric mode","Polymetric mode is required",0xffffffu},
  {"Synchronized rates","Synchronized rates are required",0xffffffu},
  {"Lane timing","Invalid lane timing",0xffffffu}};
 static const rl_fault admission[]={
  {"Synth voices","Synth voices are busy",0xc00000u},
  {"Kick voice","Kick voice is busy",1u<<11},
  {"Synth settings","Synth settings do not match",0xc00000u},
  {"Modulation / sample","Modulation or sample owner is busy",0xffffffu},
  {"Note settings","Note settings owner is busy",0xc00000u},
  {"Timing","Timing owner is busy",0xffffffu},
  {"Tempo","Tempo owner is busy",0xffffffu}};
 static const rl_fault recipe[]={
  {"Recipe version","Unsupported recipe version",0xffffffu},
  {"Change budget","Invalid change budget",0xffffffu},
  {"Settings domains","Invalid settings domains",0xffffffu},
  {"Strip fields","Invalid strip field selection",0xffffffu},
  {"Generator fields","Invalid generator field selection",0xffffffu},
  {"Progression fields","Invalid progression field selection",0xffffffu},
  {"Reserved recipe data","Reserved recipe data must be zero",0xffffffu},
  {"Note recipe","Invalid note recipe",0xffffffu},
  {"Timing recipe","Invalid timing recipe",0xffffffu},
  {"Voice recipe","Invalid voice recipe",0xffffffu},
  {"Hybrid recipe","Invalid hybrid recipe",0xffffffu},
  {"Engine recipe","Invalid engine recipe",0xffffffu},
  {"Tempo recipe","Invalid tempo recipe",0xffffffu},
  {"Strip recipe","Invalid strip recipe",0xffffffu},
  {"Generator recipe","Invalid generator recipe",0xffffffu},
  {"Progression recipe","Invalid progression recipe",0xffffffu},
  {"Domain selection","Domains and selected fields must agree",0xffffffu}};
 static const rl_fault source[]={
  {"Lock hierarchy","Invalid saved lock hierarchy",0xffffffu},
  {"Saved synth settings","Invalid saved synth settings",0xffffffu},
  {"Musical settings","Invalid saved musical settings",0xffffffu},
  {"Song arrangement","Invalid song arrangement",0xffffffu}};
 static const rl_fault owner_input[]={
  {"Engine snapshot","Engine snapshot is required",0xffffffu},
  {"Strip snapshot","Strip snapshot is required",0xffffffu},
  {"Tempo snapshot","Valid tempo snapshot is required",0xffffffu}};
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 static const rl_fault outer[]={
  {"Scope rights","Invalid shared-setting rights",0xffffffu},
  {"Content domains","Invalid content domains",0xffffffu},
  {"Reserved scope A","Reserved scope byte A must be zero",0xffffffu},
  {"Reserved scope B","Reserved scope byte B must be zero",0xffffffu}};
 static const rl_fault content[]={
  {"Content budget","Invalid content change budget",0xffffffu},
  {"Content flags","Invalid content scope flags",0xffffffu},
  {"Content lanes","Invalid content lane mask",0xffffffu},
  {"Content note mode","Invalid note generation mode",0xc00000u},
  {"Bass generation","Invalid bass generation mode",0xc00000u},
  {"Content amount","Invalid note generation amount",0xc00000u},
  {"Content key lock","Invalid forced-key setting",0xc00000u},
  {"Reserved content","Reserved content data must be zero",0xffffffu},
  {"Block selection","Explicit blocks conflict with all-block scope",0xffffffu},
  {"Block selection","Selected block is outside the song",0xffffffu}};
 static const rl_fault drum[]={
  {"Drum density","Drum density exceeds one hundred",0},
  {"Drum positions","Invalid drum position policy",0},
  {"Drum anchor","Invalid drum anchor policy",0},
  {"Reserved drum data","Reserved drum data must be zero",0}};
 if(e->control==PD_FINAL_CONTENT_RECIPE&&e->reason==PD_INVALID&&e->detail>=PD_CONTENT_DRUM_BASE){
  unsigned d=e->detail-PD_CONTENT_DRUM_BASE;if(d>=22u*4u)return -1;const rl_fault *f=&drum[d%4];if(label){label->name=f->name;label->lanes=1u<<(d/4);}if(text)*text=f->reason;return 1;
 }
#endif
 const rl_fault *table=0;unsigned count=0;
 if(e->control==PD_FINAL_SCHEMA&&e->reason==PD_INVALID){table=schema;count=5;}
 else if(e->control==PD_FINAL_LOCK_IMAGE&&e->reason==PD_LOCKED){table=locked;count=3;}
 else if(e->control==PD_FINAL_POLY&&e->reason==PD_CONTEXT){table=poly;count=3;}
 else if(e->control==PD_FINAL_ADMISSION&&e->reason==PD_BUSY){table=admission;count=7;}
 else if(e->control==PD_FINAL_RECIPE&&e->reason==PD_INVALID){table=recipe;count=17;}
 else if(e->control==PD_FINAL_SOURCE&&e->reason==PD_INVALID){table=source;count=4;}
 else if(e->control==PD_FINAL_OWNER_INPUT&&e->reason==PD_CONTEXT){table=owner_input;count=3;}
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if(e->control==PD_FINAL_OUTER_RECIPE&&e->reason==PD_INVALID){table=outer;count=4;}
 else if(e->control==PD_FINAL_CONTENT_RECIPE&&e->reason==PD_INVALID){table=content;count=10;}
#endif
 if(!table)return 0;if(e->detail>count)return -1;const rl_fault *f=&table[e->detail-1];
 if(label){label->name=f->name;label->lanes=f->lanes;}if(text)*text=f->reason;return 1;
}
POLY_COLD int composition_diagnostic_label(const pd_event *e,review_label *out){
 if(!e||!out||e->reason<1||e->reason>=PD_REASONS||ud_overlap(e,sizeof *e,out,sizeof *out))return VR_INVALID;review_label l=rl_empty();int rc=VR_INVALID;int precise=rl_final_detail(e,&l,0);if(precise<0)return VR_INVALID;
 if(precise)rc=VR_OK;
 else if(e->domain!=PD_FINAL)rc=composition_control_label(e->domain,e->control,&l);
 else if(e->reason==PD_SCOPE){if(e->detail==PD_OWNER_SPECIAL)rc=rl_special(e->control,&l)?VR_OK:VR_INVALID;else if(e->detail==PD_OWNER_EXTENDED)rc=rl_extended(e->control,&l)?VR_OK:VR_INVALID;else if(e->detail==PD_OWNER_PROGRESSION)rc=composition_control_label(PD_PROGRESSION,e->control,&l);else if(e->detail==PD_OWNER_TEMPO)rc=composition_control_label(PD_TEMPO,0,&l);else if(e->detail==PD_OWNER_GLOBAL&&e->control==0){l.group="Arrangement";l.name="Arrangement mode";l.lanes=0xffffffu;rc=VR_OK;}}
 else if(e->control==PD_FINAL_ADMISSION){static const char *const names[]={"Synth voices","Kick voice","Synth settings","Modulation / sample","Note settings","Timing","Tempo"};if(e->detail>=1&&e->detail<=7){l.name=names[e->detail-1];l.lanes=0xffffffu;rc=VR_OK;}}
 else if(e->control==PD_FINAL_SCHEMA||e->control==PD_FINAL_LOCK_IMAGE||e->control==PD_FINAL_POLY||e->control==PD_FINAL_RECIPE||e->control==PD_FINAL_SOURCE||e->control==PD_FINAL_OWNER_INPUT||e->control==65535){l.name=e->control==PD_FINAL_LOCK_IMAGE?"Protected settings":e->control==PD_FINAL_POLY?"Polymetric timing":"Proposal";l.lanes=0xffffffu;rc=VR_OK;}
 else if(e->control<3){l.name="Protected notes / steps";l.lanes=e->control<2?1u<<(22+e->control):0xc00000u;rc=VR_OK;}
 else if(e->control<11)rc=composition_control_label(PD_VOICE,((e->control-3)/4)*12+8+(e->control-3)%4,&l);
 if(rc!=VR_OK)return rc;if(e->pattern!=65535&&e->pattern!=l.pattern)return VR_INVALID;if(e->block!=65535&&e->block!=255&&e->block>=192)return VR_INVALID;if(l.block!=65535&&e->block!=l.block)return VR_INVALID;l.block=e->block==255?65535:e->block;*out=l;return VR_OK;
}
POLY_COLD const char *composition_owner_label(uint32_t lanes){
 if(lanes==0xffffffu)return "All lanes";if(lanes==0xc00000u)return "Both synths";if(lanes==0x7ffu)return "909 kit";if(lanes==0x3ff800u)return "808 kit";if(lanes==0x3fffffu)return "Both drum kits";if(!lanes||(lanes&~0xffffffu))return 0;if(lanes&(lanes-1))return "Shared lanes";unsigned lane=0;while(!(lanes&(1u<<lane)))lane++;return lane<22?COPY_SCOPE_N[lane+1]:PART_N[PART_303A+lane-22];
}
static char *rl_uint(char *out,uint32_t v){char rev[10];unsigned n=0;do{rev[n++]=(char)('0'+v%10);v/=10;}while(v);while(n)*out++=rev[--n];*out=0;return out;}
POLY_COLD int composition_review_value(const review_label *l,uint32_t value,char *out,unsigned capacity){
 if(!l||!out||!capacity||l->type>RL_FLAGS||ud_overlap(l,sizeof *l,out,capacity))return VR_INVALID;char text[48],*end=text;
 if(l->type==RL_FLOAT){float f;memcpy(&f,&value,4);if(!(f>=(float)l->minimum&&f<=(float)l->maximum))return VR_INVALID;uint32_t whole=(uint32_t)f,part=(uint32_t)((f-(float)whole)*1000000.0f+0.5f);if(part==1000000u){whole++;part=0;}end=rl_uint(end,whole);if(part){*end++='.';uint32_t divisor=100000;for(unsigned i=0;i<6;i++){*end++=(char)('0'+part/divisor);part%=divisor;divisor/=10;}while(end[-1]=='0')end--;*end=0;}}
 else if(l->type==RL_SIGNED){int32_t signed_value=(int32_t)value;if(signed_value<l->minimum||signed_value>(int32_t)l->maximum)return VR_INVALID;if(signed_value<0)*end++='-';end=rl_uint(end,signed_value<0?0u-value:value);}
 else {if(value<(uint32_t)l->minimum||value>l->maximum)return VR_INVALID;
  if(l->type==RL_BOOL){if(!l->mask||(value&&value!=l->mask))return VR_INVALID;end=put_s(end,value?"ON":"OFF");}
  else if(rl_has_choices(l))end=put_s(end,rl_choice(l,value));
  else if(l->type==RL_TRANSPOSE){if(value<24)*end++='-';end=rl_uint(end,value<24?24-value:value-24);}
  else if(l->type==RL_ATTENUATION){if(value)*end++='-';end=rl_uint(end,value);}
  else if(l->type==RL_FLAGS){if(value&~l->mask)return VR_INVALID;end=put_s(end,"Song ");end=put_s(end,value&ARR_ENABLED?"ON":"OFF");end=put_s(end,", extended ");end=put_s(end,value&ARR_EXTENDED?"ON":"OFF");end=put_s(end,", polymetric ");end=put_s(end,value&POLY_FLAG?"ON":"OFF");}
  else if(l->type==RL_TENTHS){end=rl_uint(end,value/10);if(value%10){*end++='.';*end++=(char)('0'+value%10);*end=0;}}
  else {if(l->type==RL_LENGTH&&value!=16&&value!=32)return VR_INVALID;end=rl_uint(end,value);}
 }
 if(l->unit){if(l->unit[0]!='%')*end++=' ';end=put_s(end,l->unit);}unsigned bytes=(unsigned)(end-text)+1;if(bytes>capacity)return VR_FULL;memcpy(out,text,bytes);return VR_OK;
}
POLY_COLD int composition_reason_part(const pd_event *e,unsigned index,const char **out,unsigned *total){
 if(!e||!out||!total||e->domain<1||e->domain>PD_FINAL||e->reason<1||e->reason>=PD_REASONS||ud_overlap(e,sizeof *e,out,sizeof *out)||ud_overlap(e,sizeof *e,total,sizeof *total)||ud_overlap(out,sizeof *out,total,sizeof *total))return VR_INVALID;
 static const char *const reasons[]={"","Protected by a lock","Excluded by settings","Change limit reached","Unavailable","Owner busy","No permitted alternative","Proposed change","Unchanged","Invalid setting","Outside selected scope","Incompatible context"};
 static const char *const causes[]={"Invalid value","Locked companion control","Protected notes / steps","Modulation level limit","Sample unavailable","Overlapping macro controls","Outside note range","Outside key","No alternative","Pitch context conflict"};
 unsigned count=1;const char *message=reasons[e->reason];if(rl_final_detail(e,0,&message)<0)return VR_INVALID;if(e->reason==PD_CONFLICT&&e->detail){if(e->detail&~1023u)return VR_INVALID;count=0;for(unsigned bit=0;bit<10;bit++)if(e->detail&(1u<<bit)){if(count==index)message=causes[bit];count++;}}
 if(index>=count)return VR_INVALID;*out=message;*total=count;return VR_OK;
}
