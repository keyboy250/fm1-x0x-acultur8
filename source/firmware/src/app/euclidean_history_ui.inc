/* SPDX-License-Identifier: GPL-3.0-only */
/* Field history shares the existing tempo auxiliary-entry validation and
 * publication. A field edit owns one16B entry, with no new bank shadow. */
static int le_history_payload_valid(const uint8_t *e){
 unsigned lo,hi;
 if(e[0]>=32||e[1]>=24||ud_get16(e+4)||ud_get16(e+6)!=LEH_MAGIC||!le_field_bounds(e[2],&lo,&hi)||e[3]<lo||e[3]>hi||le_runtime_revision()==UINT32_MAX)return 0;
 return e[2]||!e[3]||(poly_expanded((const uint8_t *)&proj.sound)&&(e[1]>=22||seq.lane_enabled));
}
static int le_history_field(unsigned p,unsigned voice,unsigned field,unsigned value){
 le_voice c;
 if(!undo_ready||field>=33||le_runtime_revision()==UINT32_MAX||!le_runtime_get(p,voice,&c))return 0;
 unsigned before=((const uint8_t *)&c)[field];if(before==value)return 1;
 if(!le_field_set(&c,field,value)||UI_PENDING_BYTES(&undo)>UNDO_POOL)return 0;
 undo_commit(&undo);
 uint8_t payload[8]={(uint8_t)p,(uint8_t)voice,(uint8_t)field,(uint8_t)before,0,0,0,0};ud_put16(payload+6,LEH_MAGIC);
 aux_history_append(LEH_FLAG,payload);
 uint32_t irq=plat_control_enter();(void)le_runtime_set(p,voice,&c);plat_control_leave(irq);mark_dirty();return 1;
}
static void le_history_swap(int redo){
 int k=redo?undo.cur-1:undo.cur;uint8_t *e=undo.pool+undo.at[k]+8;le_voice c;
 (void)le_runtime_get(e[0],e[1],&c);unsigned current=((const uint8_t *)&c)[e[2]];(void)le_field_set(&c,e[2],e[3]);
 uint32_t irq=plat_control_enter();(void)le_runtime_set(e[0],e[1],&c);plat_control_leave(irq);e[3]=(uint8_t)current;
}
