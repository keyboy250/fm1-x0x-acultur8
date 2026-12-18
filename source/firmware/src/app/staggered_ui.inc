/* SPDX-License-Identifier: GPL-3.0-only */
static int sm_control_set(unsigned p,unsigned voice,unsigned field,unsigned value){
 if(p>=32||voice<22||voice>=24||field>=SM_FIELDS||value>stg_max(field)||seq.transport_stage||seq.transport_hold||ui_saves_held()||project_write_protected()||external_edit||ui.overlay==O_ASK)return 0;
 unsigned b=voice-22;uint32_t irq=plat_control_enter();
 int ok=field==SM_RESET?1:stg_set(&proj.pat[p],b,field,value);
 if(ok&&((field==SM_RESET&&value)||field==SM_ENABLE||field==SM_PERIOD||field==SM_ORDER)&&seq.ppat[TRK_BASS0+b]==p)seq.stagger_owner[b]=255;
 plat_control_leave(irq);if(ok&&field!=SM_RESET)mark_dirty();return ok;
}
static const char *sm_ui_name(unsigned f){static const char *const names[]={"MUTATE ON","EVERY BARS","RHYTHM AMT","NOTES AMT","ORDER","RESET"};return f<SM_FIELDS?names[f]:"";}
static const x0x_param_t *sm_ui_desc(unsigned f){
 static const char *const order[]={"RHY / NOTES","NOTES / RHY"},*const bars[]={"1","2","4","8","16","32"},*const amount[]={"0%","5%","10%","15%","25%","40%","60%","100%"},*const toggle[]={"OFF","ON"};
#ifdef X0X_PARAM_DICTIONARY
 static xp_dynamic_t d={{0,255},0,0,0};
#else
 static x0x_param_t d={"",0,0,0};
#endif
 d.max=(uint8_t)stg_max(f);d.def=0;d.names=f==SM_PERIOD?bars:f==SM_RHYTHM||f==SM_NOTES?amount:f==SM_ORDER?order:toggle;
#ifdef X0X_PARAM_DICTIONARY
 return &d.base;
#else
 return &d;
#endif
}
