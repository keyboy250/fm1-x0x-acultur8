static POLY_COLD uint16_t footer_codes(uint16_t *a,uint16_t *b,uint16_t *c)
{
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(ui.view==V_REVIEW&&ui.overlay==O_NONE&&!ui.help){*a=97;*b=98;*c=99;return C_DIM;}
#endif
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(ui.view==V_RLOCK&&ui.overlay==O_NONE&&!ui.help){*a=100;*b=101;*c=99;return C_DIM;}
#endif
    if(ui.view==V_CNST&&ui.overlay==O_NONE&&!ui.help){*a=100;*b=101;*c=99;return C_DIM;}
#endif
    if(ui.view==V_MOD&&ui.overlay==O_NONE&&!ui.help){*a=100;*b=101;*c=99;return C_DIM;}
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(le_ui_page()&&ui.overlay==O_NONE&&!ui.help){*a=102;*b=ui.view==V_GEN?103:104;*c=105;return C_DIM;}
#endif
    *a = *b = *c = 0;
    if (!any_button) {
        *a = 106;
        return C_GRAY;
    }
    if (ui.overlay == O_ASK) {
        *a = 107;
        *b = 108;
    } else if (ui.overlay == O_LIST) {
        *a = 109;
        *b = 110;
        *c = 98;
    } else if (ui.view == V_HOME) {
        *a = 111;
        *b = 112;
        *c = 113;
    } else if (ui.view == V_SONG) {
        *a = 114;
        *b = 113;
    } else if (ui.view == V_MIX && cur_page() == 0) {
        *a = 115;
        *b = 116;
    } else if (drum_mix_page() >= 0) {
        *a = 117;
        *b = 116;
    } else if (ui.view == V_FX || ui.view == V_MIX) {
        *a = 118;
        *b = 119;
    } else if (ui.view == V_GEN) {
#ifdef X0X_EUCLIDEAN_PROJECT
        if(euclidean_page()){*a=120;*b=121;*c=122;return part_col();}
#endif
        if(capture_page()){*a=123;*b=124;*c=125;return part_col();}
        if((is_drum() && cur_page() && cur_page()!=4) || (is_303() && cur_page()>=3)){*a=126;*b=127;*c=122;return part_col();}
        if(is_drum()){*a=128;*b=129;*c=117;return part_col();}
        if(cur_page()==2){*a=128;*b=129;return part_col();}
        *a = ui.gen_stale[bidx()] ? 130 : 131;
        *b = 132;
        return ui.gen_stale[bidx()] ? C_WHITE : C_AMB;
    } else if (is_drum()) {
        *a = 117;
        *b = 133;
        *c = 116;
    } else if (is_303() && ui.rec) {
        *a = 134;
        *b = 135;
        *c = 136;
    } else if (kbd_on()) {
        *a = 137;
        *b = 138;
        *c = 139;
    } else if (is_303()) {
        *a = 140;
        *b = 141;
        *c = 142;
    } else {
        *a = 143;                /* (1-8 play the slices numbered above) */
        *b = 144;
    }
    return C_DIM;
}
static POLY_COLD uint16_t footer_text(char rows[3][40],const char **a,const char **b,const char **c){
 uint16_t code[3];uint16_t color=footer_codes(code,code+1,code+2);const char **out[3]={a,b,c};
 for(unsigned i=0;i<3;i++){if(code[i]){help_unpack_line(rows[i],code[i]-1);*out[i]=rows[i];}else *out[i]=0;}
 return color;
}
static POLY_COLD uint32_t footer_text_key(const char *a,const char *b,const char *c){
 const char *text[3]={a,b,c};uint32_t hash=2166136261u;
 for(unsigned i=0;i<3;i++){
  if(!text[i])hash=(hash^255u)*16777619u;
  else{const unsigned char *p=(const unsigned char *)text[i];do{hash=(hash^*p)*16777619u;}while(*p++);}
 }
 return hash;
}
