#include "live_settings_layout_asserts.inc"
/* Read-only checkpoint inputs. No snapshot allocation, save, load or transport. */
int project_live_settings_page(unsigned page,unsigned index,uint32_t *w){
 const uint8_t *data[4]={(const uint8_t *)&proj,wider_lock_plane,HIER_LIVE_DATA,le_runtime_bytes()};
 const unsigned size[4]={sizeof proj,sizeof wider_lock_plane,HIER_DATA_BYTES,LE_BANK_BYTES-32};
 if(page==97){if(index)return -1;project_live_runtime_settings(w+5);return 5+sizeof(settings_t)/4;}
 if(page==32){
  if(index)return -1;
  w[5]=1;w[6]=0x3153444cu;w[7]=X0X_FIRMWARE_ID;
  for(unsigned i=0;i<4;i++)w[8+i]=size[i];
  w[13]=(unsigned)project_checkpoint_read(w+12);w[14]=project_fingerprint();
  w[15]=sizeof(settings_t);memset(w+16,0,24);w[22]=project_performance_save_witness();w[23]=ui_dirty();return 24;
 }
 unsigned section=(page-33)/16,offset=((page-33)%16*128+index)*64;
 if(section>=4||offset>=size[section])return -1;
 unsigned n=size[section]-offset;if(n>64)n=64;
 w[5]=n;memset(w+6,0,64);memcpy(w+6,data[section]+offset,n);return 6+(int)((n+3)/4);
}
