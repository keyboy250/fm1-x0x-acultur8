/* Borrowed immutable inputs for pure planning. The caller owns their lifetime
 * and stable capture; this view allocates no second project or lock plane.
 * Live-owner admission and stale checking belong to the transaction boundary. */
typedef struct {
 const project_t *project;
 const sx_table *hierarchy;
 const uint8_t *wider;
} planning_snapshot;
static int ps_valid(const planning_snapshot *s){return s&&s->project&&s->hierarchy&&s->wider;}
static int ps_output(const planning_snapshot *s,const void *out,unsigned bytes){
 return out&&!ud_overlap(out,bytes,s->project,sizeof *s->project)&&!ud_overlap(out,bytes,s->hierarchy,sizeof *s->hierarchy)&&!ud_overlap(out,bytes,s->wider,ML_BYTES-ML_NOTE_BYTES);
}
static int ps_candidate_outputs(const planning_snapshot *s,project_t *candidate,void *changes,unsigned bytes,void *report,unsigned report_bytes){
 return ps_valid(s)&&ps_output(s,candidate,sizeof *candidate)&&ps_output(s,changes,bytes)&&ps_output(s,report,report_bytes)&&!ud_overlap(candidate,sizeof *candidate,changes,bytes)&&!ud_overlap(candidate,sizeof *candidate,report,report_bytes)&&!ud_overlap(changes,bytes,report,report_bytes);
}
static int ps_lock_path(const planning_snapshot *s,unsigned record,unsigned block){
 if(!ps_valid(s)||!arrangement_song_valid(&s->project->arr.song))return -1;
 sx_context context={&s->project->arr.song.bar[0].pat[0],s->project->arr.song.len,sizeof(song_bar_t)};
 return sx_alias_path(s->hierarchy,record,&context,block);
}
static int ps_step(const planning_snapshot *s,unsigned field,unsigned pattern,unsigned lane,unsigned step){
 unsigned byte,bit;
 if(!ps_valid(s)||lane>=24||!ml_location(field,pattern,lane,step,&byte,&bit))return -1;
 const uint8_t *value=byte<ML_NOTE_BYTES?((const uint8_t *)&s->project->synth.locks.step)+byte:s->wider+byte-ML_NOTE_BYTES;
 return (*value>>bit)&1u;
}
static unsigned ps_modern(const planning_snapshot *s,unsigned pattern,unsigned lane,unsigned kind,unsigned field){
 unsigned id;return mh_index(kind,pattern,lane,field,&id)?mx_raw(&s->hierarchy->base,id):0;
}
