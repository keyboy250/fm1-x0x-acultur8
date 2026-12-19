import importlib.util,os,sys
from pathlib import Path
root=Path('/candidate');os.chdir(root)
os.environ['X0X_FONT_COLUMN_MAJOR']='1'
os.environ['X0X_FONT_PACKET_OPT']='1'
spec=importlib.util.spec_from_file_location('integration_build',root/'tools/build.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
m.CFLAGS+=['-resource-dir','/tmp/jieli-linux-toolchains-20260730.1/common/lib/clang/4.0.1','-isystem','/tmp/jieli-linux-toolchains-20260730.1/pi32v2/include']
if os.environ.get('TANH_BOOT_EXPAND','1')=='1':m.CFLAGS+=['-DX0X_TANH_BOOT_EXPAND=1']
if os.environ.get('TANH_BOOT_DELTA','1')=='1':m.CFLAGS+=['-DX0X_TANH_BOOT_DELTA=1']
if os.environ.get('EXP_DESCRIPTOR_PACK','1')=='1':m.CFLAGS+=['-DX0X_EXP_DESCRIPTOR_PACK=1']
if os.environ.get('ENGINE_SCRATCH_RAMTEXT','1')=='1':m.CFLAGS+=['-DX0X_ENGINE_SCRATCH_RAMTEXT=1']
if os.environ.get('MAIN_SAMPLER_STATE_FREE','1')=='1':m.CFLAGS+=['-DX0X_MAIN_SAMPLER_STATE_FREE=1']
if os.environ.get('MAIN_EUCLIDEAN_SCOPE','0')=='1':m.CFLAGS+=['-DX0X_MAIN_EUCLIDEAN_SCOPE=1']
if os.environ.get('LIVE_REMOTE','0')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_LIVE_REMOTE=1']
m.CFLAGS+=['-DX0X_PERFORMANCE_MIDI_MUTE=1','-DX0X_NAMED_GROUPS=1']
if os.environ.get('PERFORMANCE_EXTERNAL_CLOCK','1')=='1':m.CFLAGS+=['-DX0X_PERFORMANCE_EXTERNAL_CLOCK=1']
m.CFLAGS+=['-fdata-sections','-DX0X_PARAM_TEXT_BOOT_PACK=1','-DX0X_PERFORMANCE_MOTION_READBACK=1','-DX0X_HYBRID_TABLE_BOOT_EXPAND=1','-DX0X_PERFORMANCE_MOTION_WIRE=1']
m.O2_UNITS+=['app/group_names.c']
m.CFLAGS+=['-DX0X_PARAM_DICTIONARY=1','-Werror=excess-initializers']
if os.environ.get('PERF_NATIVE_COMMAND','0')=='1':m.CFLAGS+=['-DX0X_PERFORMANCE_USB_COMMAND=1']
if os.environ.get('PARAM_FORMAT_PACK','1')=='1':m.CFLAGS+=['-DX0X_PARAM_FORMAT_PACK=1']
if os.environ.get('CC_RUN_PACK','1')=='1':m.CFLAGS+=['-DX0X_CC_RUN_PACK=1']
if os.environ.get('PERF_SOUND_SCRATCH','1')=='1':m.CFLAGS+=['-DX0X_PERF_SOUND_SCRATCH=1']
m.CFLAGS+=['-DX0X_PARAM_INLINE_MASK='+os.environ.get('PARAM_INLINE_MASK','4')]
if os.environ.get('LIVE_READBACK','1')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_LIVE_READBACK=1']
if os.environ.get('LIVE_SCRATCH','1')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_CALLER_SCRATCH=1']
if os.environ.get('UNDO_BATCH_ROOM','1')=='1':m.CFLAGS+=['-DX0X_UNDO_BATCH_ROOM=1']
if os.environ.get('LIVE_REVERSE_LOOKUP','1')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_REVERSE_LOOKUP=1']
if os.environ.get('LIVE_STREAM_LOOKUP','1')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_STREAM_LOOKUP=1']
if os.environ.get('UNDO_SEGMENT_COMPARE','1')=='1':m.CFLAGS+=['-DX0X_UNDO_SEGMENT_COMPARE=1']
if os.environ.get('PHASE_SINE_QUARTER','1')=='1':m.CFLAGS+=['-DX0X_PHASE_SINE_QUARTER=1']
if os.environ.get('LIVE_UI','1')=='1':m.CFLAGS+=['-DX0X_EUCLIDEAN_LIVE_UI=1']
project=os.environ.get('EUCLIDEAN_PROJECT')=='1'
if project:m.CFLAGS+=['-DX0X_LOCK_DERIVED_VALUES=1','-DX0X_EUCLIDEAN_PROJECT=1','-DX0X_LOCK_DENSE_PACK=1','-DX0X_LOCK_RELATIVE_PACK=1']
snapshot=project and os.environ.get('EUCLIDEAN_USB_SNAPSHOT')=='1'
live=snapshot and os.environ.get('EUCLIDEAN_LIVE')=='1'
if live:m.CFLAGS+=['-DX0X_EUCLIDEAN_LIVE=1']
if os.environ.get('HELP_PACK')=='1':m.CFLAGS+=['-DX0X_HELP_TEXT_PACK=1']
if snapshot:m.CFLAGS+=['-DX0X_EUCLIDEAN_USB_SNAPSHOT=1','-DX0X_EUCLIDEAN_USB_COMMAND=1','-DX0X_CONTROL_METADATA_PACK=1']
kernel=os.environ.get('EUCLIDEAN_KERNEL')=='1'
if kernel:m.CFLAGS+=['-DX0X_EUCLIDEAN_KERNEL=1']
mode=sys.argv[1];assert mode in ('baseline','synth')
if os.environ.get('AUTO_BREAK')=='1':
 m.CFLAGS+=['-DX0X_AUTO_BREAK_PROTOTYPE=1']
 if os.environ.get('AUTO_BREAK_MIDI')=='1':m.CFLAGS+=['-DX0X_AUTO_BREAK_MIDI=1']
 if os.environ.get('SEQUENCER_SIZE')=='1':m.CFLAGS+=['-DX0X_SEQUENCER_SIZE=1']
 m.O2_UNITS+=['app/compact_auto_break.c','app/auto_break_owner.c']
m.O2_UNITS+=['app/performance_bridge.c','app/mute_control.c','app/gain_ramp.c','app/performance_protocol.c','app/performance_delivery.c','app/performance_journal.c','app/performance_wire.c']
if mode=='synth':m.CFLAGS+=['-DX0X_LOCK_VALUE_PACK=1']
if mode=='synth':m.CFLAGS+=['-DX0X_NATIVE_PORTABLE_RESTORE=1']
if mode=='synth':m.CFLAGS+=['-DX0X_NATIVE_PORTABLE_EXPORT=1']
if mode=='synth':m.CFLAGS+=['-DX0X_LOCK_COORDINATE_PACK=1']
if mode=='synth':m.CFLAGS+=['-DX0X_RESTORE_SEMANTIC_STAGE=1']
if mode=='synth':m.CFLAGS+=['-DX0X_OWNED_BANK_RETRY=1','-DX0X_LOCK_LANE_DICTIONARY=1','-DX0X_NATIVE_PROJECT_BANK=1','-DX0X_PACKED_LOCK_REGISTRY=1','-DX0X_VERIFIED_OTA_CLEANUP=1','-DX0X_USB_FRAME_ADMISSION=1','-DX0X_STAGED_LEGACY_LOAD=1','-DX0X_EMPTY_TAIL_PRESERVATION=1','-DX0X_STACK_STATUS_QUERY=1','-DX0X_CLOCK_EFFECTS_STABILITY=1']
if mode=='synth':m.CFLAGS+=['-DX0X_CLOCK_CUE_PHASE=1']
if mode=='synth':m.CFLAGS+=['-DX0X_CLOCK_ADMISSION_REFERENCE=1']
if mode=='synth':m.CFLAGS+=['-DX0X_CLOCK_ADMISSION_WINDOW=1']
if mode=='synth':m.CFLAGS+=['-DX0X_INPUT_SCAN_TIMING=1']
if mode=='synth':m.CFLAGS+=['-DX0X_INPUT_EVENT_DELIVERY=1']
if mode=='synth':m.CFLAGS+=['-DX0X_COMPOSITION_OUTER_DIAGNOSTICS=1']
if mode=='synth':m.CFLAGS+=['-DX0X_COMPOSITION_ERROR_CLIENTS=1','-DX0X_COMPOSITION_APPLY_ERRORS=1']
if mode=='synth':m.CFLAGS+=['-DX0X_SYNTH_FADE_PROTOTYPE=1','-DX0X_DUAL_SYNTH_PROTOTYPE=1','-DX0X_OCTAVE_FOLD_PROTOTYPE=1','-DX0X_ARP_PROTOTYPE=1','-DX0X_AUDIO_STATUS_QUERY=1','-DX0X_MODULATION_PROTOTYPE=1','-DX0X_MODULATION_PROJECT=1','-DX0X_NOTE_CONSTRAINTS=1','-DX0X_NOTE_CONSTRAINTS_PROJECT=1','-DX0X_SCOPED_NOTES_PROTOTYPE=1','-DX0X_SCOPED_LOCKS_PROTOTYPE=1','-DX0X_SCOPED_LOCKS_PROJECT=1']
if mode=='synth':m.CFLAGS+=['-DX0X_COMPACT_BREAK_CHECKPOINTS=1','-DX0X_CANVAS_PROJECT_IO=1','-DX0X_COMPACT_LOOP_CATALOG=1','-DX0X_POOL_REBALANCE=1','-DX0X_CONTROL_SIZE_PROFILE=1','-DX0X_COMPACT_DISPLAY_CACHE=1','-DX0X_CURRENT_POOL_REBALANCE=1','-DX0X_SHARED_STRIP_RENDER=1','-DX0X_SHARED_LEGACY_DISPATCH=1']
if mode=='synth':
 m.CFLAGS+=['-DX0X_COMPOSITION_REVIEW_UI=1','-DX0X_COMPOSITION_WIRE=1','-DX0X_COMPACT_PARAM_METADATA=1','-DX0X_COMPOSITION_STAGING=1','-DX0X_COMPOSITION_SESSION=1']
 m.CFLAGS+=['-DX0X_SYNTH_DRUM_FIRMWARE=1','-DX0X_MAIN_SAMPLER_SEPARATION=1','-DX0X_MEASURE_NO_BREAK_DSP=1']
 m.CFLAGS+=['-DX0X_WIDER_LOCK_UNDO=1','-DX0X_WIDER_RUNTIME_LOCKS=1','-DX0X_WIDER_RUNTIME_STACK=1','-DX0X_WIDER_HIERARCHY_MEMORY=1','-DX0X_HIERARCHY_UNDO=1','-DX0X_HIERARCHY_PROJECT=1','-DX0X_HIERARCHY_GENERATION=1','-DX0X_HIERARCHY_VARIATION=1','-DX0X_HIERARCHY_FREEZE=1','-DX0X_HIERARCHY_PROGRESSION=1','-DX0X_808_RESTORE_OWNER=1','-DX0X_SOUND_RANDOMISATION=1','-DX0X_EXTENDED_HIERARCHY=1','-DX0X_SPECIALISED_HIERARCHY=1','-DX0X_VOICE_PROFILES=1','-DX0X_HYBRID_MOD_PROFILES=1','-DX0X_NOTE_DOMAIN_PROFILES=1','-DX0X_TIMING_PROFILES=1','-DX0X_TEMPO_PROFILES=1','-DX0X_COMPOSITION_HISTORY=1','-DX0X_COMPOSITION_SETTINGS=1','-DX0X_COMPOSITION_CONTENT=1','-DX0X_COMPOSITION_SCOPE=1','-DX0X_COMPOSITION_CAPTURE=1','-DX0X_COMPOSITION_APPLY=1','-DX0X_COMPOSITION_RESULT=1','-DX0X_GENERATOR_SETTINGS=1','-DX0X_ENGINE_PROFILES=1','-DX0X_STRIP_PROFILES=1','-DX0X_MASTER_RESTORE_OWNER=1']
 m.CFLAGS+=['-DX0X_WIDER_PROJECT_REFERENCE=1']
 m.CFLAGS+=['-DX0X_TILED_MAIN_CANVAS=1','-DX0X_WIDER_LOCK_MEMORY_RESERVATION=1','-DX0X_WIDER_LOCK_STREAM_PROTOTYPE=1','-DX0X_OWNED_UPDATE_RECORD_CLEANUP=1']
 if os.environ.get('CRC_PROFILE','1')!='0':m.CFLAGS+=['-DX0X_WIDER_STREAM_CRC_REUSE=1']
 if os.environ.get('WIRE_PROFILE','1')!='0':m.CFLAGS+=['-DX0X_WIDER_STREAM_WIRE_COLD=1']
 original_tc=m.tc
 def retained_tc(tool,*args):
  if str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:args=('--sort-section=alignment',)+args
  if live and str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:
   args=('-u','ui_euclidean_live_preview','-u','ui_euclidean_live_confirm','-u','ui_euclidean_live_cancel','-u','ui_euclidean_live_status')+args
   if os.environ.get('LIVE_READBACK','1')=='1':args=('-u','ui_euclidean_live_readback')+args
  if snapshot and str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:
   args=('-u','egu_start','-u','euclidean_group_snapshot_process','-u','performance_usb_snapshot_reserve','-u','performance_usb_snapshot_commit','-u','performance_usb_snapshot_release')+args
  if project and str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:args=('-u','ui_euclidean_apply','-u','ui_euclidean_preview','-u','ui_euclidean_apply_guarded','-u','euclidean_wire_begin','-u','euclidean_wire_process','-u','ui_euclidean_group_preview','-u','ui_euclidean_group_apply','-u','ui_euclidean_group_routed','-u','euclidean_group_session_apply','-u','euclidean_group_session_result','-u','euclidean_group_session_deliver','-u','euclidean_group_wire_process')+args
  if kernel and str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:args=('-u','ac8_euclidean_mask')+args
  if tool=='cc' and mode=='synth' and os.environ.get('SEQUENCER_SIZE','0')=='1' and any(str(a).endswith('/seq/sequencer.c') for a in args):args=tuple('-Oz' if str(a)=='-O2' else a for a in args)
  if tool=='cc' and mode=='synth' and os.environ.get('CONTROL_COLD_SIZE','0')=='1' and any(str(a).endswith('/app/'+n+'.c') for a in args for n in ['performance_protocol','performance_wire','performance_delivery']):args=tuple('-Oz' if str(a)=='-O2' else a for a in args)
  if tool=='cc' and any(str(a).endswith('/app/group_names.c') for a in args):args=tuple('-Oz' if str(a)=='-O2' else a for a in args)
  if tool=='cc' and any(str(a).endswith('/app/engine.c') for a in args):args=tuple('-Oz' if str(a)=='-O2' else a for a in args)
  if tool=='cc' and any(str(a).endswith('/x0x.c') for a in args):
   (Path('/out')/'MAIN_UNIT_SIZE_ARGS.txt').write_text('\n'.join(map(str,args+('-Oz',))))
   args=args+('-Oz',)
  if str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:args=('-u','ui_composition_stage','-u','ui_composition_stage_build_readback','-u','ui_composition_apply_readback','-u','ui_composition_apply_routed_readback','-u','ui_composition_session_apply_readback','-u','ui_composition_session_preview_readback','-u','ui_composition_session_changes_readback','-u','ui_composition_session_reasons_readback','-u','ui_composition_apply_routed','-u','ui_composition_session','-u','ui_composition_session_changes','-u','ui_composition_session_reasons')+args
  if str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:args=('-u','engine_performance_motion_readback','-u','engine_performance_group_names_read','-u','engine_performance_group_name_set')+args
  if str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:
   args=(('-u','engine_auto_break_set','-u','engine_auto_break_read','-u','engine_auto_break_undo','-u','engine_auto_break_redo') if os.environ.get('AUTO_BREAK')=='1' else ())+('-Map=/out/full.map','-u','ui_scoped_lock_set','-u','ui_scoped_context_preview','-u','ui_scoped_context_apply','-u','ui_scoped_notes_preview','-u','ui_scoped_notes_apply','-u','engine_pad_constraints_generate','-u','engine_pad_constraints_set','-u','engine_pad_constraints_get','-u','engine_modulation_set','-u','engine_modulation_get','-u','engine_performance_submit','-u','engine_performance_result','-u','engine_performance_readback','-u','engine_performance_submit_guarded','-u','pw_begin','-u','pw_process','-u','engine_performance_config_read','-u','engine_performance_config_apply','-u','engine_performance_config_undo','-u','engine_performance_config_redo','-u','pd_service','-u','pd_pump','-u','pd_abandon','-u','pd_try_enqueue','-u','pg_load','-u','pg_store','-u','engine_performance_enable','-u','project_performance_allow_save','-u','project_performance_save_witness','-u','performance_usb_route','-u','performance_usb_peek','-u','performance_usb_send','-u','performance_usb_read','-u','performance_usb_reserve','-u','performance_usb_commit','-u','performance_usb_cancel','-u','engine_performance_submit_routed','-u','pw_process_routed','-u','pd_service_routed','-u','pu_begin','-u','pu_service','-u','pu_pump','-u','pu_abandon','-u','engine_arp_get','-u','engine_arp_set','-u','engine_fold_get','-u','engine_fold_set','-u','engine_synth_config','-u','engine_synth_get','-u','engine_synth_busy','-u','engine_synth_set','-u','engine_synth_refresh')+args
  if str(tool).endswith('/ld') and str(root/'firmware/app.ld') in [str(a) for a in args]:
   args=('-u','composition_control_label','-u','composition_change_label','-u','composition_diagnostic_label','-u','composition_owner_label','-u','composition_review_value','-u','composition_reason_part','-u','ui_composition_diagnostic_page','-u','ui_composition_diagnostic_readback','-u','composition_capture_error_text','-u','composition_result_page','-u','ui_composition_result_page','-u','ui_composition_result_readback','-u','ui_composition_apply','-u','ui_composition_preview','-u','ui_composition_revalidate','-u','composition_plan','-u','composition_defaults','-u','composition_content_plan','-u','composition_settings_plan','-u','ui_composition_history_commit','-u','ui_tempo_profile_preview','-u','ui_tempo_profile_apply','-u','ui_timing_profile_preview','-u','ui_timing_profile_apply','-u','ui_note_domain_preview','-u','ui_note_domain_apply','-u','ui_hybrid_mod_preview','-u','ui_hybrid_mod_apply','-u','ui_voice_profile_preview','-u','ui_voice_profile_apply','-u','ui_specialised_lock_get','-u','ui_specialised_lock_set','-u','ui_specialised_lock_path','-u','ui_strip_profile_preview','-u','ui_strip_profile_apply','-u','ui_engine_profile_preview','-u','ui_engine_profile_apply','-u','ui_generator_settings_preview','-u','ui_generator_settings_apply','-u','ui_extended_lock_get','-u','ui_extended_lock_set','-u','ui_extended_lock_path','-u','ui_sound_preview','-u','ui_sound_apply','-u','ui_progression_preview','-u','ui_progression_apply','-u','ui_hierarchy_get','-u','ui_hierarchy_set','-u','wider_hierarchy_memory_probe','-u','ui_wider_step_get','-u','ui_wider_step_set','-u','ui_wider_step_alias_locked','-u','wider_lock_memory_probe','-u','wider_stream_prepare','-u','wider_stream_load','-u','wider_stream_inspect')+args
  if str(tool).endswith('/ld') and os.environ.get('TANH_BOOT_EXPAND','1')=='1':args=tuple(root/'firmware/app-tanh-boot.ld' if str(a)==str(root/'firmware/app.ld') else a for a in args)
  if str(tool).endswith('/ld') and os.environ.get('ENGINE_SCRATCH_RAMTEXT','1')=='1':args=tuple(root/'firmware/app-render-scratch.ld' if str(a)==str(root/'firmware/app-tanh-boot.ld') else a for a in args)
  return original_tc(tool,*args)
 m.tc=retained_tc
os.environ.update(JIELI_TOOLCHAIN='/tmp/jieli-linux-toolchains-20260730.1',JIELI_DOCKER='0')
# Experimental runtime measurement; no installer is selected or enabled.
m.CFLAGS+=['-DX0X_LIVE_SETTINGS_READBACK=1','-DX0X_LIVE_EUCLIDEAN_RUNTIME=1','-DX0X_LE_NATIVE_STORAGE=1']
m.CFLAGS+=['-DX0X_STAGGERED_MUTATION=1','-DX0X_NATIVE_CAPSULE_UNPROVISIONED=1']
m.O2_UNITS+=['seq/staggered_mutation.c']
m.CFLAGS+=['-DX0X_FOLLOW_CONTROL=1']
m.O2_UNITS+=['seq/independent_lfo.c','seq/pattern_bank.c','seq/live_euclidean_runtime.c','seq/pattern_nrpn.c']
le_size_units={'app/engine.c','seq/tb3po.c','seq/motion.c','seq/harmony.c','app/performance_bridge.c','app/performance_protocol.c','app/performance_delivery.c','app/performance_journal.c','app/performance_wire.c','app/mute_control.c','app/compact_auto_break.c','app/auto_break_owner.c','app/group_names.c'}
le_previous_tc=m.tc
def le_resource_tc(tool,*args):
 if tool=='cc' and any(any(str(a).endswith('/'+u) for u in le_size_units) for a in args):args=tuple('-Oz' if a=='-O2' else a for a in args)
 if tool=='cc' and any(str(a).endswith('/seq/pattern.c') for a in args):args=tuple('-Oz' if a=='-O2' else a for a in args)
 if tool=='cc' and any(str(a).endswith('/seq/independent_lfo.c') or str(a).endswith('/seq/pattern_nrpn.c') or str(a).endswith('/seq/pattern_bank.c') or str(a).endswith('/seq/live_euclidean_runtime.c') or str(a).endswith('/app/variant.c') for a in args):args=tuple('-Oz' if a=='-O2' else a for a in args)
 if tool=='cc' and any(str(a).endswith('/src/x0x.c') for a in args):args=tuple('-Oz' if a=='-Os' else a for a in args)
 if str(tool).endswith('/ld'):args=('-u','le_runtime_boundary')+args
 return le_previous_tc(tool,*args)
m.tc=le_resource_tc
sys.argv=['tools/build.py','--release','0.2.46-stripfrontv01' if mode=='synth' else '0.1.60-stoppedtrace','--sdk','/sdk']
original_generate=m.generate
def generate_metadata():
 original_generate()
 if os.environ.get('HELP_PACK')=='1':
  import runpy
  runpy.run_path(str(root/'tools/pack_help_text.py'),run_name='__main__')
m.generate=generate_metadata
m.CFLAGS+=['-DX0X_NATIVE_EUCLIDEAN_RING=1']
m.CFLAGS+=['-DX0X_HOME_FILTER_FINE=1']
m.CFLAGS+=['-DX0X_SHARED_CRC32=1']

m.CFLAGS+=['-DX0X_RX_TIMESTAMP_INTEGRATION=1','-DX0X_SHARED_EXP_KERNEL=1','-DX0X_NONBLOCKING_RUNTIME_REPLY=1']
m.O2_UNITS+=['seq/clock_stamp.c','seq/clock_stamp_bridge.c','dsp/shared_exp_kernel.c']
previous_tc=m.tc
def tuned_tc(tool,*args):
 if tool=='cc' and any(str(a).endswith('/seq/clock_stamp.c') or str(a).endswith('/seq/clock_stamp_bridge.c') for a in args):args=tuple('-Oz' if a=='-O2' else a for a in args)
 return previous_tc(tool,*args)
m.tc=tuned_tc
prior_check=m.check
def captured_check(*args):
 errors,notes=prior_check(*args)
 (Path(os.environ['BUILD_RECORD'])/'native-checks.json').write_text(__import__('json').dumps(dict(run_nonce=os.environ['BUILD_NONCE'],errors=errors,notes=notes,image_bytes=len(args[0]),private_package_only=True),indent=2)+'\n')
 return errors,notes
m.check=captured_check

m.CFLAGS+=['-DX0X_FIRST_REJECT_DETAIL=1']
m.CFLAGS+=['-DX0X_USB_RX_TRACE_V1=1']
m.O2_UNITS.remove('dsp/breaks.c')
m.CFLAGS.append('-DX0X_LEGACY_PROJECT_WRAPPER=1')
m.main()

