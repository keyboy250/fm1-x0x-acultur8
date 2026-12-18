/* Shared read-only admission for decoded wider-format project restores.
 * Raw candidate and payload must remain immutable until commit revalidation.
 * This checks semantics and descriptor binding, not ownership or freshness.
 * No storage, live publication, history, transport or engine-reset operation. */
#if !defined(X0X_NATIVE_PROJECT_BANK) || !defined(X0X_SPECIALISED_HIERARCHY) || !defined(X0X_STAGED_LEGACY_LOAD)
#error Restore semantic admission requires the complete native bank/staged profile
#endif
static POLY_COLD int project_restore_semantics(const project_t *candidate,unsigned raw_bytes,
 unsigned format,const uint8_t *payload,unsigned bytes){
 if(!candidate||((uintptr_t)candidate&3u)||!project_portable_format(format)||raw_bytes!=performance_raw_len(format))return -8;
#ifdef X0X_NAMED_GROUPS
 if(format==PROJ_NAMED_STREAM&&!gn_valid(&candidate->group_names))return -8;
#endif
 unsigned content=project_content_format(candidate,format);
 if(!content||content<14||content>18||bytes!=project_content_bytes(candidate,format))return -8;
 if(!WIDER_FORMAT(content)){
  for(unsigned i=0;i<WR_BYTES;i++)if(candidate->wider_reference[i])return -8;
 }else if(!payload)return -8;
 if(!project_lane_semantics((const uint8_t *)candidate,content,0)||
    !synth_project_valid(&candidate->synth)||!performance_project_valid(&candidate->performance)||
    candidate->set.magic!=PROJ_MAGIC||candidate->set.format!=PROJ_FORMAT||
    candidate->set.notes_out>1||candidate->set.snd_rev!=PROJ_SND_REV||candidate->set.stereo!=PROJ_STEREO)return -8;
 if(!bytes)return 0;
 wt_meta reference;
 if(wr_decode((const wide_project_reference *)candidate->wider_reference,&reference)||
    reference.bytes!=bytes||reference.crc!=wl_crc(payload,bytes)||
    !project_restore_payload_valid(payload,bytes))return -8;
 return 0;
}
