#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
/* Read-only native diagnostics. Return VR_OK means a coherent diagnostic page
 * was obtained; planning_status separately says whether the proposal succeeded.
 * Refused-plan witnesses use version2 and can never authorize normal Apply. */
typedef struct {cs_report summary;cx_witness witness;int32_t planning_status;uint32_t total,returned,next,count[PD_REASONS];} cd_page;
static POLY_COLD int cd_readback(const cs_recipe *recipe,const cx_witness *expected,unsigned offset,pd_event *rows,unsigned capacity,cd_page *out,cx_error_info *error){
 if(!recipe||!out||capacity>PD_MAX_ROWS||(capacity&&!rows)||!cx_output(recipe,out,sizeof *out)||(expected&&ud_overlap(out,sizeof *out,expected,sizeof *expected))||(capacity&&(!cx_output(recipe,rows,capacity*sizeof *rows)||ud_overlap(rows,capacity*sizeof *rows,out,sizeof *out)||(expected&&ud_overlap(rows,capacity*sizeof *rows,expected,sizeof *expected)))))return VR_INVALID;
 if(ud_overlap(recipe,sizeof *recipe,cv_px,sizeof cv_px)||(expected&&ud_overlap(expected,sizeof *expected,cv_px,sizeof cv_px))||(error&&(!cx_output(recipe,error,sizeof *error)||ud_overlap(error,sizeof *error,out,sizeof *out)||(expected&&ud_overlap(error,sizeof *error,expected,sizeof *expected))||(capacity&&ud_overlap(error,sizeof *error,rows,capacity*sizeof *rows)))))return VR_INVALID;
 cx_error_info failure={CX_ERROR_VERSION,VR_OK,0,0};
 pd_event staged[PD_MAX_ROWS];pd_trace trace={0};trace.rows=staged;trace.offset=offset;trace.capacity=capacity;cx_diagnostic diagnostic={&trace,VR_OK,&failure};cd_page page;
 int rc=cx_run_mode(recipe,expected,&page.summary,&page.witness,0,0,&diagnostic);if(rc!=VR_OK){if(error){failure.status=rc;if(!failure.stage){failure.stage=CX_ERROR_ARGUMENT;failure.detail=1;}*error=failure;}return rc;}
 if(offset>trace.total)return VR_INVALID;
 page.planning_status=diagnostic.planning_status;page.total=trace.total;page.returned=trace.total-offset;if(page.returned>capacity)page.returned=capacity;page.next=offset+page.returned;memcpy(page.count,trace.count,sizeof page.count);
 if(page.returned)memcpy(rows,staged,page.returned*sizeof *rows);*out=page;if(error)*error=failure;return VR_OK;
}

POLY_COLD int ui_composition_diagnostic_page(const cs_recipe *recipe,const cx_witness *expected,unsigned offset,pd_event *rows,unsigned capacity,cd_page *out){return cd_readback(recipe,expected,offset,rows,capacity,out,0);}
POLY_COLD int ui_composition_diagnostic_readback(const cs_recipe *recipe,const cx_witness *expected,unsigned offset,pd_event *rows,unsigned capacity,cd_page *out,cx_error_info *error){if(!error)return VR_INVALID;return cd_readback(recipe,expected,offset,rows,capacity,out,error);}

#else
/* Read-only native diagnostics. Return VR_OK means a coherent diagnostic page
 * was obtained; planning_status separately says whether the proposal succeeded.
 * Refused-plan witnesses use version2 and can never authorize normal Apply. */
typedef struct {cs_report summary;cx_witness witness;int32_t planning_status;uint32_t total,returned,next,count[PD_REASONS];} cd_page;
POLY_COLD int ui_composition_diagnostic_page(const cs_recipe *recipe,const cx_witness *expected,unsigned offset,pd_event *rows,unsigned capacity,cd_page *out){
 if(!recipe||!out||capacity>PD_MAX_ROWS||(capacity&&!rows)||!cx_output(recipe,out,sizeof *out)||(expected&&ud_overlap(out,sizeof *out,expected,sizeof *expected))||(capacity&&(!cx_output(recipe,rows,capacity*sizeof *rows)||ud_overlap(rows,capacity*sizeof *rows,out,sizeof *out)||(expected&&ud_overlap(rows,capacity*sizeof *rows,expected,sizeof *expected)))))return VR_INVALID;
 pd_event staged[PD_MAX_ROWS];pd_trace trace={0};trace.rows=staged;trace.offset=offset;trace.capacity=capacity;cx_diagnostic diagnostic={&trace,VR_OK};cd_page page;
 int rc=cx_run_mode(recipe,expected,&page.summary,&page.witness,0,0,&diagnostic);if(rc!=VR_OK)return rc;
 if(offset>trace.total)return VR_INVALID;
 page.planning_status=diagnostic.planning_status;page.total=trace.total;page.returned=trace.total-offset;if(page.returned>capacity)page.returned=capacity;page.next=offset+page.returned;memcpy(page.count,trace.count,sizeof page.count);
 if(page.returned)memcpy(rows,staged,page.returned*sizeof *rows);*out=page;return VR_OK;
}

#endif
