/* SPDX-License-Identifier: GPL-3.0-only */
static const x0x_param_t *nc_ui_desc(unsigned field,unsigned component){
 static const char *const policy[]={"ROOT","CLOSE","SEEDED"},*const reason[]={"OK","NO CHORD","RANGE","CH COLL","OFFLINE","OUT OFF","CONFIG"};
 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{2384,14},{1366,42},{978,50},{1078,163},{2636,119}};
#else
x0x_param_t p[]={{"ENABLE",1,0,ONOFF_N},{"LOW MIDI",127,0,0},{"HIGH MIDI",127,127,0},{"MAX NOTES",3,3,0},{"POLICY",2,0,policy}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t lock[]={{1724,14},{1357,14},{1048,14},{1348,14},{1058,14},{1068,14}};
#else
x0x_param_t lock[]={{"LOCK ON",1,0,ONOFF_N},{"LOCK LOW",1,0,ONOFF_N},{"LOCK HIGH",1,0,ONOFF_N},{"LOCK CAP",1,0,ONOFF_N},{"LOCK RULE",1,0,ONOFF_N},{"LOCK SEED",1,0,ONOFF_N}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t seed[]={{1892,141},{1900,141},{1908,141},{1916,142}};
#else
x0x_param_t seed[]={{"SEED B1",255,0,0},{"SEED B2",255,0,0},{"SEED B3",255,0,0},{"SEED B4",255,1,0}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t status[]={{3394,161},{1612,105},{2825,186}};
#else
x0x_param_t status[]={{"OWNED",3,0,0},{"CHANNEL",16,0,0},{"STATUS",6,0,reason}};
#endif

 if(field<5)return &p[field];if(field==5)return component<6?&lock[component]:0;if(field==6)return component<4?&seed[component]:0;return field<10?&status[field-7]:0;
}
static int nc_ui_value(unsigned field,unsigned component){
 if((field==5&&component>=6)||(field==6&&component>=4))return 0;
 uint32_t value;if(field<7){if(!engine_pad_constraint_field(field,&value))return 0;if(field==5)return (value>>component)&1u;if(field==6)return (value>>(24u-8u*component))&255u;return (int)value;}
 uint32_t w[14];if(!engine_pad_constraint_snapshot(w))return 0;return field==7?(int)w[13]:field==8?(w[10]<16?(int)w[10]+1:0):(int)(w[11]&63u);
}
static void nc_ui_set(unsigned field,unsigned component,int value,int reset){
 if((field==5&&component>=6)||(field==6&&component>=4))return;
 if(field>=7)return;if(mod_ui_owned()){say("EDITOR BUSY",0);return;}
 uint32_t old,v;if(!engine_pad_constraint_field(field,&old))return;v=(uint32_t)value;
 if(reset){note_constraint_config defaults;nc_defaults(&defaults);nc_field_get(&defaults,field,&v);}
 else if(field==3&&value<1)v=1;
 else if(field==5)v=(old&~(1u<<component))|((uint32_t)value<<component);
 else if(field==6){unsigned shift=24u-8u*component;v=(old&~(255u<<shift))|((uint32_t)value<<shift);}
 if(v==old)return;if(engine_pad_constraint_field_set(field,v))mark_dirty();else say("STOP / DRAIN MIDI", "CHECK RANGE");
}
