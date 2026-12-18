/* Browser-only transactional PCM import. Worklet message execution excludes
 * render while pointers are published. No physical IRQ/flash API is assigned. */
static struct {
    uint8_t *data[PLAT_SLOT_ZONES];uint32_t n[PLAT_SLOT_ZONES],rate[PLAT_SLOT_ZONES];
    unsigned count,next,total,token;int slot;char name[9];
} user_slot_stage={.slot=-1};
static uint32_t user_slot_serial,user_slot_words[8+PLAT_SLOT_ZONES*3];
static void user_slot_discard(void){
    for(unsigned z=0;z<PLAT_SLOT_ZONES;z++){free(user_slot_stage.data[z]);user_slot_stage.data[z]=0;}
    user_slot_stage.slot=-1;
}
static int user_slot_idle(void){
    if(!browser_wider_booted)return VR_OK;
    if(project_write_protected())return VR_PROTECTED;
    if(web_slice_control_state())return VR_BUSY;
#ifdef X0X_BROWSER_RECOVERY_INPUT
    if(web_recovery_input_busy())return VR_BUSY;
#endif
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_user_slot_begin(unsigned abi,unsigned slot,unsigned count){
    if(abi!=1||slot>=PLAT_NSLOTS||count>PLAT_SLOT_ZONES)return VR_INVALID;
    if(user_slot_stage.slot>=0||user_slot_serial==UINT32_MAX)return VR_BUSY;
    int rc=user_slot_idle();if(rc)return rc;
    unsigned length=0;while(length<8&&web_name[length]){
        unsigned c=(uint8_t)web_name[length];if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return VR_INVALID;length++;
    }
    if(web_name[8]||(!length&&count)||(length&&!count))return VR_INVALID;
    user_slot_stage.slot=(int)slot;user_slot_stage.count=count;user_slot_stage.next=user_slot_stage.total=0;
    memcpy(user_slot_stage.name,web_name,9);user_slot_stage.token=++user_slot_serial;return VR_OK;
}
__attribute__((used,visibility("default"))) unsigned web_user_slot_token(void){return user_slot_stage.slot<0?0:user_slot_stage.token;}
__attribute__((used,visibility("default"))) int web_user_slot_zone(unsigned token,unsigned zone,unsigned n,unsigned rate){
    if(user_slot_stage.slot<0||token!=user_slot_stage.token||zone!=user_slot_stage.next||zone>=user_slot_stage.count||!n||n>WEB_SLOT_MAX-user_slot_stage.total||rate!=22050)return VR_INVALID;
    uint8_t *encoded=calloc(1,(n+1u)/2u+1u);if(!encoded)return VR_FULL;
    ima_encode(web_pcm,n,encoded);user_slot_stage.data[zone]=encoded;user_slot_stage.n[zone]=n;user_slot_stage.rate[zone]=rate;user_slot_stage.total+=n;user_slot_stage.next++;return VR_OK;
}
__attribute__((used,visibility("default"))) int web_user_slot_abort(unsigned token){
    if(user_slot_stage.slot<0||token!=user_slot_stage.token)return VR_INVALID;user_slot_discard();return VR_OK;
}
__attribute__((used,visibility("default"))) int web_user_slot_commit(unsigned token){
    if(user_slot_stage.slot<0||token!=user_slot_stage.token||user_slot_stage.next!=user_slot_stage.count)return VR_INVALID;
    int rc=user_slot_idle();if(rc)return rc;
    unsigned slot=(unsigned)user_slot_stage.slot;
    if(slot==0&&engine_queue_space()<1)return VR_BUSY;
    for(unsigned z=0;z<PLAT_SLOT_ZONES;z++){
        uint8_t *old=slot_data[slot][z];slot_data[slot][z]=user_slot_stage.data[z];user_slot_stage.data[z]=0;
        slot_n[slot][z]=z<user_slot_stage.count?user_slot_stage.n[z]:0;slot_rate[slot][z]=z<user_slot_stage.count?user_slot_stage.rate[z]:0;free(old);
    }
    slot_nz[slot]=user_slot_stage.count;slot_is_img[slot]=0;memcpy(slot_name[slot],user_slot_stage.name,9);user_slot_stage.slot=-1;
    if(browser_wider_booted){engine_brk_loops();if(slot==0)(void)engine_kick_restore();}return VR_OK;
}
__attribute__((used,visibility("default"))) uint32_t *web_user_slot_snapshot(unsigned slot){
    if(slot>=PLAT_NSLOTS)return 0;unsigned count=plat_slot_zones(slot);if(count>PLAT_SLOT_ZONES)return 0;
    memset(user_slot_words,0,sizeof user_slot_words);user_slot_words[0]=1;user_slot_words[1]=slot;user_slot_words[2]=count;
    char name[9]={0};
    for(unsigned z=0;z<count;z++){
        uint32_t n=0,rate=0;char zone_name[9]={0};const uint8_t *data=plat_slot(slot,z,&n,&rate,zone_name);
        if(!data||!n||n>WEB_SLOT_MAX-user_slot_words[3]||rate!=22050)return 0;
        uint32_t hash=2166136261u;for(unsigned i=0;i<(n+1u)/2u;i++)hash=(hash^data[i])*16777619u;
        user_slot_words[8+z*3]=n;user_slot_words[9+z*3]=rate;user_slot_words[10+z*3]=hash;
        user_slot_words[3]+=n;if(!z){memcpy(name,zone_name,9);hash=(hash^n)*16777619u;hash=(hash^rate)*16777619u;user_slot_words[4]=hash?hash:1;}
    }
    for(unsigned i=0;i<8;i++)user_slot_words[5+i/4]|=(uint32_t)(uint8_t)name[i]<<((i%4)*8);
    if(slot==0)user_slot_words[7]=engine_kick_sample_fingerprint();
    return user_slot_words;
}
