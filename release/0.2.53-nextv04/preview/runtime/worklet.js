import {followMessage} from './follow-worklet.mjs';
import {observerMemoryMessage} from './observer-memory-worklet.mjs';
import {staggerMessage} from './stagger-worklet.mjs';
import {settingsReadbackMessage,cacheSettingsCheckpoint} from './settings-readback-worklet.mjs?v=standalone253-8619edea';
import {liveEuclideanMessage} from './live-euclidean-worklet.mjs';
import {performanceMotionSnapshot} from './performance-motion.mjs';
import {groupNameMessage,groupNamesSnapshot} from './group-names-runtime.mjs';
import {openLiveRemote,liveRemoteMessage} from './live-remote-worklet.mjs';
import {nativeGroupMessage} from './native-group-worklet.mjs';
import {groupWireMessage} from './group-wire-worklet.mjs';
import {euclideanGroupMessage} from './euclidean-group-worklet.mjs';
import {openEuclidean,euclideanSessionMessage} from './euclidean-session-worklet.mjs';
import {manualProtectionMessage} from './manual-protection-worklet.mjs';
import {acceptPanelInput,acceptProducerSession,validateEngine,releaseRetainedControls} from './boot-input.mjs';
import {copySlots} from './user-slot-data.mjs';
import {userSlotMessage,preloadSlots,slotSnapshot} from './user-slot-worklet.mjs';
import {compositionTransactionMessage,compositionBoundary,compositionReset} from './composition-transaction-worklet.mjs';
import {compositionViewsMessage} from './composition-views-worklet.mjs';
import {drumSendMessage} from './drum-send-worklet.mjs';
import {stripMessage} from './strip-worklet.mjs';
import {progressionMessage} from './progression-worklet.mjs';
import {rhythmMessage} from './rhythm-worklet.mjs';
import {nativeReviewMessage,openNativeReview} from './native-review-worklet.mjs';
import {scopedMessage} from './scoped-worklet.mjs';
// SPDX-License-Identifier: GPL-3.0-only
// X0X in an AudioWorklet: x0x.wasm is the whole FM-1 app (web/emu/x0x_web.c). Each render
// quantum asks it for 128 frames, which runs the device's clock forward; between quanta the page's
// input goes in and, about 30 times a second, the screen, the lights and any saved objects go out.
// The screen reader (fm1-reader's protocol): the page's reader SysEx goes in through web_sysex, and
// what the device says (whole F0..F7 frames from web_said_buf) goes out as soon as it is said.

import { ClockWorkletBridge } from './clock-worklet.mjs';
import { OfflineClockTimeline } from './offline-clock-timeline.mjs';
import { MidiWorkletBridge } from './midi-worklet.mjs';
import { CcInputWorkletBridge } from './cc-input-worklet.mjs';
import { captureImage, restoreImage ,decodeImage,encodeImage} from './project-image.mjs';
const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();

class X0X extends AudioWorkletProcessor {
  constructor(options={}) {
    super();
    this.ex = null;
    this.input = null;
    this.sentBlits = -1;
    this.sentWrites = -1;
    this.lastFrame = 0;
    this.busy = 0;
    this.frames = 0;
    this.variantStrip = 0;
    this.variantViewRevision = 0;
    this.laneView = {pattern:0,lane:0,page:0,viewRevision:0};
    // C has one external undo gesture. Browser panels must not join or finish
    // another panel's gesture; their request namespaces identify the caller.
    this.editOwner = null;
    this.rejectedGestures = new Set();
    this.loadGeneration = 0;
    this.legacyMaster = 2800; // older binaries lack remote MASTER/readback
    this.loading = false;
    this.userSlots=[null,null,null];
    this.midi = new MidiWorkletBridge(() => this.loading ? null : this.ex, m => this.postProducer(m));
    this.ccInput = new CcInputWorkletBridge(() => this.loading ? null : this.ex, m => this.postProducer(m));
    this.performanceClock=new ClockWorkletBridge(()=>this.loading?null:this.ex,m=>this.postProducer(m),()=>this.mem);
    this.offlineClock=new OfflineClockTimeline({enabled:options.processorOptions?.offline===true,session:()=>this.loading?0:this.loadGeneration,snapshot:()=>this.performanceClock.snapshot(),post:m=>this.postProducer(m),deliver:m=>{let reply;new ClockWorkletBridge(()=>this.loading?null:this.ex,r=>{reply=r;},()=>this.mem).message(m);return reply;}});
    this.port.onmessage = (e) => {Promise.resolve(this.onMessage(e.data)).catch(error=>this.port.postMessage({type:'error',message:String(error?.message||error)}));};
  }

