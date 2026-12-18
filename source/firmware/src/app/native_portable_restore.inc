/* Complete decoded-capsule restore. Reads/validates twice around the UI question
 * because drawing that question owns the same canvas used for staging.
 * The outer transport reserve and the bank/save lease remain held throughout.
 * No incoming source journal is copied. Only rs_commit publishes object headers. */
#ifndef X0X_NATIVE_PORTABLE_EXPORT
#error Capsule restore requires native export, semantic admission and bank ownership
#endif
#ifndef PR_IO
#define PR_IO() (&npb_io)
#endif
#ifndef PR_OWNER_HELD
#define PR_OWNER_HELD() (npb_owner.admitted&&npb_owner.lease&&!npb_owner.poisoned)
#endif
#define PR_E_RELOAD 13
typedef struct {uint32_t offset,length,crc;} pr_record;
typedef struct {pr_record object[BU_NOBJ];unsigned format,bytes,packed;uint32_t raw_crc;} pr_input;
static int pr_save_allowed(void){uint32_t magic;return !rs_rec_read(0,&magic,4)&&magic==UINT32_MAX;}
static POLY_COLD int pr_equal(const pr_record *r,const void *expected,unsigned bytes){
 if(r->length!=bytes+4)return RS_E_OBJ;uint8_t format[4];if(rs_fetch(r->offset,format,4))return RS_E_FETCH;
 if(bu_rd32(format)!=PROJ_FORMAT)return RS_E_OBJ;uint32_t crc=bu_crc(0,format,4);
 for(unsigned off=0;off<bytes;){unsigned n=bytes-off;if(n>RS_CHUNK)n=RS_CHUNK;
  if(rs_fetch(r->offset+4+off,rs_buf,n))return RS_E_FETCH;
  if(memcmp(rs_buf,(const uint8_t *)expected+off,n))return RS_E_OBJ;
  crc=bu_crc(crc,rs_buf,n);off+=n;
 }return crc==r->crc?0:RS_E_CRC;
}
typedef struct {const pr_input *input;unsigned object,position,left,index,fill;} pr_reader;
static int pr_get(void *ctx){
 pr_reader *r=ctx;if(!r->left)return -1;
 while(r->position>=r->input->object[r->object].length){if(++r->object>=BU_NOBJ)return -1;r->position=4;r->index=r->fill=0;}
 if(r->index==r->fill){unsigned n=r->input->object[r->object].length-r->position;if(n>RS_CHUNK)n=RS_CHUNK;if(n>r->left)n=r->left;
  if(rs_fetch(r->input->object[r->object].offset+r->position,io_buf,n))return -1;r->fill=n;r->index=0;
 }
 r->left--;r->position++;return io_buf[r->index++];
}
static POLY_COLD int pr_receive(uint32_t length,uint32_t requested_crc,uint8_t *raw,pr_input *in){
 uint8_t head[28],backup[BU_HEAD],record[BU_REC],tail[4];
 if(rs_fetch(0,head,sizeof head))return RS_E_FETCH;
 if(bu_rd32(head)!=BP_MAGIC||bu_rd16(head+4)!=1||bu_rd16(head+6)||bu_rd32(head+24)!=bu_crc(0,head,24))return RS_E_HEAD;
 unsigned project_bytes=bu_rd32(head+8),bytes=bu_rd32(head+12);
 if(project_bytes>BU_MAXIMG||project_bytes<BU_HEAD+BU_NOBJ*BU_REC+4||(bytes&&!wr_version(bytes))||28+project_bytes+bytes+4!=length)return RS_E_SIZE;
 uint32_t whole=bu_crc(0,head,28),project_crc;unsigned pos=28;
 if(rs_fetch(pos,backup,sizeof backup))return RS_E_FETCH;pos+=sizeof backup;
 if(bu_rd32(backup)!=BU_MAGIC||bu_rd16(backup+4)!=BU_VERSION||bu_rd16(backup+6)!=BU_NOBJ||bu_rd32(backup+8)||bu_rd32(backup+12)!=bu_crc(0,backup,12))return RS_E_HEAD;
 project_crc=bu_crc(0,backup,sizeof backup);whole=bu_crc(whole,backup,sizeof backup);in->packed=0;in->bytes=bytes;unsigned stream=0;
 for(unsigned i=0;i<BU_NOBJ;i++){
  if(pos+BU_REC>28+project_bytes-4||rs_fetch(pos,record,sizeof record))return RS_E_FETCH;
  pos+=BU_REC;project_crc=bu_crc(project_crc,record,sizeof record);whole=bu_crc(whole,record,sizeof record);
  pr_record *r=&in->object[i];r->offset=pos;r->length=bu_rd16(record+2);r->crc=bu_rd32(record+4);
  if(bu_rd16(record)!=bu_obj(i)||r->length>ST_PAYLOAD_MAX||pos+r->length>28+project_bytes-4)return RS_E_OBJ;
  unsigned prefix=i<2?4:i==2?STREAM_HDR:4;if(r->length<prefix)return RS_E_OBJ;
  uint32_t part=0;
  for(unsigned off=0;off<r->length;){unsigned n=r->length-off;if(n>RS_CHUNK)n=RS_CHUNK;
   if(rs_fetch(pos+off,rs_buf,n))return RS_E_FETCH;
   if(!off){
    if(i<2){if(bu_rd32(rs_buf)!=PROJ_FORMAT)return RS_E_OBJ;}
    else if(i==2){in->format=bu_rd32(rs_buf);in->raw_crc=bu_rd32(rs_buf+8);in->packed=bu_rd32(rs_buf+12);
     if(!project_portable_format(in->format)||bu_rd32(rs_buf+4)!=performance_raw_len(in->format)||!in->packed||in->packed>STREAM_CAP)return RS_E_OBJ;
    }else if(bu_rd32(rs_buf)!=in->format)return RS_E_OBJ;
   }
   part=bu_crc(part,rs_buf,n);project_crc=bu_crc(project_crc,rs_buf,n);whole=bu_crc(whole,rs_buf,n);off+=n;
  }
  if(part!=r->crc)return RS_E_CRC;if(i>=2)stream+=r->length-prefix;pos+=r->length;
 }
 if(stream!=in->packed||pos+4!=28+project_bytes||rs_fetch(pos,tail,4))return RS_E_TOTAL;
 if(bu_rd32(tail)!=project_crc||bu_crc(project_crc,tail,4)!=bu_rd32(head+16))return RS_E_CRC;
 whole=bu_crc(whole,tail,4);pos+=4;uint32_t payload_crc=0;
 for(unsigned off=0;off<bytes;){unsigned n=bytes-off;if(n>RS_CHUNK)n=RS_CHUNK;
  if(rs_fetch(pos+off,raw+sizeof proj+off,n))return RS_E_FETCH;
  payload_crc=bu_crc(payload_crc,raw+sizeof proj+off,n);whole=bu_crc(whole,raw+sizeof proj+off,n);off+=n;
 }
 pos+=bytes;if(rs_fetch(pos,tail,4))return RS_E_FETCH;
 if(payload_crc!=bu_rd32(head+20)||bu_rd32(tail)!=whole||bu_crc(whole,tail,4)!=requested_crc)return RS_E_CRC;
 pr_reader reader={in,2,STREAM_HDR,in->packed,0,0};lz_src_t source={pr_get,&reader};
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 auto_project_defaults(&((project_t *)raw)->automatic);
#endif
 unsigned raw_bytes=performance_raw_len(in->format);
 if(lz_decompress(&source,raw,raw_bytes)||reader.left||bu_crc(0,raw,raw_bytes)!=in->raw_crc)return RS_E_OBJ;
 const project_t *candidate=(const project_t *)raw;int rc=pr_equal(&in->object[0],&candidate->set,sizeof candidate->set);if(rc)return rc;
 rc=pr_equal(&in->object[1],&candidate->sound,sizeof candidate->sound);if(rc)return rc;
 return project_restore_semantics(candidate,raw_bytes,in->format,raw+sizeof proj,bytes)?RS_E_OBJ:0;
}
/* A missing object is known blank only if BOTH complete sectors are erased.
 * A header/read/CRC failure is never used as proof of an empty destination. */
