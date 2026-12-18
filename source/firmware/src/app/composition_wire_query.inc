/* ABI2 canonical32-bit offsets. ABI1 remains byte-for-byte below this handler. */
int ui_composition_wire_snapshot(unsigned section,uint32_t index,uint32_t generation,uint32_t *words);
typedef char cw_reply_capacity[(5+14+2+48*5+5+1<=sizeof ed_out)?1:-1];
static uint32_t cw_u32(const uint8_t *a){return (uint32_t)a[0]|((uint32_t)a[1]<<7)|((uint32_t)a[2]<<14)|((uint32_t)a[3]<<21)|((uint32_t)a[4]<<28);}
static POLY_COLD void ed_composition_query(const uint8_t *a,uint32_t na){
 uint32_t w[48],i,crc;unsigned status=0,malformed;int count=0;
 if(na!=14)status=1;
 else{
  for(i=0;i<na;i++)if(a[i]>127)status=1;
  if(a[2]>=3||a[8]>15||a[13]>15)status=1;
 }
 malformed=status;
 if(!status){count=ui_composition_wire_snapshot(a[3],cw_u32(a+4),cw_u32(a+9),w);if(count<0){status=(unsigned)-count;count=0;}}
 ed_b(2);for(i=1;i<4;i++)ed_b(i<na?a[i]:i==1?0:127);
 for(i=4;i<14;i++)ed_b(malformed?0:a[i]);ed_b(status);ed_b((unsigned)count);
 if(!status)for(i=0;i<(unsigned)count;i++)ed_pq_u32(w[i]);
 crc=st_crc32(ed_out+1,ed_n-1);ed_pq_u32(crc);
}
