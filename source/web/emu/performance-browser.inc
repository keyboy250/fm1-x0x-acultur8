/* SPDX-License-Identifier: GPL-3.0-only */
/* Private browser ABI1; no physical command/CC address is allocated. */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "../../firmware/src/app/performance_readback.h"
#include "../../firmware/src/app/performance_settings.h"
typedef char web_pb_readback_size[(sizeof(performance_readback)==64)?1:-1];
typedef char web_pb_config_info_size[(sizeof(performance_config_info)==20)?1:-1];
typedef char web_pb_result_size[(sizeof(performance_result)==32)?1:-1];
static uint32_t web_performance_words[80],web_performance_reply[6],web_performance_result_words[9];
__attribute__((used,visibility("default"))) uint32_t *web_performance_snapshot(void)
{
    performance_readback rb;mc_config config;performance_config_info info;
    if(engine_performance_readback(&rb) || engine_performance_config_read(&config,&info) || rb.epoch!=info.epoch)return 0;
    memset(web_performance_words,0,sizeof web_performance_words);
    memcpy(web_performance_words,&rb,sizeof rb);
    memcpy(web_performance_words+16,&info,sizeof info);
    for(unsigned i=0;i<24;i++){web_performance_words[21+i]=config.group[i];web_performance_words[45+i]=config.lane_fade[i];}
    for(unsigned i=0;i<4;i++){web_performance_words[69+i]=config.group_fade[i];web_performance_words[73+i]=config.group_launch[i];}
    web_performance_words[77]=web_slice_control_state();web_performance_words[78]=(unsigned)project_write_protected();
    return web_performance_words;
}
/* Kinds1..3: explicit manual/solo/group intent.4..7: config field.8: enable.
 * 9/10: native config Undo/Redo.11: explicit unsupported seek (never emulated).
 * Native submit/config return codes retain their separate documented domains. */
__attribute__((used,visibility("default"))) uint32_t *web_performance_command(
    int abi,int kind,uint32_t request,int index,int value,uint32_t epoch,uint32_t clock)
{
    performance_readback rb;mc_config config;performance_config_info info;
    uint32_t token=0;int rc=-100;
    if(abi!=1){rc=-101;goto done;}
    if(kind<1 || kind>11 || index<0 || value<0)goto done;
    if(project_write_protected()){rc=-103;goto done;}
    if((web_slice_control_state()&24u) || external_edit){rc=-102;goto done;}
    if(kind<=3 || kind==11){
        rc=engine_performance_submit_guarded(kind==11?3u:(unsigned)kind-1u,(unsigned)index,(unsigned)value,epoch,clock,&token);
        goto done;
    }
    if(kind==8){if(index || value>1)goto done;rc=engine_performance_enable((unsigned)value,epoch,clock);goto done;}
    if(kind==9 || kind==10){if(index || value)goto done;rc=kind==9?engine_performance_config_undo(epoch,clock):engine_performance_config_redo(epoch,clock);goto done;}
    if(engine_performance_config_read(&config,&info)){rc=-101;goto done;}
    if(kind==4 || kind==5){if(index>=24 || value>=5)goto done;
        if(kind==4)config.group[index]=(uint8_t)value;else config.lane_fade[index]=(uint8_t)value;
    }else{if(index>=4 || value>=(kind==6?5:3))goto done;
        if(kind==6)config.group_fade[index]=(uint8_t)value;else config.group_launch[index]=(uint8_t)value;
    }
    rc=engine_performance_config_apply(&config,epoch,clock);
done:
    engine_performance_readback(&rb);
    web_performance_reply[0]=1;web_performance_reply[1]=request;web_performance_reply[2]=(uint32_t)rc;
    web_performance_reply[3]=token;web_performance_reply[4]=rb.epoch;web_performance_reply[5]=rb.clock;
    return web_performance_reply;
}
__attribute__((used,visibility("default"))) uint32_t *web_performance_result(uint32_t token)
{
    performance_result result;memset(&result,0,sizeof result);
    int rc=engine_performance_result(token,&result);
    web_performance_result_words[0]=(uint32_t)rc;
    memcpy(web_performance_result_words+1,&result,sizeof result);
    return web_performance_result_words;
}
#endif

#ifdef X0X_NAMED_GROUPS
static uint32_t web_group_name_words[14],web_group_name_reply[4];
__attribute__((used,visibility("default"))) uint32_t *web_group_names_snapshot(void){
 group_names_readback rb;memset(&rb,0,sizeof rb);int rc=engine_performance_group_names_read(&rb);
 memset(web_group_name_words,0,sizeof web_group_name_words);web_group_name_words[0]=1;web_group_name_words[1]=(uint32_t)rc;web_group_name_words[2]=rb.epoch;web_group_name_words[3]=rb.clock;
 if(!rc)memcpy(web_group_name_words+4,&rb.names,sizeof rb.names);return web_group_name_words;
}
__attribute__((used,visibility("default"))) uint32_t *web_group_name_set(int abi,unsigned group,uint32_t low,uint32_t high,uint32_t epoch,uint32_t clock){
 uint8_t name[8];for(unsigned i=0;i<4;i++){name[i]=(uint8_t)(low>>(8*i));name[i+4]=(uint8_t)(high>>(8*i));}
 int rc=abi!=1?-101:project_write_protected()?-103:(web_slice_control_state()&24u)||external_edit?-102:engine_performance_group_name_set(group,name,epoch,clock);
 web_group_name_reply[0]=1;web_group_name_reply[1]=(uint32_t)rc;web_group_name_reply[2]=epoch;web_group_name_reply[3]=clock;return web_group_name_reply;
}
#endif

#ifdef X0X_PERFORMANCE_MOTION_READBACK
static struct {int32_t result;performance_motion_readback data;} web_motion;
__attribute__((used,visibility("default"))) uint32_t *web_performance_motion_snapshot(void){
 web_motion.result=engine_performance_motion_readback(&web_motion.data);
 if(web_motion.result)memset(&web_motion.data,0,sizeof web_motion.data);
 return (uint32_t *)&web_motion;
}
#endif
