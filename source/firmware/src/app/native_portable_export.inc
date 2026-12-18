/* Complete wider-project export over existing backup framing. Synchronous:
 * main-loop UI/editor/update work cannot reuse the canvas while it is owned.
 * USB/audio interrupts continue. No save, raw erase/program or live publication.
 * Destination restore/commit remains a separate integration step. */
#if !defined(X0X_RESTORE_SEMANTIC_STAGE) || !defined(X0X_CANVAS_PROJECT_IO)
#error Portable export requires shared native admission and canvas project I/O
#endif
#define BP_MAGIC 0x50583058u /* X0XP */
#ifndef BP_OWNER_READY
#define BP_OWNER_READY() (npb_owner.admitted&&!npb_owner.lease&&!npb_owner.poisoned)
#endif
static POLY_COLD int bp_frame(uint32_t command,const uint8_t *body,unsigned n){
 uint32_t started=ota_now_ms();int room;
 while((room=bu_room())==0){if(ota_now_ms()-started>BU_STALL_MS)return RS_E_FETCH;ota_idle();}
 return room<0||bu_frame(command,body,n)?RS_E_FETCH:0;
}
static POLY_COLD int bp_end(unsigned bytes,uint32_t crc,unsigned status){
 uint8_t end[10];bu_wr32(end,bytes);bu_wr32(end+4,crc);end[8]=(uint8_t)status;end[9]=0;
 return bp_frame(BU_END,end,sizeof end);
}
static POLY_COLD int bp_saved_wide(void){uint32_t f;return plat_store_load(OBJ_PAT0,&f,4)==4&&project_portable_format(f);}
static POLY_COLD int bp_snapshot(uint8_t *raw,unsigned *format,unsigned *packed){
 uint8_t known[sizeof stored_known],hashes[sizeof stored_hash];uint32_t old_packed=packed_len;
 memcpy(known,stored_known,sizeof known);memcpy(hashes,stored_hash,sizeof hashes);
 int rc=RS_E_OBJ,n=plat_store_load(OBJ_PAT0,io_buf,sizeof io_buf);wt_meta reference;
 if(n<(int)STREAM_HDR)goto done;
 unsigned f=get32(io_buf);if(!project_portable_format(f))goto done;*packed=get32(io_buf+12);
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 auto_project_defaults(&((project_t *)raw)->automatic);
#endif
 if(load_stream(n,f,raw,performance_raw_len(f),0))goto done;
 const project_t *candidate=(const project_t *)raw;unsigned bytes=project_content_bytes(candidate,f);
 if(bytes){
  if(!npb_present||wr_decode((const wide_project_reference *)candidate->wider_reference,&reference)||!wt_same(&reference,&npb_saved)||npb_load(&reference,raw+sizeof proj))goto done;
 }else if(npb_present)goto done;
 if(project_restore_semantics(candidate,performance_raw_len(f),f,raw+sizeof proj,bytes))goto done;
 n=plat_store_load(OBJ_SET,io_buf,sizeof io_buf);
 if(n!=(int)sizeof(settings_t)+4||get32(io_buf)!=PROJ_FORMAT||memcmp(io_buf+4,&candidate->set,sizeof candidate->set))goto done;
 n=plat_store_load(OBJ_SOUND,io_buf,sizeof io_buf);
 if(n!=(int)sizeof(sound_t)+4||get32(io_buf)!=PROJ_FORMAT||memcmp(io_buf+4,&candidate->sound,sizeof candidate->sound))goto done;
 *format=f;rc=0;
done:
 memcpy(stored_known,known,sizeof known);memcpy(stored_hash,hashes,sizeof hashes);packed_len=old_packed;
 return rc;
}
static POLY_COLD int bp_export(void){
 int rc=RS_E_OBJ,staged=0,leased=0,held=0;uint8_t *raw=0;
 if(rs_playing()){rc=RS_E_PLAYING;goto done;}
 if(seq.transport_hold||seq.transport_stage||ui_saves_held()||bu_unsaved()||project_write_protected()||
    !npb_known||npb_pending||npb_write||!BP_OWNER_READY())goto done;
 raw=ui_project_stage(sizeof proj+WR_STAGE_BYTES);if(!raw)goto done;staged=1;
 bu_hold(1);held=1;npb_begin();leased=1;if(!project_io_ready())goto done;
 unsigned format=0,packed=0;rc=bp_snapshot(raw,&format,&packed);if(rc)goto done;
 unsigned pos=28+BU_HEAD,stream_bytes=0,bytes=npb_present?npb_saved.bytes:0;
 memcpy(raw+28,"X0XB\x01\x00\x06\x00",8);bu_wr32(raw+36,0);bu_wr32(raw+40,bu_crc(0,raw+28,12));
 for(unsigned i=0;i<BU_NOBJ;i++){
  unsigned object=bu_obj(i);int n=plat_store_load(object,io_buf,sizeof io_buf);
  if(n<4||pos+BU_REC+(unsigned)n+8+bytes>sizeof proj){rc=RS_E_SIZE;goto done;}
  if(i>=2){unsigned header=i==2?STREAM_HDR:4;
   if((unsigned)n<header||get32(io_buf)!=format){rc=RS_E_OBJ;goto done;}stream_bytes+=(unsigned)n-header;
  }
  bu_wr16(raw+pos,object);bu_wr16(raw+pos+2,(unsigned)n);bu_wr32(raw+pos+4,bu_crc(0,io_buf,(unsigned)n));
  memcpy(raw+pos+BU_REC,io_buf,(unsigned)n);pos+=BU_REC+(unsigned)n;
 }
 if(stream_bytes!=packed){rc=RS_E_OBJ;goto done;}
 bu_wr32(raw+pos,bu_crc(0,raw+28,pos-28));pos+=4;unsigned project_bytes=pos-28;
 /* Capacity checks kept the complete output below the retained payload source. */
 memcpy(raw+pos,raw+sizeof proj,bytes);pos+=bytes;
 bu_wr32(raw,BP_MAGIC);bu_wr16(raw+4,1);bu_wr16(raw+6,0);bu_wr32(raw+8,project_bytes);bu_wr32(raw+12,bytes);
 bu_wr32(raw+16,bu_crc(0,raw+28,project_bytes));bu_wr32(raw+20,npb_present?npb_saved.crc:0);bu_wr32(raw+24,bu_crc(0,raw,24));
 bu_wr32(raw+pos,bu_crc(0,raw,pos));pos+=4;
 for(unsigned off=0;off<pos;){uint8_t body[BU_CHUNK+4];unsigned n=pos-off;if(n>BU_CHUNK)n=BU_CHUNK;
  bu_wr32(body,off);memcpy(body+4,raw+off,n);rc=bp_frame(BU_REQ,body,n+4);if(rc)goto done;off+=n;
 }
 rc=bp_end(pos,bu_crc(0,raw,pos),0);
done:
 if(leased)npb_finish(-1);if(held)bu_hold(0);if(staged)ui_project_stage_finish(0);
 if(rc)bp_end(0,0,(unsigned)rc);
 return rc;
}
