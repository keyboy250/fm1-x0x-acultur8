#pragma once
/* Private prepared publication packets, not a wire format or CC assignment. */
enum {CA_PARAM,CA_STRIP,CA_PHASE,CA_KICK_PACKET,CA_ARR_PACKET,CA_TIMING_PACKET};
enum {CA_MUSIC=1,CA_KICK=2,CA_CONSTRAINTS=4,CA_ARR=8,CA_TIMING=16};
enum {CA_MAX_COMMANDS=480};
typedef struct {uint32_t count,flags;uint8_t phase,fold,arp,modulation;uint32_t packet[CA_MAX_COMMANDS];} ca_publication;
uint32_t engine_composition_packet(unsigned kind,unsigned target,unsigned voice,unsigned index,unsigned value);
void engine_composition_publish(const void *data,const ca_publication *publication,const tempo_owner *tempo);
