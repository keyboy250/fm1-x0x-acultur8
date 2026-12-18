#ifdef X0X_COMPOSITION_ERROR_CLIENTS
typedef struct {cr_change *rows;cr_page *page;unsigned offset,capacity;} cr_context;
static int cr_finalize(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,void *opaque){
 cr_context *c=opaque;cp_inputs in={{&proj,&specialised_hierarchy_live,wider_lock_plane},capture->engine,capture->strip,&capture->tempo,capture->sample};
 return composition_result_page(&in,candidate,report,c->offset,c->rows,c->capacity,c->page);
}
static POLY_COLD int cr_readback(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,unsigned offset,cr_change *rows,unsigned capacity,cr_page *page,cx_error_info *error){
 unsigned bytes=capacity*sizeof *rows;
 if(!recipe||!expected||!report||!witness||!page||capacity>CR_PAGE_MAX||(capacity&&!rows)||!cx_output(recipe,page,sizeof *page)||ud_overlap(page,sizeof *page,expected,sizeof *expected)||ud_overlap(page,sizeof *page,report,sizeof *report)||ud_overlap(page,sizeof *page,witness,sizeof *witness)||(capacity&&(!cx_output(recipe,rows,bytes)||ud_overlap(rows,bytes,expected,sizeof *expected)||ud_overlap(rows,bytes,report,sizeof *report)||ud_overlap(rows,bytes,witness,sizeof *witness)||ud_overlap(rows,bytes,page,sizeof *page))))return VR_INVALID;
 if(ud_overlap(recipe,sizeof *recipe,cv_px,sizeof cv_px)||ud_overlap(expected,sizeof *expected,cv_px,sizeof cv_px)||!cx_output(recipe,report,sizeof *report)||!cx_output(recipe,witness,sizeof *witness)||ud_overlap(report,sizeof *report,witness,sizeof *witness)||ud_overlap(report,sizeof *report,expected,sizeof *expected)||ud_overlap(witness,sizeof *witness,expected,sizeof *expected))return VR_INVALID;
 if(error&&(!cx_output(recipe,error,sizeof *error)||ud_overlap(error,sizeof *error,expected,sizeof *expected)||ud_overlap(error,sizeof *error,report,sizeof *report)||ud_overlap(error,sizeof *error,witness,sizeof *witness)||ud_overlap(error,sizeof *error,page,sizeof *page)||(capacity&&ud_overlap(error,sizeof *error,rows,bytes))))return VR_INVALID;
 cx_error_info failure={CX_ERROR_VERSION,VR_OK,0,0};cr_context context={rows,page,offset,capacity};
 int rc=cx_run_error(recipe,expected,report,witness,cr_finalize,&context,0,&failure);
 if(error){failure.status=rc;if(rc!=VR_OK&&!failure.stage){failure.stage=CX_ERROR_ARGUMENT;failure.detail=1;}*error=failure;}return rc;
}

POLY_COLD int ui_composition_result_page(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,unsigned offset,cr_change *rows,unsigned capacity,cr_page *page){return cr_readback(recipe,expected,report,witness,offset,rows,capacity,page,0);}
POLY_COLD int ui_composition_result_readback(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,unsigned offset,cr_change *rows,unsigned capacity,cr_page *page,cx_error_info *error){if(!error)return VR_INVALID;return cr_readback(recipe,expected,report,witness,offset,rows,capacity,page,error);}

#else
typedef struct {cr_change *rows;cr_page *page;unsigned offset,capacity;} cr_context;
static int cr_finalize(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,void *opaque){
 cr_context *c=opaque;cp_inputs in={{&proj,&specialised_hierarchy_live,wider_lock_plane},capture->engine,capture->strip,&capture->tempo,capture->sample};
 return composition_result_page(&in,candidate,report,c->offset,c->rows,c->capacity,c->page);
}
POLY_COLD int ui_composition_result_page(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,unsigned offset,cr_change *rows,unsigned capacity,cr_page *page){
 unsigned bytes=capacity*sizeof *rows;
 if(!recipe||!expected||!report||!witness||!page||capacity>CR_PAGE_MAX||(capacity&&!rows)||!cx_output(recipe,page,sizeof *page)||ud_overlap(page,sizeof *page,expected,sizeof *expected)||ud_overlap(page,sizeof *page,report,sizeof *report)||ud_overlap(page,sizeof *page,witness,sizeof *witness)||(capacity&&(!cx_output(recipe,rows,bytes)||ud_overlap(rows,bytes,expected,sizeof *expected)||ud_overlap(rows,bytes,report,sizeof *report)||ud_overlap(rows,bytes,witness,sizeof *witness)||ud_overlap(rows,bytes,page,sizeof *page))))return VR_INVALID;
 cr_context context={rows,page,offset,capacity};return cx_run(recipe,expected,report,witness,cr_finalize,&context);
}

#endif
