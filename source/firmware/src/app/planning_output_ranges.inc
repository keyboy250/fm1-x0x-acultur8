/* Borrowed domain inputs and disjoint output spans. Callers capture coherent
 * project/lock state and validate complete owners before any publication. */
static int planning_output_ranges(const project_t *source,const void *locks,unsigned lock_bytes,void *out,unsigned bytes,void *report,unsigned report_bytes){
 if(!report||ud_overlap(report,report_bytes,source,sizeof *source)||ud_overlap(report,report_bytes,locks,lock_bytes))return 0;
 return !out||(!ud_overlap(out,bytes,source,sizeof *source)&&!ud_overlap(out,bytes,locks,lock_bytes)&&!ud_overlap(out,bytes,report,report_bytes));
}
