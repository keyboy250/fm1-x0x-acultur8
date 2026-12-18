/* SPDX-License-Identifier: GPL-3.0-only */
#include "group_names.h"
#include <string.h>
/* The target C library has no memmove. These fixed-size byte records may alias;
 * copy in address order without relying on another runtime symbol. */
static void gn_move(void *destination,const void *source,unsigned bytes){
 uint8_t *out=destination;const uint8_t *in=source;
 if((uintptr_t)out<=(uintptr_t)in){for(unsigned i=0;i<bytes;i++)out[i]=in[i];}
 else{while(bytes){bytes--;out[bytes]=in[bytes];}}
}

static int printable(const uint8_t *s,unsigned bytes){for(unsigned i=0;i<bytes;i++)if(s[i]<32u||s[i]>126u)return 0;return 1;}
static const group_names gn_default_names={GN_MAGIC,1,GN_BYTES,{"GROUP 1 ","GROUP 2 ","GROUP 3 ","GROUP 4 "}};
void gn_defaults(group_names *out){if(out)*out=gn_default_names;}
int gn_valid(const group_names *names){return names&&names->magic==GN_MAGIC&&names->version==1&&names->bytes==GN_BYTES&&printable(&names->name[0][0],GN_GROUPS*GN_WIDTH);}
int gn_is_default(const group_names *names){return names&&!memcmp(names,&gn_default_names,sizeof *names);}
int gn_set(group_names *names,unsigned group,const uint8_t value[GN_WIDTH]){
 int changed=gn_change(names,group,value);if(changed>0)gn_move(names->name[group],value,GN_WIDTH);return changed;
}
int gn_encode(const group_names *names,uint8_t *out,size_t capacity){
 if(!gn_valid(names)||!out||capacity<GN_BYTES)return -1;
 /* Move the payload first, permitting exact in-place or overlapping storage. */
 gn_move(out+8,names->name,GN_GROUPS*GN_WIDTH);
 out[0]='G';out[1]='N';out[2]='P';out[3]='1';out[4]=1;out[5]=0;out[6]=GN_BYTES;out[7]=0;return 0;
}
int gn_decode(const uint8_t *data,size_t bytes,group_names *out){
 if(!data||!out||bytes!=GN_BYTES||memcmp(data,"GNP1\1\0\50\0",8)||!printable(data+8,GN_GROUPS*GN_WIDTH))return -1;
 /* Validate the entire input before publishing, including overlapping input. */
 gn_move(out->name,data+8,GN_GROUPS*GN_WIDTH);out->magic=GN_MAGIC;out->version=1;out->bytes=GN_BYTES;return 0;
}
