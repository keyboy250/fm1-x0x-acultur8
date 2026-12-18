/* Private caller-owned error receipt, never a proposal or Apply witness. */
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
POLY_COLD const char *composition_capture_error_text(const cx_error_info *e){
 if(!e||e->version!=CX_ERROR_VERSION)return 0;
 if(e->status==VR_OK)return !e->stage&&!e->detail?"Capture complete":0;
 static const char *const admission[]={
  "Step-lock storage is not ready","Invalid saved lock hierarchy",
  "Invalid saved synth settings","Invalid saved musical settings","Invalid song arrangement",
  "Saved project is write protected","Undo history is not ready","Lock revision is exhausted",
  "External editor is active","Recording is active","Release held buttons","Release held keys",
  "Close the confirmation","Performance test is active","Save is pending","Saves are held",
  "Stop playback","Start is pending","Stop is pending","Continue is pending",
  "Transport staging is active","Transport is reserved","Engine commands are pending"};
 static const char *const baseline[]={"Project changed","Settings revision changed","Lock revision changed"};
 static const char *const capture[]={"Engine snapshot unavailable","Engine state changed","Sound availability changed","Project changed","Lock revision changed","Settings revision changed"};
 static const char *const live[]={"Engine snapshot unavailable","Engine state changed","Sound availability changed","Sample changed"};
 if(e->stage==CX_ERROR_ADMISSION)return e->detail>=1&&e->detail<=23&&e->status==cx_admission_status(e->detail)?admission[e->detail-1]:0;
 if(e->stage==CX_ERROR_STAGE)return e->status==VR_BUSY&&e->detail==1?"Preview workspace unavailable":0;
 if(e->stage==CX_ERROR_START)return e->status==VR_BUSY&&e->detail==1?capture[0]:0;
 if(e->stage==CX_ERROR_TEMPO)return e->status==VR_INVALID&&e->detail==1?"Invalid tempo snapshot":0;
 if(e->stage==CX_ERROR_ARGUMENT)return e->status==VR_INVALID&&e->detail==1?"Invalid capture arguments":0;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 static const char *const owners[]={"Synth voices are busy","Kick voice is busy","Synth settings do not match","Modulation or sample owner is busy","Note settings owner is busy","Timing owner is busy","Tempo owner is busy"};
 if(e->stage==CX_ERROR_RESULT)return e->status==VR_INVALID&&e->detail==1?"Invalid change-page request":0;
 if(e->stage==CX_ERROR_OWNER)return e->status==VR_BUSY&&e->detail>=1&&e->detail<=7?owners[e->detail-1]:0;
 if(e->stage==CX_ERROR_PLAN)return e->status<=VR_INVALID&&e->status>=VR_MISSING&&e->detail==1?"Proposal refused":0;
#endif
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 if(e->stage==CX_ERROR_PUBLICATION){
  if(e->detail==1&&e->status==VR_FULL)return "Apply packet capacity exceeded";
  if(e->detail==2&&e->status==VR_BUSY)return "Sound-strip owner is busy";
  if(e->detail==3&&e->status==VR_BUSY)return "Apply queue capacity unavailable";return 0;
 }
 if(e->stage==CX_ERROR_ACCEPT){
  if(e->status==SG_APPLY_STALE){if(e->detail==1)return "Apply route changed";if(e->detail==2)return "Apply engine snapshot unavailable";if(e->detail==3)return "Apply engine state changed";}
  return e->status==VR_BUSY&&e->detail==4?"Apply queue capacity changed":0;
 }
 if(e->stage==CX_ERROR_HISTORY){
  static const int8_t status[]={VR_INVALID,VR_PROTECTED,VR_BUSY,VR_BUSY,VR_BUSY,VR_BUSY,VR_BUSY,VR_BUSY,VR_BUSY,VR_INVALID,VR_INVALID,VR_INVALID,VR_INVALID,VR_INVALID,VR_INVALID,VR_FULL,VR_FULL};
  if(!e->detail||e->detail>17||e->status!=status[e->detail-1])return 0;
  static const char *const history[]={"Invalid history publication",0,0,"Transport reservation lost","Transport staging lost",0,0,0,0,"Apply settings changed","Apply locks changed","Apply note locks changed","Apply tail changed","Invalid current tempo","Invalid proposed tempo","Undo entry is too large","Pending Undo is too large"};
  if(e->detail==2)return admission[5];if(e->detail==3)return admission[6];if(e->detail>=6&&e->detail<=9)return admission[e->detail+10];return history[e->detail-1];
 }
#endif
 if(e->status!=SG_APPLY_STALE||!e->detail)return 0;
 if(e->stage==CX_ERROR_BASELINE)return e->detail<=3?baseline[e->detail-1]:0;
 if(e->stage==CX_ERROR_CAPTURE)return e->detail<=6?capture[e->detail-1]:0;
 if(e->stage==CX_ERROR_LIVE)return e->detail<=4?live[e->detail-1]:0;
 if(e->stage==CX_ERROR_EXPECTED)return e->detail==1?"Invalid preview witness version":e->detail==2?"Preview witness is stale":0;
 if(e->stage==CX_ERROR_FINAL)return e->detail==1?"Proposal context changed":e->detail==2?"Expected proposal changed":0;
 return 0;
}
#endif