  postProducer(m){this.port.postMessage({...m,session:this.loadGeneration});}

  async onMessage(m) {
    if (!m || typeof m !== 'object') return;
    if(acceptPanelInput(this,m)===false)return;
    if(acceptProducerSession(this,m)===false)return;
    if(staggerMessage(this,m))return;
    if(m.type==='follow-command'){followMessage(this,m);return;}
    if(observerMemoryMessage(this,m))return;
    if(m.type==='settings-readback-command'){await settingsReadbackMessage(this,m);return;}
    if(liveEuclideanMessage(this,m))return;
    if(userSlotMessage(this,m))return;
    if(compositionTransactionMessage(this,m))return;
    if(manualProtectionMessage(this,m))return;
    if(nativeReviewMessage(this,m))return;
    if(euclideanSessionMessage(this,m))return;
    if(euclideanGroupMessage(this,m))return;
    if(nativeGroupMessage(this,m))return;
    if(groupWireMessage(this,m))return;
    if(liveRemoteMessage(this,m))return;
    if(rhythmMessage(this,m))return;
    if(progressionMessage(this,m))return;
    if(stripMessage(this,m))return;
    if(drumSendMessage(this,m))return;
    if(compositionViewsMessage(this,m))return;
    if(scopedMessage(this,m))return;
    if (this.offlineClock.message(m)) return;
    if (this.performanceClock.message(m)) return;
    if (this.midi.message(m)) return;
    if (this.ccInput.message(m)) return;
    if(groupNameMessage(this,m))return;
    if(m.type==='performance-command'){
      const fields=['abi','kind','request','index','value','epoch','clock'];
      const valid=fields.every(k=>Number.isInteger(m[k]))&&m.abi===1&&Number.isInteger(m.generation)&&m.generation>=0&&m.generation<=0xffffffff&&
        ['request','epoch','clock'].every(k=>m[k]>=0&&m[k]<=0xffffffff)&&
        ['kind','index','value'].every(k=>m[k]>=0&&m[k]<=0x7fffffff);
      const reply={type:'performance-reply',request:m.request,kind:m.kind,generation:this.loadGeneration,result:valid?-101:-100,token:0,epoch:0,clock:0};
      if(valid){
        if(m.generation!==this.loadGeneration)reply.result=-104;
        else if(this.loading||this.editOwner!==null)reply.result=-102;
        else if(this.ex?.web_performance_command){
          const p=this.ex.web_performance_command(...fields.map(k=>m[k]));
          const v=new DataView(this.mem.buffer,p,24);
          Object.assign(reply,{request:v.getUint32(4,true),result:v.getInt32(8,true),token:v.getUint32(12,true),epoch:v.getUint32(16,true),clock:v.getUint32(20,true)});
          if(reply.token)this.performanceToken=reply.token;
        }
      }
      this.port.postMessage(reply);return;
    }
    if (m.type === 'variant-command' || m.type === 'lane-command' || m.type === 'synth-command' || m.type === 'modulation-command' || m.type === 'constraints-command') {
      const keys = ['abi', 'op', 'request', 'target', 'voice', 'index', 'value'];
      const valid = keys.every(k => Number.isInteger(m[k])) && m.request >= 0 && m.request <= 0xffffffff &&
        m.value >= -0x80000000 && m.value <= 0x7fffffff && m.abi >= 0 && m.abi <= 65535 &&
        m.op >= 0 && m.op <= 65535 && ['target','voice','index'].every(k => m[k] >= 0 && m[k] <= 255);
      const reply = {type:m.type === 'lane-command' ? 'lane-reply' : m.type === 'constraints-command' ? 'constraints-reply' : m.type === 'modulation-command' ? 'modulation-reply' : m.type === 'synth-command' ? 'synth-reply' : 'variant-reply', request:m.request, pageRequest:m.pageRequest, generation:this.loadGeneration, result:valid ? -2 : -1, revision:0, ticket:0};
      if (valid && (m.recover===undefined || m.recover===true&&m.op===4&&['synth-command','modulation-command','constraints-command'].includes(m.type))) {
        const owner = m.type === 'lane-command' ? 'lane' : m.type === 'constraints-command' ? 'constraints' : m.type === 'modulation-command' ? 'modulation' : m.type === 'synth-command' ? 'synth' : `variant-${m.request >>> 30}`;
        const generation=m.generation===undefined?1:m.generation,quarantine=`${generation}:${owner}`;
        if(!Number.isInteger(generation)||generation<0||generation>0xffffffff||generation!==this.loadGeneration){
          reply.result=-3;if(m.op===4)this.rejectedGestures.delete(quarantine);
        }else if(m.recover===true&&(!this.ex?.web_slice_control_state||!this.ex?.web_recovery_input_busy||(this.ex.web_slice_control_state()&~8)||this.ex.web_recovery_input_busy())){
          reply.result=-3;
        }else if (this.loading || this.rejectedGestures.has(quarantine) || (this.editOwner !== null && (this.editOwner !== owner || m.op === 7))) {
          reply.result = -3;
          // Legacy panels post BEGIN/value/END without waiting for BEGIN's
          // reply. Reject the whole refused gesture, even if its value arrives
          // after the original owner has ended. Foreign END never reaches C.
          // The lane panel waits for BEGIN ACK and sends no value/END after a
          // refusal. Only the four legacy variant panels need suffix quarantine.
          if (m.op === 3 && m.type === 'variant-command') this.rejectedGestures.add(quarantine);
          if (m.op === 4) this.rejectedGestures.delete(quarantine);
          // SAVE closes C's external gesture before storage can fail. Require
          // the owner to END first, keeping C and browser ownership consistent.
        } else if (m.type === 'constraints-command' ? this.ex?.web_constraints_command : m.type === 'modulation-command' ? this.ex?.web_modulation_command : m.type === 'synth-command' ? this.ex?.web_synth_command : this.ex?.web_variant_command) {
          const command = m.type === 'constraints-command' ? this.ex.web_constraints_command : m.type === 'modulation-command' ? this.ex.web_modulation_command : m.type === 'synth-command' ? this.ex.web_synth_command : this.ex.web_variant_command;
          const p = command(...keys.map(k => m[k]));
          const view = new DataView(this.mem.buffer, p, 16);
          Object.assign(reply, {request:view.getUint32(0,true), revision:view.getUint32(4,true),
            ticket:view.getUint32(8,true), result:view.getInt32(12,true)});
          if (reply.result >= 0) {
            if (m.op === 20) this.sentWrites = -1; // Replay bank for durable browser acknowledgement, including native no-op saves.
            if (m.op === 3) this.editOwner = owner;
            else if ([4,5,6].includes(m.op)) this.editOwner = null;
          }
        }
      }
      this.port.postMessage(reply);
      return;
    }
    if (m.type === 'lane-select') {
      if (Number.isInteger(m.pattern) && m.pattern >= 0 && m.pattern < 32 &&
          Number.isInteger(m.lane) && m.lane >= 0 && m.lane < 25 &&
          Number.isInteger(m.page) && m.page >= 0 && m.page < 2 &&
          Number.isInteger(m.viewRevision) && m.viewRevision >= 0 && m.viewRevision <= 0xffffffff) {
        this.laneView = {pattern:m.pattern,lane:m.lane,page:m.page,viewRevision:m.viewRevision};
      }
      return;
    }
    if (m.type === 'variant-select') {
      if (Number.isInteger(m.strip) && m.strip >= 0 && m.strip < 25 &&
          (m.viewRevision === undefined || (Number.isInteger(m.viewRevision) && m.viewRevision >= 0 && m.viewRevision <= 0xffffffff))) {
        this.variantStrip = m.strip;
        this.variantViewRevision = m.viewRevision ?? 0;
      }
      return;
    }
    if (m.type === "load") {
      const refuse=message=>{this.port.postMessage({type:'load-refused',generation:this.loadGeneration,loadRequest:m.loadRequest,retainedEngine:!!this.ex,message});throw Error(message);};
      let audio;try{audio=copySlots(m.userSlots===undefined?this.userSlots:m.userSlots);}catch(error){return refuse(error.message);}
      if(m.requireSavedIdle!==undefined&&m.requireSavedIdle!==true)return refuse('Invalid saved-project recovery guard.');
      if(m.requireSavedIdle===true){
        const ex=this.ex,ptr=ex?.web_variant_snapshot?.(0,0,0);
        if(!ptr||!ex.web_slice_control_state||!ex.web_recovery_input_busy)return refuse('Current native project state is unavailable.');
        const state=new Uint32Array(ex.memory.buffer,ptr,20);
        if(state[0]!==1||state[1]!==0||state[3]<8||state[5]||state[6]||ex.web_slice_control_state()||ex.web_recovery_input_busy()||this.editOwner!==null||this.loading)
          return refuse('Stop playback, release controls and save current edits before recovery.');
      }
      // Keep the original MIDI producer alive until its selected route and
      // every posted/latched/queued prefix have completed cleanup.
      if(this.midi.ready||this.midi.flight||this.midi.latched||
         (this.ex?.web_midi_pending&&this.ex.web_midi_pending()))
        refuse('Disconnect the MIDI output and complete cleanup before replacing the engine.');
      if(!Number.isInteger(this.loadGeneration)||this.loadGeneration<0||this.loadGeneration>=0xffffffff)refuse('Switch off and on before replacing the engine again.');
      const generation = ++this.loadGeneration;
      // Every old-generation suffix is now rejected before C. Retain only
      // current-generation refused gestures, bounded by the four namespaces.
      this.rejectedGestures.clear();
      this.ex?.web_composition_session_retire?.();
      compositionReset(this);
      const requestedMaster=m.requireSavedIdle===true ? 0 : this.ex?.web_master_state ? this.ex.web_master_state()&8191 : this.ex ? this.legacyMaster : m.master ?? 2800;
      const masterQ12=Number.isInteger(requestedMaster)&&requestedMaster>=0&&requestedMaster<=4096?requestedMaster:2800;
      // Reset while the old exports are still visible. Already applied edits
      // remain; only unreviewed source-2 ingress and its selectors are cleared.
      this.ccInput.reset();
      this.postProducer({type:'cc-input-reset'});
      this.loading = true;
      this.port.postMessage({type:'load-started',generation,loadRequest:m.loadRequest});
      let memory;
      const now = () => BigInt(Math.round(currentTime * 1e9));
      const wasi = {
        clock_time_get: (id, prec, out) => {
          new DataView(memory.buffer).setBigUint64(out, now(), true);
          return 0;
        },
        fd_write: (fd, iov, n, out) => { new DataView(memory.buffer).setUint32(out, 0, true); return 0; },
        proc_exit: () => {},
      };
      const stub = new Proxy(wasi, { get: (t, k) => (k in t ? t[k] : () => 0) });
      const env = new Proxy({}, { get: () => () => 0 });
      try {
        const { instance } = await WebAssembly.instantiate(m.wasm, { wasi_snapshot_preview1: stub, env });
        if (generation !== this.loadGeneration) return;
        const ex = instance.exports;
        memory = ex.memory;
        if (ex._initialize) ex._initialize();
        validateEngine(ex);
        let defaultsOnlyImage=false;
        if(m.image!==undefined&&m.image!==null){
          const state=decodeImage(m.image);
          defaultsOnlyImage=state.banks===null&&state.current.slice(0,7).every(v=>v===null)&&state.previous.slice(0,7).every(v=>v===null)&&(state.current[7]!==null||state.previous[7]!==null);
          // Load the same validated snapshot used for classification.
          restoreImage(ex,encodeImage(state));
        }
        else {
          if(ex.web_storage_image_version&&Object.keys(m.store||{}).length)throw new Error('A complete project image is required for this engine.');
          const max = ex.web_store_max();
          for (const [obj, bytes] of Object.entries(m.store || {})) {
            const b = new Uint8Array(bytes).subarray(0, max);
            new Uint8Array(memory.buffer, ex.web_store(+obj), b.length).set(b);
            ex.web_store_set_len(+obj, b.length);
          }
        }
        const writes = ex.web_store_writes();
        preloadSlots(ex,audio);
        ex.web_master(masterQ12);
        ex.web_boot();
        const loadResult=ex.web_project_load_result();
        if(m.image!==undefined&&m.image!==null&&loadResult!==0&&!(loadResult===-1&&defaultsOnlyImage))throw new Error('Saved project could not be loaded; original storage was preserved.');
        // Bind and validate the candidate route while the old engine is still
        // the published owner. Any refusal leaves that owner intact.
        openNativeReview({ex,loadGeneration:generation});
        const euclidean=openEuclidean(ex,generation,m.euclideanBoot);
        openLiveRemote(ex,generation,euclidean);
        // Stage every fallible native input reset before publishing exports.
        new CcInputWorkletBridge(()=>ex,()=>{}).reset();
        const nextMidi=new MidiWorkletBridge(()=>this.loading?null:this.ex,m=>this.postProducer(m));
        this.ex = ex;this.userSlots=audio;
        this.legacyMaster=masterQ12;
        this.midi=nextMidi;
        this.mem = memory;
        this.sentBlits=-1;
        this.sentWrites = writes;
        this.editOwner = null;
        // Current-generation refused suffixes remain quarantined until their
        // own END; an older generation cannot finish the new C owner's edit.
        this.loading = false;
        this.ccInput.ready=false;
        await cacheSettingsCheckpoint(this);
        this.settingsCheckpointNeedsRead=!this.settingsCheckpoint;
        this.port.postMessage({ type: "ready",generation,loadRequest:m.loadRequest,euclidean,userSlots:ex.web_user_slot_snapshot?audio.map((_,k)=>slotSnapshot(ex,k)):null });
      } catch (error) {
        if (generation !== this.loadGeneration) return;
        // Failed replacement keeps the old engine and its gesture ownership.
        this.loading = false;
        this.ccInput.reset();
        if(this.ex)openNativeReview(this);
        const euclidean=this.ex?openEuclidean(this.ex,generation,null):null;
        if(this.ex)openLiveRemote(this.ex,generation,euclidean);
        const inputRecovery=m.resetInput===true?releaseRetainedControls(this):null;
        this.port.postMessage({type:'load-failed',generation,loadRequest:m.loadRequest,euclidean,retainedEngine:!!this.ex,inputRecovery,message:String(error?.message||error)});
        throw error;
      }
    } else if (!this.ex) {
      return;
    } else if (m.type === "buttons") {
      if(this.ex.web_buttons_tagged&&Number.isInteger(m.inputTicket)&&m.inputTicket>=1&&m.inputTicket<=0xffffffff)
        this.ex.web_buttons_tagged(m.mask>>>0,m.inputTicket>>>0);
      else this.ex.web_buttons(m.mask >>> 0);
    } else if (m.type === "keys") {
      this.ex.web_keys(m.mask >>> 0);
    } else if (m.type === "enc") {
      this.ex.web_enc(m.role, m.n | 0);
    } else if (m.type === "master") {
      if(!this.loading&&Number.isInteger(m.value)&&m.value>=0&&m.value<=4096){this.ex.web_master(m.value);this.legacyMaster=m.value;}
    } else if(m.type === "master-step") {
      if(!this.loading&&Number.isInteger(m.delta)&&m.delta>=-4096&&m.delta<=4096){
        if(this.ex.web_master_step)this.ex.web_master_step(m.delta);
        else {this.legacyMaster=Math.max(0,Math.min(4096,this.legacyMaster+m.delta));this.ex.web_master(this.legacyMaster);}
      }
    } else if (m.type === "seq-tempo") {
      this.ex.web_seq_set_bpm(Number(m.bpm));
    } else if (m.type === "sysex") {
               // a reader's SysEx, the bytes between F0 and F7
      if(!this.ex.web_sysex_in || !this.ex.web_sysex || !Array.isArray(m.bytes) || m.bytes.length>64 || !m.bytes.every(v=>Number.isInteger(v)&&v>=0&&v<128))return;
      const b = m.bytes.slice();
      new Uint8Array(this.mem.buffer, this.ex.web_sysex_in(), b.length).set(b);
      this.ex.web_sysex(b.length);
    }
  }

