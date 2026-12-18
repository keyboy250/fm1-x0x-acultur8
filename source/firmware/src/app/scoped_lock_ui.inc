/* SPDX-License-Identifier: GPL-3.0-only */
static uint8_t lock_target[5] X0X_POOL; /* pattern,bass,explicit block,scope,step */
static int ui_scoped_lock_set_checked(unsigned kind,unsigned index,unsigned a,unsigned b,unsigned value,int reset_panel);
static unsigned sl_ui_node(void){
 unsigned slot=lock_target[0]*2u+lock_target[1];
 switch(lock_target[3]){case 0:return 0;case 1:return 1u+lock_target[2];case 2:return 193u+lock_target[0];case 3:return 225u+slot;case 4:return 289u+slot;case 5:return 353u+slot*2u;default:return 354u+slot*2u;}
}
static int sl_ui_available(unsigned field){return !((field==5&&lock_target[3]==6)||(field==6&&lock_target[3]==5));}
static const x0x_param_t *sl_ui_desc(unsigned field){
 static const char *const synth[]={"SYNTH 1","SYNTH 2"},*const scope[]={"COMP","BLOCK","PATTERN","LANE","MODULE","NOTE PAR","SEED PAR"},*const reason[]={"OK","INVALID","EMPTY","LOCKED"};
 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{154,164},{3526,22},{275,111},{3484,183},{1253,191},{1088,14},{1118,14},{952,14},{1008,27},{1128,14},{1294,14},{1303,14},{948,14},{1756,42},{1028,159},{1429,167},{1231,167},{3370,200},{1285,200},{1796,14}};
#else
x0x_param_t p[]={
  {"PATTERN",31,0,0},{"SYNTH",1,0,synth},{"BLOCK",191,0,0},{"SCOPE",6,0,scope},{"STEP",63,0,0},
  {"NOTE LOCK",1,0,ONOFF_N},{"SEED LOCK",1,0,ONOFF_N},{"WHOLE",1,0,ONOFF_N},{"KEY/SCALE",1,1,ONOFF_N},
  {"STEP LOCK",1,0,ONOFF_N},{"EFF NOTE",1,0,ONOFF_N},{"EFF SEED",1,0,ONOFF_N},{"EFF WHOLE",1,0,ONOFF_N},
  {"NOTE RO",127,0,0},{"LAST AUTO",3,0,reason},{"ORIGIN P",32,0,0},{"ACTIVE P",32,0,0},{"LOCAL",7,0,0},{"EFF MASK",7,0,0},{"PLAYING",1,0,ONOFF_N}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t unavailable={4137,1};
#else
x0x_param_t unavailable={"N/A",0,0,0};
#endif

 if(field>=sizeof p/sizeof *p)return 0;return sl_ui_available(field)?&p[field]:&unavailable;
}
static unsigned sl_ui_effective(void){
 sg_lock path[6];if(!sl_path(&proj.synth.locks,lock_target[2],lock_target[0],lock_target[1],path))return 0;
 unsigned fields=0;for(unsigned i=0;i<6;i++)fields|=path[i].fields;return fields;
}
static int sl_ui_value(unsigned field){
 if(field<5)return lock_target[field];if(!sl_valid(&proj.synth.locks))return 0;
 unsigned local=sl_get_node(&proj.synth.locks,sl_ui_node()),slot=lock_target[0]*2u+lock_target[1],step=lock_target[4];
 if(field<8)return sl_ui_available(field)?(local>>(field-5))&1u:0;
 if(field==8)return proj.synth.locks.key_scale_lock;
 unsigned bit=(proj.synth.locks.step[slot][step>>3]>>(step&7))&1u,fields=sl_ui_effective();
 switch(field){case 9:return bit;case 10:return !!((fields&(SG_NOTES|SG_SCOPE))||bit);case 11:return !!(fields&(SG_SEED|SG_SCOPE));case 12:return !!(fields&SG_SCOPE);case 13:return proj.pat[lock_target[0]].bass[lock_target[1]].step[step].note;case 14:return engine_generation_status(lock_target[1]);case 15:{int origin=engine_generation_origin(lock_target[1]);return origin==255?0:origin+1;}case 16:return seq.ppat[PART_303A+lock_target[1]]+1;case 17:return local;case 18:return fields;case 19:return seq.playing;default:return 0;}
}
static void sl_ui_set(unsigned field,int value,int reset){
 if(field>=20||field>=10)return;if(mod_ui_owned()){say("EDITOR BUSY",0);return;}
 const x0x_param_t *d=sl_ui_desc(field);if(!d)return;if(!sl_ui_available(field)){say("NOT THIS PARAMETER",0);return;}
 if(reset)value=xp_default(d);if(value<0||value>xp_max(d))return;
 if(field<5){lock_target[field]=(uint8_t)value;return;}
 unsigned kind=0,index=sl_ui_node(),a=0,b=0,v=(unsigned)value;
 if(field<8){unsigned old=sl_get_node(&proj.synth.locks,index),bit=1u<<(field-5);v=(old&~bit)|(value?bit:0);}
 else if(field==8){kind=2;index=0;}
 else{kind=1;index=lock_target[0];a=lock_target[1];b=lock_target[4];}
 int rc=ui_scoped_lock_set_checked(kind,index,a,b,v,reset);
 if(rc!=VR_OK)say(rc==VR_PROTECTED?"PROJECT PROTECTED":rc==VR_INVALID?"INVALID LOCK FIELD":"STOP / RELEASE TO EDIT",0);
}
