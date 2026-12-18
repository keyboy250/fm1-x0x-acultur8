/* Pure logical candidate readback. Inputs must be a successfully admitted
 * baseline/candidate/report pair. No live project, DSP, queue or I/O access.
 * Pages expose all changed stored steps, including an already hidden tail.
 * Per-control refusal explanations are a separate diagnostic layer; aggregate
 * protected/skipped/conflict/unavailable counts remain in page.summary. */
enum {CR_GLOBAL=1,CR_SPECIAL,CR_EXTENDED,CR_DEGREE,CR_DURATION,CR_TEMPO_LIVE,CR_TEMPO_SAVED,CR_DRUM_HIT,CR_BASS_NOTE,CR_BASS_GATE,CR_BASS_ACCENT,CR_BASS_SLIDE};
enum {CR_UNSIGNED=0,CR_SIGNED=1,CR_FLOAT=2,CR_PAGE_MAX=16};
typedef struct {
 uint32_t before,after,lanes;
 uint16_t record,pattern,block,step;
 uint8_t kind,field,value_kind,reserved;
} cr_change;
typedef struct {cs_report summary;uint32_t total,returned,next,settings_fields,step_fields;} cr_page;
typedef struct {cr_change *rows;unsigned offset,capacity,total,settings,steps;} cr_walk;
typedef char cr_change_size[(sizeof(cr_change)==24)?1:-1];
static void cr_emit(cr_walk *w,unsigned kind,unsigned field,unsigned value_kind,unsigned record,unsigned pattern,unsigned block,unsigned step,uint32_t lanes,uint32_t before,uint32_t after){
 if(before==after)return;unsigned index=w->total++;if(kind>=CR_DRUM_HIT)w->steps++;else w->settings++;
 if(w->rows&&index>=w->offset&&index-w->offset<w->capacity){cr_change c={before,after,lanes,(uint16_t)record,(uint16_t)pattern,(uint16_t)block,(uint16_t)step,(uint8_t)kind,(uint8_t)field,(uint8_t)value_kind,0};w->rows[index-w->offset]=c;}
}
static uint32_t cr_float(float value){uint32_t bits;memcpy(&bits,&value,sizeof bits);return bits;}
static void cr_scan(const cp_inputs *in,const project_t *p,const cs_report *r,cr_walk *w){
 const project_t *a=in->base.project;
 cr_emit(w,CR_GLOBAL,0,CR_UNSIGNED,0,65535,65535,65535,0xffffffu,a->variant.arrangement.flags&(ARR_ENABLED|ARR_EXTENDED|POLY_FLAG),p->variant.arrangement.flags&(ARR_ENABLED|ARR_EXTENDED|POLY_FLAG));
 for(unsigned c=0;c<SX_RECORDS;c++)if(c!=353){const sx_node *n=&sx_nodes[c];cr_emit(w,CR_SPECIAL,0,c>=24&&c<179?CR_SIGNED:CR_UNSIGNED,c,SX_NODE_PATTERN(n),65535,65535,LOCK_NODE_LANES(n),cs_special_value(a,c),cs_special_value(p,c));}
 for(unsigned c=0;c<MX_RECORDS;c++){const mx_node *n=&mx_nodes[c];cr_emit(w,CR_EXTENDED,0,CR_UNSIGNED,c,MX_NODE_PATTERN(n),65535,65535,MX_NODE_LANES(n),cs_extended_value(a,n),cs_extended_value(p,n));}
 for(unsigned b=0;b<a->arr.song.len;b++){
  cr_emit(w,CR_DEGREE,0,CR_UNSIGNED,b,65535,b,65535,0xc00000u,a->variant.arrangement.degree[b]&7u,p->variant.arrangement.degree[b]&7u);
  cr_emit(w,CR_DURATION,0,CR_UNSIGNED,b,65535,b,65535,0xffffffu,1u+(a->arr.song.bar[b].mute>>5)+(a->variant.arrangement.degree[b]&24u),1u+(p->arr.song.bar[b].mute>>5)+(p->variant.arrangement.degree[b]&24u));
 }
 if(r->candidate.settings.tempo_changed){
  cr_emit(w,CR_TEMPO_LIVE,0,CR_FLOAT,353,65535,65535,65535,0xffffffu,cr_float(in->tempo->live),cr_float(r->candidate.settings.tempo_after.live));
  cr_emit(w,CR_TEMPO_SAVED,0,CR_UNSIGNED,353,65535,65535,65535,0xffffffu,in->tempo->saved,r->candidate.settings.tempo_after.saved);
 }
 for(unsigned pattern=0;pattern<32;pattern++)for(unsigned lane=0;lane<24;lane++)for(unsigned step=0;step<64;step++){
  if(lane<22){cr_emit(w,CR_DRUM_HIT,0,CR_UNSIGNED,65535,pattern,65535,step,1u<<lane,sm_get(a->pat[pattern].drum[lane/11].hit[lane%11],step),sm_get(p->pat[pattern].drum[lane/11].hit[lane%11],step));}
  else {const bstep_t *before=&a->pat[pattern].bass[lane-22].step[step],*after=&p->pat[pattern].bass[lane-22].step[step];
   cr_emit(w,CR_BASS_NOTE,0,CR_UNSIGNED,65535,pattern,65535,step,1u<<lane,before->note,after->note);
   cr_emit(w,CR_BASS_GATE,0,CR_UNSIGNED,65535,pattern,65535,step,1u<<lane,before->flags&BS_GATE_MASK,after->flags&BS_GATE_MASK);
   cr_emit(w,CR_BASS_ACCENT,0,CR_UNSIGNED,65535,pattern,65535,step,1u<<lane,!!(before->flags&BS_ACCENT),!!(after->flags&BS_ACCENT));
   cr_emit(w,CR_BASS_SLIDE,0,CR_UNSIGNED,65535,pattern,65535,step,1u<<lane,!!(before->flags&BS_SLIDE),!!(after->flags&BS_SLIDE));
  }
 }
}
static int cr_output(const cp_inputs *in,const project_t *candidate,const cs_report *summary,const void *out,unsigned bytes){return ps_output(&in->base,out,bytes)&&!ud_overlap(out,bytes,in,sizeof *in)&&!ud_overlap(out,bytes,candidate,sizeof *candidate)&&!ud_overlap(out,bytes,summary,sizeof *summary)&&(!in->tempo||!ud_overlap(out,bytes,in->tempo,sizeof *in->tempo))&&(!in->engine_status||!ud_overlap(out,bytes,in->engine_status,EP_CONTROLS))&&(!in->strip_status||!ud_overlap(out,bytes,in->strip_status,24));}
POLY_COLD int composition_result_page(const cp_inputs *in,const project_t *candidate,const cs_report *summary,unsigned offset,cr_change *rows,unsigned capacity,cr_page *out){
 if(!in||!ps_valid(&in->base)||!candidate||!summary||capacity>CR_PAGE_MAX||(capacity&&!rows)||!out||summary->candidate.settings.version!=1||summary->candidate.settings.tempo_changed>1||!arrangement_song_valid(&in->base.project->arr.song)||!arrangement_song_valid(&candidate->arr.song)||(summary->candidate.settings.tempo_changed&&(!in->tempo||!tempo_owner_valid(in->tempo)||!tempo_owner_valid(&summary->candidate.settings.tempo_after)))||!cr_output(in,candidate,summary,out,sizeof *out)||(capacity&&(!cr_output(in,candidate,summary,rows,capacity*sizeof *rows)||ud_overlap(rows,capacity*sizeof *rows,out,sizeof *out))))return VR_INVALID;
 /* No row is written until its index reaches offset. An out-of-range
  * offset therefore leaves every caller output untouched without a second scan. */
 cr_walk count={rows,offset,capacity,0,0,0};cr_scan(in,candidate,summary,&count);if(offset>count.total)return VR_INVALID;
 cr_page page={0};page.summary=*summary;page.total=count.total;page.settings_fields=count.settings;page.step_fields=count.steps;page.returned=count.total-offset;if(page.returned>capacity)page.returned=capacity;page.next=offset+page.returned;
 *out=page;return VR_OK;
}
