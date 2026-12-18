/* SPDX-License-Identifier: GPL-3.0-only */
/* Canonical full-request recovery, never a digest-only equality shortcut. */
typedef struct {uint32_t id;int32_t rc;uint16_t changed;uint8_t request[81];} egs_entry;
static struct {uint32_t highwater,next;egs_entry cache[EW_CACHE];} egs X0X_POOL;
typedef char egs_entry_size[(sizeof(egs_entry)==92&&sizeof(egs)==744)?1:-1];
static POLY_COLD int egs_admit(const uint32_t boot[4],uint32_t id,ac8_euclidean_group_receipt *out,const performance_route_guard *route)
{
 if(!out)return EW_BUFFER;if(!ew.ready)return EW_NO_SESSION;if(!boot||memcmp(boot,ew.boot,sizeof ew.boot))return EW_SESSION;if(!id)return EW_ID;
 if(!route||!route->current||route->current(route->ctx,route->source,route->route)!=1)return EW_ROUTE;return EW_OK;
}
static POLY_COLD egs_entry *egs_find(uint32_t id){for(unsigned i=0;i<EW_CACHE;i++)if(egs.cache[i].id==id)return egs.cache+i;return 0;}
POLY_COLD int euclidean_group_session_result(const uint32_t boot[4],uint32_t id,ac8_euclidean_group_receipt *out,const performance_route_guard *route)
{
 int rc=egs_admit(boot,id,out,route);if(rc)return rc;egs_entry *e=egs_find(id);if(!e)return id<=egs.highwater?EW_EXPIRED:EW_MISSING;out->rc=e->rc;out->changed=e->changed;return EW_OK;
}
/* Injective canonical encoding, not a digest:16 context bytes plus25 lane
 * bits,5 pattern bits,8 block bits and6/7/6 bits per sorted lane recipe. */
static POLY_COLD void egs_bits(uint8_t *out,unsigned *at,unsigned value,unsigned n){while(n--){out[*at>>3]|=(uint8_t)((value&1u)<<(*at&7u));value>>=1;(*at)++;}}
static POLY_COLD int egs_encode(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *w,uint8_t out[81]){
 if(memcmp(q,&w->recipe,sizeof *q)||!euclidean_group_valid(q))return 0;
 unsigned lanes=0;for(unsigned i=0;i<q->count;i++)lanes|=1u<<q->lane[i].lane;
 memset(out,0,81);memcpy(out,w,16);unsigned at=128;egs_bits(out,&at,lanes,25);egs_bits(out,&at,q->pattern,5);egs_bits(out,&at,q->block,8);
 for(unsigned i=0;i<q->count;i++){const ac8_euclidean_group_lane *r=q->lane+i;egs_bits(out,&at,r->steps-1u,6);egs_bits(out,&at,r->hits,7);egs_bits(out,&at,r->rotation,6);}return 1;
}
POLY_COLD int euclidean_group_session_apply(const uint32_t boot[4],uint32_t id,const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,ac8_euclidean_group_receipt *out,const performance_route_guard *route)
{
 if(!q||!expected)return EW_FRAME;int rc=egs_admit(boot,id,out,route);if(rc)return rc;egs_entry *e=egs_find(id);uint8_t encoded[81];int canonical=egs_encode(q,expected,encoded);
 if(e){if(!canonical||memcmp(encoded,e->request,sizeof encoded))return EW_CONFLICT;out->rc=e->rc;out->changed=e->changed;return EW_OK;}
 if(id<=egs.highwater)return EW_EXPIRED;if(!canonical)return EW_FRAME;
 ac8_euclidean_group_state state;rc=ui_euclidean_group_routed(q,expected,&state,route);if(rc==AC8_EUCLIDEAN_ROUTE)return EW_ROUTE;
 e=egs.cache+egs.next;egs.next=(egs.next+1u)%EW_CACHE;e->id=id;memcpy(e->request,encoded,sizeof encoded);e->rc=rc;e->changed=(uint16_t)(rc==VR_OK?state.changed:0);egs.highwater=id;out->rc=e->rc;out->changed=e->changed;return EW_OK;
}

POLY_COLD int euclidean_group_session_deliver(unsigned op,const uint32_t boot[4],uint32_t id,const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,const performance_route_guard *route,const ew_io *io)
{
 if((op!=EW_APPLY&&op!=EW_RESULT)||(op==EW_APPLY?(!q||!expected):(q||expected)))return EW_FRAME;
 if(!io||!io->reserve||!io->commit||!io->cancel||!route||!route->current||route->current(route->ctx,route->source,route->route)!=1)return EW_ROUTE;
 int reserved=io->reserve(io->ctx,route->source,route->route,sizeof(ac8_euclidean_group_delivery));if(reserved!=1)return reserved<0?EW_ROUTE:EW_WAIT;
 ac8_euclidean_group_delivery body={1,0,{0,0}};
 body.code=op==EW_APPLY?euclidean_group_session_apply(boot,id,q,expected,&body.result,route):euclidean_group_session_result(boot,id,&body.result,route);
 if(body.code==EW_ROUTE||route->current(route->ctx,route->source,route->route)!=1){io->cancel(io->ctx);return EW_ROUTE;}
 return io->commit(io->ctx,route->source,route->route,(const uint8_t *)&body,sizeof body)==1?EW_OK:EW_DELIVERY;
}
