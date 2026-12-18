/* Private native binding. The default empty manifest admits no physical claim.
 * Real configuration requires fresh complete backup/rollback qualification. */
#include "physical_bank_owner.h"
#ifndef X0X_NATIVE_BANK_MANIFEST_INIT
#define X0X_NATIVE_BANK_MANIFEST_INIT {0}
#endif
static const volatile nwo_manifest npb_manifest __attribute__((section(".rodata.npb_manifest")))=X0X_NATIVE_BANK_MANIFEST_INIT;
static int npb_read_raw(void *ctx,uint32_t off,void *out,unsigned n){
 (void)ctx;if(!FL_IN(off,n,0,1024)&&!FL_IN(off,n,NWO_BASE,NWO_END))return -8;
 return st_read(off,out,n);
}
static int npb_erase_raw(void *ctx,uint32_t off){
 (void)ctx;uint32_t took;if(!FL_IN(off,4096,NWO_BASE,NWO_END)||(off&4095))return -8;
 audio_silence();return fl_erase4k(off,&took);
}
static int npb_program_raw(void *ctx,uint32_t off,const void *in,unsigned n){
 (void)ctx;if(!FL_IN(off,n,NWO_BASE,NWO_END))return -8;
 return fl_write(off,in,n);
}
static nwo_owner npb_owner={0,npb_read_raw,npb_erase_raw,npb_program_raw,st_buf,256,0,0,0};
static wt_io npb_io={&npb_owner,nwo_read,nwo_erase,nwo_program,st_buf,256};
#define NPB_IO() (&npb_io)
#define NPB_LEASE(on) (npb_owner.lease=(on))
#define NPB_RECOVERED() (npb_owner.poisoned=0)
#define NPB_OWNED_READY() (npb_owner.admitted&&npb_owner.lease&&!npb_owner.poisoned)
#include "native_project_bank.inc"
#undef NPB_IO
#undef NPB_LEASE
#undef NPB_RECOVERED
#undef NPB_OWNED_READY
static void native_project_owner_startup(void){
 nwo_manifest proof;const volatile uint8_t *src=(const volatile uint8_t *)&npb_manifest;
 for(unsigned i=0;i<sizeof proof;i++)((uint8_t *)&proof)[i]=src[i];
 npb_owner.lease=1;(void)nwo_open(&npb_owner,&proof);npb_owner.lease=0;
}
