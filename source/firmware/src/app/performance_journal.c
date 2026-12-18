#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_journal.h"
#include <string.h>
typedef char pg_config_bytes[(sizeof(mc_config)==58)?1:-1];
static uint32_t pg_u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void pg_put(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t pg_crc(const uint8_t *p,unsigned n){return x0x_crc32_continue(0,p,n);}
static int pg_valid(const mc_config *c){return mc_config_valid(c) && !c->group[24] && !c->lane_fade[24];}
/* Return missing for erased/torn known records, unsupported for unknown data. */
static int pg_decode(const uint8_t *p,const uint32_t base[4],mc_config *out,uint32_t *generation){
 static const uint8_t prefix[8]={'A','C','M','G',1,0,58,0};
 unsigned erased=1;for(unsigned i=0;i<PG_BYTES;i++)if(p[i]!=255)erased=0;if(erased)return PG_MISSING;
 if(p[0]==255)return PG_MISSING; /* erased leading magic cannot be a committed record */
 unsigned cut=0;while(cut<8 && p[cut]==prefix[cut])cut++;
 if(cut<8){
  unsigned tail_erased=1;for(unsigned i=cut;i<PG_BYTES;i++)if(p[i]!=255)tail_erased=0;
  return tail_erased?PG_MISSING:PG_UNSUPPORTED;
 }
 if(pg_u32(p+92)!=0xc0deac81u || pg_u32(p+88)!=pg_crc(p,88))return PG_MISSING;
 if(p[86] || p[87])return PG_UNSUPPORTED;
 for(unsigned i=0;i<4;i++)if(pg_u32(p+8+4*i)!=base[i])return PG_FOREIGN;
 uint32_t gen=pg_u32(p+24);mc_config c;memcpy(&c,p+28,sizeof c);
 if(!gen || !pg_valid(&c))return PG_INVALID;
 *generation=gen;*out=c;return PG_OK;
}
static int pg_select(const pg_io *io,const uint32_t base[4],mc_config *out,uint32_t *generation,unsigned *active){
 uint8_t data[PG_BYTES];mc_config candidates[2];uint32_t gen[2]={0};int valid[2];
 for(unsigned i=0;i<2;i++){
  if(io->read(io->ctx,i,data,sizeof data))return PG_IO;
  valid[i]=pg_decode(data,base,&candidates[i],&gen[i]);if(valid[i]<0)return valid[i];
 }
 if(valid[0] && valid[1])return PG_MISSING;
 unsigned slot=valid[0]?1:valid[1]?0:gen[1]>gen[0]?1:0;
 if(!valid[0] && !valid[1] && gen[0]==gen[1] && memcmp(&candidates[0],&candidates[1],sizeof *out))return PG_CONFLICT;
 *out=candidates[slot];*generation=gen[slot];*active=slot;return PG_OK;
}
int pg_load(const pg_io *io,const uint32_t base[4],mc_config *out,uint32_t *generation){
 if(!io || !io->read || !base || !out || !generation || !(base[0]|base[1]|base[2]|base[3]))return PG_INVALID;
 mc_config c;uint32_t gen;unsigned active;int rc=pg_select(io,base,&c,&gen,&active);
 if(!rc){*out=c;*generation=gen;}return rc;
}
int pg_store(const pg_io *io,const uint32_t base[4],const mc_config *config,uint32_t *generation){
 if(!io || !io->read || !io->erase || !io->write || !base || !config || !generation || !(base[0]|base[1]|base[2]|base[3]) || !pg_valid(config))return PG_INVALID;
 mc_config old;uint32_t gen=0;unsigned active=1;int rc=pg_select(io,base,&old,&gen,&active);
 if(rc!=PG_OK && rc!=PG_MISSING)return rc;
 if(rc==PG_OK && !memcmp(&old,config,sizeof old)){*generation=gen;return PG_OK;}
 if(gen==UINT32_MAX)return PG_EXHAUSTED;
 unsigned target=active^1u;uint8_t data[PG_BYTES],verify[PG_BYTES];memset(data,0,sizeof data);
 memcpy(data,"ACMG",4);data[4]=1;data[6]=58;for(unsigned i=0;i<4;i++)pg_put(data+8+i*4,base[i]);pg_put(data+24,gen+1);memcpy(data+28,config,sizeof *config);pg_put(data+88,pg_crc(data,88));pg_put(data+92,0xc0deac81u);
 if(io->erase(io->ctx,target) || io->write(io->ctx,target,0,data,92) || io->read(io->ctx,target,verify,sizeof verify) || memcmp(data,verify,92))return PG_IO;
 if(io->write(io->ctx,target,92,data+92,4) || io->read(io->ctx,target,verify,sizeof verify) || memcmp(data,verify,sizeof data))return PG_IO;
 *generation=gen+1;return PG_OK;
}
#endif