static POLY_COLD int pr_witness(uint32_t *out){
 uint32_t crc=0;unsigned present=0,format=0;
 for(unsigned i=0;i<BU_NOBJ;i++){
  st_hdr_t h;int copy=st_current(bu_obj(i),&h);crc=bu_crc(crc,(const uint8_t *)&copy,sizeof copy);
  if(copy>=0){if(h.seq==UINT32_MAX)return RS_E_OBJ;present++;if(i==2){if(h.len<4)return RS_E_OBJ;format=bu_rd32(st_buf);}
   crc=bu_crc(crc,(const uint8_t *)&h,sizeof h);
  }else for(unsigned c=0;c<2;c++)for(unsigned off=0;off<ST_SECTOR;off+=RS_CHUNK){
   if(st_read(st_sector(bu_obj(i),c)+off,rs_buf,RS_CHUNK))return RS_E_VERIFY;
   for(unsigned j=0;j<RS_CHUNK;j++)if(rs_buf[j]!=255)return RS_E_OBJ;
  }
 }
 if((!npb_known&&present)||(npb_present&&!npb_known)||((npb_known&&npb_present)!=!!(WIDER_FORMAT(format)
#ifdef X0X_LEGACY_PROJECT_WRAPPER
#ifdef X0X_NAMED_GROUPS
 ||(PROJ_AUTO_CONTAINER(format)&&npb_present)
#else
 ||(format==PROJ_AUTO_STREAM&&npb_present)
#endif
#endif
 )))return RS_E_OBJ;
 uint8_t anchor[2]={npb_known,npb_present};crc=bu_crc(crc,anchor,sizeof anchor);
 if(npb_present){wt_meta checked;if(wt_validate(PR_IO(),npb_saved.bank,&checked)||!wt_same(&checked,&npb_saved))return RS_E_VERIFY;crc=bu_crc(crc,(const uint8_t *)&npb_saved,sizeof npb_saved);}
 *out=crc;return 0;
}
static POLY_COLD int pr_plan(const uint8_t *payload,unsigned bytes,wt_meta *out,int *write){
 if(!PR_OWNER_HELD())return RS_E_OBJ;
 if(!bytes){memset(out,0,sizeof *out);*write=0;return 0;}
 int same=npb_present?npb_same_payload(&npb_saved,payload,bytes):0;if(same<0)return RS_E_VERIFY;
 *write=!same;if(same){*out=npb_saved;return 0;}
 int rc=wt_plan_project(PR_IO(),payload,bytes,npb_present?&npb_saved:0,out);
 if(rc==WT_FOREIGN&&!npb_present){*out=(wt_meta){0,bytes,1,wl_crc(payload,bytes)};rc=0;}
 return rc?RS_E_OBJ:0;
}
static POLY_COLD int pr_object(unsigned index,unsigned n){
 rs_ent_t *entry=&rs_rec.e[index];entry->obj=(uint16_t)bu_obj(index);entry->len=n;entry->crc=bu_crc(0,io_buf,n);uint32_t unused=0;
 return rs_stage_bytes(entry,0,&unused,io_buf);
}
typedef struct {unsigned index,fill,format;int error;} pr_writer;
static int pr_flush(pr_writer *out){int rc=pr_object(out->index+2,out->fill);out->index++;out->fill=4;put32(io_buf,out->format);return rc;}
static int pr_put(void *ctx,const uint8_t *data,uint32_t n){
 pr_writer *out=ctx;while(n){if(out->fill==PLAT_STORE_MAX){if(out->index+1>=NSTREAM||(out->error=pr_flush(out)))return -1;}
  io_buf[out->fill++]=*data++;n--;
 }return 0;
}
static POLY_COLD int pr_stage_project(const uint8_t *raw,unsigned format,unsigned packed){
 const project_t *candidate=(const project_t *)raw;
 put32(io_buf,PROJ_FORMAT);memcpy(io_buf+4,&candidate->set,sizeof candidate->set);int rc=pr_object(0,sizeof candidate->set+4);if(rc)return rc;
 put32(io_buf,PROJ_FORMAT);memcpy(io_buf+4,&candidate->sound,sizeof candidate->sound);rc=pr_object(1,sizeof candidate->sound+4);if(rc)return rc;
 unsigned raw_bytes=performance_raw_len(format);
 put32(io_buf,format);put32(io_buf+4,raw_bytes);put32(io_buf+8,bu_crc(0,raw,raw_bytes));put32(io_buf+12,packed);
 pr_writer writer={0,STREAM_HDR,format,0};lz_sink_t sink={pr_put,&writer};
 if(lz_compress(raw,raw_bytes,&sink)||writer.error)return writer.error?writer.error:RS_E_SIZE;
 do{rc=pr_flush(&writer);if(rc)return rc;}while(writer.index<NSTREAM);return 0;
}
static int pr_restore_rx(uint32_t length,uint32_t checksum,int *begun_out){
 int rc=RS_E_OBJ,staged=0,leased=0,held=0,writing=0;uint8_t *raw=0;pr_input input;wt_meta prepared,checked;int write=0;uint32_t witness=0,next_witness=0;unsigned measured=0;
 if(begun_out)*begun_out=0;
 if(rs_playing()){rc=RS_E_PLAYING;goto done;}
 if(!seq.transport_hold||seq.transport_stage||ui_saves_held()||project_write_protected()||npb_pending||npb_write||!BP_OWNER_READY()||!pr_save_allowed())goto done;
 rs_begin();if(begun_out)*begun_out=1;rs_show(0);bu_hold(1);held=1;npb_begin();leased=1;
 rc=pr_witness(&witness);if(rc)goto done;
 for(unsigned pass=0;pass<2;pass++){
  raw=ui_project_stage(sizeof proj+WR_STAGE_BYTES);if(!raw){rc=RS_E_VERIFY;goto done;}staged=1;
  if(!project_io_ready()){rc=RS_E_VERIFY;goto done;}
  rc=pr_receive(length,checksum,raw,&input);if(rc)goto done;
  rc=pr_witness(&next_witness);if(rc||next_witness!=witness){if(!rc)rc=RS_E_OBJ;goto done;}
  rc=pr_plan(raw+sizeof proj,input.bytes,&checked,&write);if(rc)goto done;
  if(pass&&!wt_same(&prepared,&checked)){rc=RS_E_OBJ;goto done;}prepared=checked;
  if((input.bytes&&wr_encode((wide_project_reference *)((project_t *)raw)->wider_reference,&prepared))||stream_measure_at(raw,performance_raw_len(input.format),&measured)){rc=RS_E_SIZE;goto done;}
  if(!pass){ui_project_stage_finish(0);staged=0;rs_note(RS_ASK_ADDR);
   if(!rs_ask()){rc=RS_E_NO;goto done;}if(rs_playing()){rc=RS_E_PLAYING;goto done;}rs_begin();
  }
 }
 if(!pr_save_allowed()){rc=RS_E_COMMIT;goto done;}
 if(seq.playing||seq.req_stop||seq.req_start||seq.req_cont){rc=RS_E_PLAYING;goto done;}
 writing=1;rejected_save=1;
 if(write){if(wt_store_bank(PR_IO(),raw+sizeof proj,input.bytes,prepared.bank,prepared.generation,&checked)||!wt_same(&checked,&prepared)){rc=RS_E_PROG;goto done;}}
 rc=pr_stage_project(raw,input.format,measured);if(rc)goto done;
 rc=rs_commit();if(!rc&&!pr_save_allowed())rc=RS_E_COMMIT;
done:
 if(staged)ui_project_stage_finish(0);if(leased)npb_finish(-1);
 if(writing)project_flash_changed();
 if(!rc){if(rs_reload()){rc=PR_E_RELOAD;npb_known=0;rejected_save=1;}}else if(writing)npb_known=0;
 if(held)bu_hold(0);rs_note(rc?RS_FAIL_ADDR|(uint32_t)rc:RS_OK_ADDR);return rc;
}
