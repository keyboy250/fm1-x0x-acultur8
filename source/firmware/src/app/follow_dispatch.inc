/* Shared native command-to-handler branch. */
static int ed_follow_dispatch(uint32_t cmd,const uint8_t *a,uint32_t n){
 if(cmd!=X0X_CMD_FOLLOW)return 0;ed_follow_control(a,n);return 1;
}