  publish() {
    const ex = this.ex;
    const blits = ex.web_blits();
    const msg = { type: "frame", generation:this.loadGeneration, buttons: ex.web_lit_buttons() >>> 0, keys: ex.web_lit_keys() >>> 0, dim: ex.web_dim_keys() >>> 0 };
    if(ex.web_input_ticket)msg.inputTicket=ex.web_input_ticket()>>>0;
    if(ex.web_master_state){const s=ex.web_master_state()>>>0;msg.master={q12:s&8191,owner:(s>>>13)&7,pickupPending:!!(s&65536)};}
    else if(ex.web_master)msg.master={q12:this.legacyMaster,owner:1,pickupPending:false};
    if (ex.web_variant_snapshot) {
      const read = (section,target,voice=0) => {
        const p = ex.web_variant_snapshot(section,target,voice);
        if (!p) return null;
        const v = new Uint32Array(this.mem.buffer,p,20);
        return {abi:v[0],section:v[1],revision:v[2],values:Array.from(v.subarray(4,4+Math.min(v[3],16)))};
      };
      const arrangement = read(5,0);
      msg.variant = {info:read(0,0),strip:this.variantStrip ?? 0,viewRevision:this.variantViewRevision,settings:read(2,this.variantStrip ?? 0),meters:read(3,this.variantStrip ?? 0),
        arrangement,block:arrangement ? read(4,arrangement.values[2]) : null,chord:read(6,0),bass:[read(7,0),read(7,1)],pad:read(8,0)};
      if(ex.web_synth_snapshot){msg.synthContext=ex.web_slice_control_state();msg.synth=[0,1].map(part=>{
        const p=ex.web_synth_snapshot(part);if(!p)return null;
        const v=new Uint32Array(this.mem.buffer,p,20);
        return {abi:v[0],section:v[1],revision:v[2],values:Array.from(v.subarray(4,4+Math.min(v[3],16)))};
      });}
      if (msg.variant.info?.values[0] & 1024) {
        const view = this.laneView;
        msg.variant.laneView = {...view,mode:read(11,0),settings:read(10,view.pattern,view.lane)};
      }
    }
    msg.sync={state:0,bpm:ex.web_seq_bpm(),playing:!!ex.web_seq_playing(),beat:ex.web_seq_beat()};
    if(ex.web_generation_snapshot){
      // Copy each bounded native snapshot before the next query reuses its buffer.
      const query=(page,index)=>{
        const p=ex.web_generation_snapshot(0,page,index);if(!p)return null;
        const raw=new Uint32Array(this.mem.buffer,p,24);
        return raw[0]>0&&raw[0]<=23?Array.from(raw.subarray(1,1+raw[0])):null;
      };
      const caps=query(0,0);
      if(caps&&(caps[7]&1024))msg.scopedLocks={generation:this.loadGeneration,chunks:Array.from({length:15},(_,i)=>query(29,i)),status:query(30,this.scopedSlot??0)};
      if(caps&&(caps[7]&512))msg.constraints={generation:this.loadGeneration,words:query(28,0)};
      if(caps&&(caps[7]&256)){msg.modulationGeneration=this.loadGeneration;msg.modulation=[0,1].map(part=>({
        blocks:Array.from({length:5},(_,block)=>query(26,part*5+block)),status:query(27,part)
      }));}
      const p=ex.web_generation_snapshot(0,25,0);
      if(p){const raw=new Uint32Array(this.mem.buffer,p,24);if(raw[0]===18)msg.audioStatus={words:Array.from(raw.subarray(1,19))};}
    }
    if(ex.web_performance_snapshot){
      const p=ex.web_performance_snapshot();
      if(p){
        const words=Array.from(new Uint32Array(this.mem.buffer,p,80));
        const result=this.performanceToken&&ex.web_performance_result?Array.from(new Uint32Array(this.mem.buffer,ex.web_performance_result(this.performanceToken),9)):null;
        msg.performance={abi:1,generation:this.loadGeneration,readback:words.slice(0,16),configInfo:words.slice(16,21),membership:words.slice(21,45),laneFade:words.slice(45,69),groupFade:words.slice(69,73),launch:words.slice(73,77),context:words[77],protected:!!words[78],result};
      }
    }
    msg.performanceMotion=performanceMotionSnapshot(this,msg.performance);
    msg.groupNames=groupNamesSnapshot(this,msg.performance);
    if (this.ccInput.supported() && typeof ex.web_cc_pending === 'function' && typeof ex.web_cc_stat === 'function') {
      msg.ccInput = {version:ex.web_cc_version() >>> 0,route:this.ccInput.route,ready:this.ccInput.ready,
        pending:ex.web_cc_pending() >>> 0,source:typeof ex.web_cc_source==='function'?Array.from({length:32},(_,i)=>ex.web_cc_source(2,i)>>>0):null,stats:Array.from({length:6},(_,i)=>ex.web_cc_stat(i) >>> 0)};
    }
    if (this.frames >= 44100) {                       // the share of real time spent running the device
      msg.load = Math.round(100 * this.busy / (this.frames / 44.1));
      this.busy = this.frames = 0;
    }
    const transfer = [];
    if (blits !== this.sentBlits) {
      this.sentBlits = blits;
      msg.fb = new Uint16Array(this.mem.buffer, ex.web_fb(), 240 * 240).slice();
      transfer.push(msg.fb.buffer);
    }
    const writes = ex.web_store_writes();
    if (writes !== this.sentWrites) {
      this.sentWrites = writes;
      this.settingsCheckpointNeedsRead=true;
      if(ex.web_storage_image_version)msg.image=captureImage(ex);
      else {
        msg.store = {};
        for (let o = 0; o < ex.web_nobj(); o++) {
          const n = ex.web_store_len(o);
          if (n >= 0) msg.store[o] = new Uint8Array(this.mem.buffer, ex.web_store(o), n).slice();
        }
      }
    }
    this.port.postMessage(msg, transfer);
  }

