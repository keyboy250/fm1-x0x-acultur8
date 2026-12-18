/* Borrowed source and complete-hierarchy validity captured by the caller.
 * Keep this view usable by the original extended-only engine profile too.
 * Owner availability is a separate immutable readback vector, never inferred
 * from proposed settings. Capture coherence and Apply admission stay external. */
typedef struct {
 const project_t *project;
 const mx_table *hierarchy;
 unsigned hierarchy_bytes;
 int valid;
} ep_source;
static int ep_source_valid(const ep_source *s){return s&&s->project&&s->hierarchy&&s->hierarchy_bytes==HIER_DATA_BYTES&&s->valid&&mx_valid(s->hierarchy);}
static int ep_source_output(const ep_source *s,const void *out,unsigned bytes){
 return out&&!ud_overlap(out,bytes,s->project,sizeof *s->project)&&!ud_overlap(out,bytes,s->hierarchy,s->hierarchy_bytes);
}
