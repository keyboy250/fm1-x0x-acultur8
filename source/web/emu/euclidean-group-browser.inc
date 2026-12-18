/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-private whole-group recovery. It wraps one native staged transaction;
 * it is not a device MIDI namespace and never loops over lane Apply calls. */
#define EG_VERSION 2u
#define EG_MAX_EDITS (25u*64u)
#define EG_MAX_WORDS (13u+EG_MAX_EDITS)
#define EG_MAX_REQUEST (7u+5u*EG_MAX_WORDS)
#define EG_MAX_REPLY 77u
static uint8_t eg_input[EG_MAX_REQUEST],eg_output[EG_MAX_REPLY];
static uint32_t eg_words[EG_MAX_WORDS],eg_meta[5],eg_highwater,eg_next;
static struct {uint32_t id,n,rc,count;uint8_t bytes[EG_MAX_REQUEST];} eg_cache[EW_CACHE];
static int eg_decode(unsigned n,unsigned *op,unsigned *words){
 if(n<12||n>EG_MAX_REQUEST||eg_input[0]!=EG_VERSION||(n-7u)%5u)return EW_FRAME;
 *op=eg_input[1];*words=(n-7u)/5u;
 if((*op!=EW_CAPS&&*op!=EW_APPLY&&*op!=EW_RESULT)||(*op==EW_CAPS&&*words!=1)||(*op==EW_RESULT&&*words!=6)||(*op==EW_APPLY&&*words<13))return EW_FRAME;
 for(unsigned i=0;i<*words;i++)if(!ew_read(eg_input+2+5*i,eg_words+i))return EW_FRAME;
 uint32_t crc;if(!ew_read(eg_input+n-5,&crc)||crc!=ew_crc(eg_input,n-5))return EW_FRAME;
 if(*op==EW_APPLY&&eg_words[12]!=*words-13u)return EW_FRAME;return EW_OK;
}
static void eg_encode(const ew_reply *r,uint32_t *written){
 eg_output[0]=EG_VERSION;eg_output[1]=(uint8_t)(64u|r->op);
 for(unsigned i=0;i<4;i++)ew_word(eg_output+2+5*i,ew.boot[i]);
 ew_word(eg_output+22,r->id);ew_word(eg_output+27,r->code);
 for(unsigned i=0;i<r->n;i++)ew_word(eg_output+32+5*i,r->w[i]);
 *written=32+5*r->n;ew_word(eg_output+*written,ew_crc(eg_output,*written));*written+=5;
}
static void eg_handle(unsigned op,unsigned words,unsigned n,ew_reply *r){
 r->op=op;r->id=eg_words[op==EW_CAPS?0:4];
 if(!r->id){r->code=EW_ID;return;}
 if(op==EW_CAPS){uint32_t caps[8]={1,web_eu_ready,EW_CACHE,EG_MAX_REQUEST,EG_MAX_REPLY,eg_highwater,0x1ffffffu,1};memcpy(r->w,caps,sizeof caps);r->n=8;return;}
 if(memcmp(eg_words,ew.boot,sizeof ew.boot)){r->code=EW_SESSION;return;}
 uint32_t id=op==EW_RESULT?eg_words[5]:r->id;
 if(!id){r->code=EW_ID;return;}
 for(unsigned i=0;i<EW_CACHE;i++)if(eg_cache[i].id==id){
  if(op==EW_APPLY&&(eg_cache[i].n!=n||memcmp(eg_cache[i].bytes,eg_input,n))){r->code=EW_CONFLICT;return;}
  unsigned at=0;if(op==EW_RESULT)r->w[at++]=id;r->w[at++]=eg_cache[i].rc;r->w[at++]=eg_cache[i].count;r->n=at;return;
 }
 if(op==EW_RESULT){r->code=id<=eg_highwater?EW_EXPIRED:EW_MISSING;r->w[0]=id;r->n=1;return;}
 if(id<=eg_highwater){r->code=EW_EXPIRED;return;}
 unsigned count=eg_words[12];int rc=VR_INVALID;
 if(count<=EG_MAX_EDITS&&words==13u+count){
  memcpy(rhythm_edits,eg_words+13,count*sizeof(uint32_t));
  rc=web_rhythm_apply(eg_words[5],eg_words[6],eg_words[8],eg_words[9],eg_words[10],eg_words[11],0,eg_words[7],count);
 }
 unsigned slot=eg_next;eg_next=(eg_next+1u)%EW_CACHE;eg_highwater=id;
 eg_cache[slot].id=id;eg_cache[slot].n=n;eg_cache[slot].rc=(uint32_t)rc;eg_cache[slot].count=rc==VR_OK?count:0;
 memcpy(eg_cache[slot].bytes,eg_input,n);r->w[0]=(uint32_t)rc;r->w[1]=eg_cache[slot].count;r->n=2;
}
__attribute__((used,visibility("default"))) uint8_t *web_euclidean_group_input(void){return eg_input;}
__attribute__((used,visibility("default"))) uint32_t *web_euclidean_group_exchange(unsigned n,uint32_t route){
 uint32_t written=0;unsigned op=0,words=0;int rc=eg_decode(n,&op,&words);
 if(!rc&&(!web_eu_ready||!web_eu_current(0,0,route)))rc=EW_ROUTE;
 /* Already-admitted retries and RESULT stay readable during pending input. */
 if(!rc&&op==EW_APPLY&&eg_words[4]>eg_highwater&&web_recovery_input_busy())rc=EW_WAIT;
 if(!rc){ew_reply reply={0};eg_handle(op,words,n,&reply);eg_encode(&reply,&written);}
 eg_meta[0]=1;eg_meta[1]=(uint32_t)rc;eg_meta[2]=written;eg_meta[3]=web_eu_route;eg_meta[4]=(uint32_t)(uintptr_t)eg_output;return eg_meta;
}