  process(inputs, outputs) {
    if (!this.ex) return true;
    const out = outputs[0];
    const n = out[0].length;
    const t0 = clock();
    this.offlineClock.beforeQuantum();
    this.ex.web_render(n);
    if(this.settingsCheckpointNeedsRead&&!this.settingsCheckpointPending&&this.ex.web_generation_snapshot){
      const p=this.ex.web_generation_snapshot(0,32,0);
      if(p){const m=new Uint32Array(this.ex.memory.buffer,p+4,24);
        if(m[5]===1&&m[6]===0x3153444c&&m[13]===1&&m[23]===0&&m[12]===m[14]){
          this.settingsCheckpointNeedsRead=false;this.settingsCheckpointPending=true;
          cacheSettingsCheckpoint(this).finally(()=>{this.settingsCheckpointPending=false;});
        }
      }
    }
    this.offlineClock.afterQuantum(n);
    compositionBoundary(this);
    this.midi.tick();
    this.busy += clock() - t0;
    this.frames += n;
    const said = this.ex.web_said_len ? this.ex.web_said_len() : 0;
    if (said) {                                       // what the device said for the reader
      const bytes = new Uint8Array(this.mem.buffer, this.ex.web_said_buf(), said).slice();
      this.ex.web_said_clear();
      this.port.postMessage({ type: "said", bytes }, [bytes.buffer]);
    }
    out[0].set(new Float32Array(this.mem.buffer, this.ex.web_out_l(), n));
    if (out[1]) out[1].set(new Float32Array(this.mem.buffer, this.ex.web_out_r(), n));

    if (currentTime - this.lastFrame >= 1 / 30) {
      this.lastFrame = currentTime;
      this.publish();
    }
    return true;
  }
}

registerProcessor("x0x", X0X);
