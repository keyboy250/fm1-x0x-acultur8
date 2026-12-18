/* Experimental RAM codec only. No flash driver, controller or project binding. */
#pragma once
#include <stdint.h>
#ifndef WL_MEMORY_ALREADY_DECLARED
#include <string.h>
#endif
enum {WL_SECTOR=4096,WL_CHUNKS=4,WL_BODY=3584,WL_BANK=16384,WL_CAPACITY=14336};
enum {WL_OK=0,WL_INVALID=-1,WL_UNSUPPORTED=-2,WL_FULL=-3,WL_EMPTY=-4};
#define WL_MAGIC 0x31424c57u
#ifndef WL_WIRE_COLD
#define WL_WIRE_COLD
#endif
static WL_WIRE_COLD uint32_t wl_u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static WL_WIRE_COLD void wl_put32(uint8_t *p,uint32_t value){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(value>>(8*i));}
static uint32_t wl_crc(const uint8_t *p,unsigned bytes){
#ifdef WL_CRC32_REUSE
 return WL_CRC32_REUSE(p,bytes);
#else
 uint32_t crc=~0u;while(bytes--){crc^=*p++;for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}return ~crc;
#endif
}
/* Every sector's last256 bytes stay erased, including unused chunks. Current
 * loader cleanup and SPL record positions must never receive payload bytes. */
static int wl_pack(uint8_t *bank,const uint8_t *payload,unsigned bytes,uint32_t generation){
 if(!bank||!payload||!bytes||bytes>WL_CAPACITY||!generation)return WL_INVALID;
 memset(bank,0xff,WL_BANK);unsigned chunks=(bytes+WL_BODY-1)/WL_BODY;
 uint32_t whole=wl_crc(payload,bytes);
 for(unsigned chunk=0,offset=0;chunk<chunks;chunk++){
  unsigned count=bytes-offset;if(count>WL_BODY)count=WL_BODY;
  uint8_t *sector=bank+chunk*WL_SECTOR;
  wl_put32(sector,WL_MAGIC);sector[4]=1;sector[5]=0;sector[6]=(uint8_t)chunk;sector[7]=(uint8_t)chunks;
  wl_put32(sector+8,generation);wl_put32(sector+12,bytes);wl_put32(sector+16,count);
  wl_put32(sector+20,wl_crc(payload+offset,count));wl_put32(sector+24,whole);
  wl_put32(sector+28,wl_crc(sector,28));memcpy(sector+256,payload+offset,count);offset+=count;
 }
 return WL_OK;
}
/* Validate the entire bank before changing output or metadata. Input is an
 * immutable snapshot. Output is caller-owned staging, separate from the bank. */
static int wl_unpack(const uint8_t *bank,uint8_t *out,unsigned capacity,unsigned *bytes,uint32_t *generation){
 if(!bank||!out||!bytes||!generation)return WL_INVALID;
 if(wl_u32(bank)!=WL_MAGIC){
  for(unsigned i=0;i<WL_BANK;i++)if(bank[i]!=0xff)return WL_INVALID;
  return WL_EMPTY;
 }
 if(wl_crc(bank,28)!=wl_u32(bank+28))return WL_INVALID;
 if(bank[4]!=1||bank[5])return WL_UNSUPPORTED;
 unsigned length=wl_u32(bank+12),chunks=bank[7];uint32_t gen=wl_u32(bank+8),whole=wl_u32(bank+24);
 if(!length||length>WL_CAPACITY||!gen||chunks!=(length+WL_BODY-1)/WL_BODY)return WL_INVALID;
 if(length>capacity)return WL_FULL;
 for(unsigned chunk=0,offset=0;chunk<WL_CHUNKS;chunk++){
  const uint8_t *sector=bank+chunk*WL_SECTOR;
  for(unsigned i=0xf00;i<WL_SECTOR;i++)if(sector[i]!=0xff)return WL_INVALID;
  if(chunk>=chunks){for(unsigned i=0;i<0xf00;i++)if(sector[i]!=0xff)return WL_INVALID;continue;}
  unsigned count=length-offset;if(count>WL_BODY)count=WL_BODY;
  if(wl_u32(sector)!=WL_MAGIC||sector[4]!=1||sector[5]||sector[6]!=chunk||sector[7]!=chunks||
     wl_u32(sector+8)!=gen||wl_u32(sector+12)!=length||wl_u32(sector+16)!=count||
     wl_u32(sector+24)!=whole||wl_crc(sector,28)!=wl_u32(sector+28)||
     wl_crc(sector+256,count)!=wl_u32(sector+20))return WL_INVALID;
  for(unsigned i=32;i<256;i++)if(sector[i]!=0xff)return WL_INVALID;
  for(unsigned i=256+count;i<0xf00;i++)if(sector[i]!=0xff)return WL_INVALID;
  offset+=count;
 }
 /* Whole payload CRC without a full-size temporary allocation. */
 uint32_t crc=~0u;
 for(unsigned i=0;i<length;i++){
  crc^=bank[(i/WL_BODY)*WL_SECTOR+256+i%WL_BODY];
  for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
 }
 if(~crc!=whole)return WL_INVALID;
 for(unsigned i=0;i<length;i++)out[i]=bank[(i/WL_BODY)*WL_SECTOR+256+i%WL_BODY];
 *bytes=length;*generation=gen;return WL_OK;
}
