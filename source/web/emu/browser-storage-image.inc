/* SPDX-License-Identifier: GPL-3.0-only */
/* Private browser storage ABI1, current and previous native object copies.
 * Import is allowed only before boot in a disposable replacement instance. */
static uint8_t browser_storage_transfer[PLAT_STORE_MAX];
__attribute__((used,visibility("default"))) unsigned web_storage_image_version(void){return 1;}
__attribute__((used,visibility("default"))) uint8_t *web_storage_copy_buffer(void){return browser_storage_transfer;}
__attribute__((used,visibility("default"))) int web_storage_object_read(unsigned copy,unsigned id){
 if(copy>1||id>=OBJ_NOBJ)return -2;
 int n=copy?store_prev_len[id]:store_len[id];
 if(n<0)return -1;
 if(n>PLAT_STORE_MAX)return -2;
 if(n)memcpy(browser_storage_transfer,copy?store_prev[id]:store[id],n);return n;
}
__attribute__((used,visibility("default"))) int web_storage_object_import(unsigned copy,unsigned id,int bytes){
 if(browser_wider_booted)return -2;
 if(copy>1||id>=OBJ_NOBJ||bytes< -1||bytes>(int)PLAT_STORE_MAX)return -1;
 if(bytes>0)memcpy(copy?store_prev[id]:store[id],browser_storage_transfer,(unsigned)bytes);
 if(copy)store_prev_len[id]=bytes;else store_len[id]=bytes;return 0;
}
