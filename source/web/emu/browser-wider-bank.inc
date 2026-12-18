/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only imported bank image. No physical flash address or device owner.
 * The host may stage/import before boot. The active image is a private copy;
 * subsequent staging writes cannot change the data used by the native loader.
 * Optional browser save transactions stage writes in a separate private copy. */
static uint8_t browser_wider_active[2][WL_BANK];
static uint8_t browser_wider_transfer[2*WL_BANK];
static uint8_t browser_wider_scratch[256];
static uint8_t browser_wider_state[WR_SPECIALISED_PAYLOAD_BYTES];
static unsigned browser_wider_present,browser_wider_booted;
#ifdef X0X_BROWSER_WIDER_BANK_SAVE
static uint8_t browser_wider_pending[2][WL_BANK];
static unsigned browser_wider_working;
#endif
static unsigned browser_wider_reads,browser_wider_load_calls;
static int browser_wider_read(void *ctx,unsigned bank,unsigned offset,void *out,unsigned bytes){
 (void)ctx;
#ifdef X0X_BROWSER_WIDER_BANK_SAVE
 if(bank>=2||offset>WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset)return -1;
 if(browser_wider_working){memcpy(out,browser_wider_pending[bank]+offset,bytes);browser_wider_reads++;return 0;}
 if(!browser_wider_present)return -1;
#else
 if(!browser_wider_present||bank>=2||offset>WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset)return -1;
#endif
 memcpy(out,browser_wider_active[bank]+offset,bytes);browser_wider_reads++;return 0;
}
static int browser_wider_erase(void *ctx,unsigned bank,unsigned sector){
 (void)ctx;
#ifdef X0X_BROWSER_WIDER_BANK_SAVE
 if(!browser_wider_working||bank>=2||sector>=4)return -1;
 memset(browser_wider_pending[bank]+sector*4096,255,4096);return 0;
#else
 (void)bank;(void)sector;return -1;
#endif
}
static int browser_wider_program(void *ctx,unsigned bank,unsigned offset,const void *data,unsigned bytes){
 (void)ctx;
#ifdef X0X_BROWSER_WIDER_BANK_SAVE
 if(!browser_wider_working||bank>=2||offset>=WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset||bytes>256-(offset&255u))return -1;
 const uint8_t *src=data;uint8_t *dst=browser_wider_pending[bank]+offset;
 for(unsigned i=0;i<bytes;i++)if((dst[i]&src[i])!=src[i])return -1;
 for(unsigned i=0;i<bytes;i++)dst[i]&=src[i];return 0;
#else
 (void)bank;(void)offset;(void)data;(void)bytes;return -1;
#endif
}
static wt_io browser_wider_io={0,browser_wider_read,browser_wider_erase,browser_wider_program,browser_wider_scratch,sizeof browser_wider_scratch};
static int browser_wider_bank_load(const void *reference,uint8_t *payload){
 browser_wider_load_calls++;
#ifdef X0X_BROWSER_WIDER_BANK_SAVE
 if(!browser_wider_present&&!browser_wider_working)return -8;
#else
 if(!browser_wider_present)return -8;
#endif
 wt_meta checked;
 return wt_load_project(&browser_wider_io,(const wt_meta *)reference,payload,WR_STAGE_BYTES,&checked);
}
__attribute__((used,visibility("default"))) uint8_t *web_wider_bank_buffer(void){return browser_wider_transfer;}
__attribute__((used,visibility("default"))) unsigned web_wider_bank_capacity(void){return sizeof browser_wider_transfer;}
__attribute__((used,visibility("default"))) int web_wider_bank_import(unsigned bytes){
 if(browser_wider_booted)return -2;
 if(bytes!=sizeof browser_wider_active)return -1;
 memcpy(browser_wider_active,browser_wider_transfer,sizeof browser_wider_active);browser_wider_present=1;return 0;
}
__attribute__((used,visibility("default"))) unsigned web_wider_bank_export(void){
 if(!browser_wider_present)return 0;
 memcpy(browser_wider_transfer,browser_wider_active,sizeof browser_wider_active);return sizeof browser_wider_active;
}
/* Copy of canonical live state for private readback tests; never an editable
 * project pointer, commit witness, fresh boot identity or bank authorization. */
__attribute__((used,visibility("default"))) uint8_t *web_wider_state_snapshot(void){
 if(!sx_valid(&specialised_hierarchy_live))return 0;
 memcpy(browser_wider_state,wider_lock_plane,WR_PAYLOAD_BYTES);
 if(!sx_pack(browser_wider_state+WR_PAYLOAD_BYTES,SX_WIRE_BYTES,&specialised_hierarchy_live))return 0;
 return browser_wider_state;
}
__attribute__((used,visibility("default"))) unsigned web_wider_state_bytes(void){return sizeof browser_wider_state;}
__attribute__((used,visibility("default"))) unsigned web_wider_bank_reads(void){return browser_wider_reads;}
__attribute__((used,visibility("default"))) unsigned web_wider_bank_load_calls(void){return browser_wider_load_calls;}
