/* Private immutable lane-mask dictionary. No saved/wire representation. */
#pragma once
#include <stdint.h>
#ifdef X0X_LOCK_LANE_DICTIONARY
#ifndef X0X_PACKED_LOCK_REGISTRY
#error Lane dictionary requires packed lock registries
#endif
#ifdef X0X_LOCK_DENSE_PACK
static const uint32_t lock_lane_masks[30]={1u,2u,4u,8u,16u,32u,64u,128u,256u,512u,1024u,2047u,2048u,4096u,8192u,16384u,32768u,65536u,131072u,262144u,524288u,1048576u,2097152u,4192256u,4194304u,8388608u,12582912u,16777215u,2047u,4192256u};
#else
static const uint32_t lock_lane_masks[28]={1u,2u,4u,8u,16u,32u,64u,128u,256u,512u,1024u,2047u,2048u,4096u,8192u,16384u,32768u,65536u,131072u,262144u,524288u,1048576u,2097152u,4192256u,4194304u,8388608u,12582912u,16777215u};
#endif
#define LOCK_LANE_CODE_1u 0
#define LOCK_LANE_CODE_2u 1
#define LOCK_LANE_CODE_4u 2
#define LOCK_LANE_CODE_8u 3
#define LOCK_LANE_CODE_16u 4
#define LOCK_LANE_CODE_32u 5
#define LOCK_LANE_CODE_64u 6
#define LOCK_LANE_CODE_128u 7
#define LOCK_LANE_CODE_256u 8
#define LOCK_LANE_CODE_512u 9
#define LOCK_LANE_CODE_1024u 10
#define LOCK_LANE_CODE_2047u 11
#define LOCK_LANE_CODE_2048u 12
#define LOCK_LANE_CODE_4096u 13
#define LOCK_LANE_CODE_8192u 14
#define LOCK_LANE_CODE_16384u 15
#define LOCK_LANE_CODE_32768u 16
#define LOCK_LANE_CODE_65536u 17
#define LOCK_LANE_CODE_131072u 18
#define LOCK_LANE_CODE_262144u 19
#define LOCK_LANE_CODE_524288u 20
#define LOCK_LANE_CODE_1048576u 21
#define LOCK_LANE_CODE_2097152u 22
#define LOCK_LANE_CODE_4192256u 23
#define LOCK_LANE_CODE_4194304u 24
#define LOCK_LANE_CODE_8388608u 25
#define LOCK_LANE_CODE_12582912u 26
#define LOCK_LANE_CODE_16777215u 27
#define LOCK_LANE_INIT(v) LOCK_LANE_CODE_##v
#define LOCK_NODE_LANES(p) (lock_lane_masks[(p)->lanes_code])
#else
#define LOCK_LANE_INIT(v) (v)
#define LOCK_NODE_LANES(p) ((p)->lanes)
#endif

/* Private canonical coordinates. Original 65535/255 sentinels are decoded at
 * every consumer; unknown future initializer values fail compilation. */
#ifdef X0X_LOCK_COORDINATE_PACK
#if !defined(X0X_PACKED_LOCK_REGISTRY) || !defined(X0X_LOCK_LANE_DICTIONARY)
#error Coordinate packing requires packed registries and lane dictionary
#endif
#define LOCK_PATTERN_CODE_0 0
#define LOCK_PATTERN_CODE_1 1
#define LOCK_PATTERN_CODE_2 2
#define LOCK_PATTERN_CODE_3 3
#define LOCK_PATTERN_CODE_4 4
#define LOCK_PATTERN_CODE_5 5
#define LOCK_PATTERN_CODE_6 6
#define LOCK_PATTERN_CODE_7 7
#define LOCK_PATTERN_CODE_8 8
#define LOCK_PATTERN_CODE_9 9
#define LOCK_PATTERN_CODE_10 10
#define LOCK_PATTERN_CODE_11 11
#define LOCK_PATTERN_CODE_12 12
#define LOCK_PATTERN_CODE_13 13
#define LOCK_PATTERN_CODE_14 14
#define LOCK_PATTERN_CODE_15 15
#define LOCK_PATTERN_CODE_16 16
#define LOCK_PATTERN_CODE_17 17
#define LOCK_PATTERN_CODE_18 18
#define LOCK_PATTERN_CODE_19 19
#define LOCK_PATTERN_CODE_20 20
#define LOCK_PATTERN_CODE_21 21
#define LOCK_PATTERN_CODE_22 22
#define LOCK_PATTERN_CODE_23 23
#define LOCK_PATTERN_CODE_24 24
#define LOCK_PATTERN_CODE_25 25
#define LOCK_PATTERN_CODE_26 26
#define LOCK_PATTERN_CODE_27 27
#define LOCK_PATTERN_CODE_28 28
#define LOCK_PATTERN_CODE_29 29
#define LOCK_PATTERN_CODE_30 30
#define LOCK_PATTERN_CODE_31 31
#define LOCK_PATTERN_CODE_65535 63
#define LOCK_SINGLE_LANE_CODE_0 0
#define LOCK_SINGLE_LANE_CODE_1 1
#define LOCK_SINGLE_LANE_CODE_2 2
#define LOCK_SINGLE_LANE_CODE_3 3
#define LOCK_SINGLE_LANE_CODE_4 4
#define LOCK_SINGLE_LANE_CODE_5 5
#define LOCK_SINGLE_LANE_CODE_6 6
#define LOCK_SINGLE_LANE_CODE_7 7
#define LOCK_SINGLE_LANE_CODE_8 8
#define LOCK_SINGLE_LANE_CODE_9 9
#define LOCK_SINGLE_LANE_CODE_10 10
#define LOCK_SINGLE_LANE_CODE_11 11
#define LOCK_SINGLE_LANE_CODE_12 12
#define LOCK_SINGLE_LANE_CODE_13 13
#define LOCK_SINGLE_LANE_CODE_14 14
#define LOCK_SINGLE_LANE_CODE_15 15
#define LOCK_SINGLE_LANE_CODE_16 16
#define LOCK_SINGLE_LANE_CODE_17 17
#define LOCK_SINGLE_LANE_CODE_18 18
#define LOCK_SINGLE_LANE_CODE_19 19
#define LOCK_SINGLE_LANE_CODE_20 20
#define LOCK_SINGLE_LANE_CODE_21 21
#define LOCK_SINGLE_LANE_CODE_22 22
#define LOCK_SINGLE_LANE_CODE_23 23
#define LOCK_SINGLE_LANE_CODE_255 31
#define LOCK_PATTERN_INIT(v) LOCK_PATTERN_CODE_##v
#define LOCK_SINGLE_LANE_INIT(v) LOCK_SINGLE_LANE_CODE_##v
static inline unsigned lock_registry_pattern(unsigned code){return code==63?65535:code;}
static inline unsigned lock_registry_single_lane(unsigned code){return code==31?255:code;}
#define LOCK_NODE_PATTERN(p) (lock_registry_pattern((p)->pattern_code))
#define LOCK_NODE_LANE(p) (lock_registry_single_lane((p)->lane_code))
#else
#define LOCK_PATTERN_INIT(v) (v)
#define LOCK_SINGLE_LANE_INIT(v) (v)
#define LOCK_NODE_PATTERN(p) ((p)->pattern)
#define LOCK_NODE_LANE(p) ((p)->lane)
#endif

/* Private value packing only. Initializers reject unrepresentable values. */
#ifdef X0X_LOCK_VALUE_PACK
#ifndef X0X_LOCK_COORDINATE_PACK
#error Value packing requires coordinate packing
#endif
#define MX_WIDTH_CODE_1 0
#define MX_WIDTH_CODE_2 1
#define MX_WIDTH_CODE_4 2
#define MX_MASK_CODE_1 0
#define MX_MASK_CODE_2 1
#define MX_MASK_CODE_4 2
#define MX_MASK_CODE_8 3
#define MX_MASK_CODE_255 4
#define MX_WIDTH_INIT(v) MX_WIDTH_CODE_##v
#define MX_MASK_INIT(v) MX_MASK_CODE_##v
#define MX_NODE_WIDTH(p) (1u << (p)->width_code)
#define MX_NODE_MASK(p) ((p)->mask_code==4 ? 255u : 1u << (p)->mask_code)
#define SX_ID_INIT(v) ((v)-6976+0*sizeof(char[((v)>=6976 && (v)<=7426)?1:-1]))
#define SX_MODULE_INIT(v) ((v)-6829+0*sizeof(char[((v)>=6829 && (v)<=6975)?1:-1]))
#define SX_NODE_ID(p) ((p)->id_code+6976u)
#define SX_NODE_MODULE(p) ((p)->module_code+6829u)
#else
#define MX_WIDTH_INIT(v) (v)
#define MX_MASK_INIT(v) (v)
#define MX_NODE_WIDTH(p) ((p)->width)
#define MX_NODE_MASK(p) ((p)->mask)
#define SX_ID_INIT(v) (v)
#define SX_MODULE_INIT(v) (v)
#define SX_NODE_ID(p) ((p)->id)
#define SX_NODE_MODULE(p) ((p)->module)
#endif

/* Lossless private registry density. No stored/wire IDs or layout changes. */
#ifdef X0X_LOCK_DENSE_PACK
#if !defined(X0X_PACKED_LOCK_REGISTRY) || !defined(X0X_LOCK_LANE_DICTIONARY) || !defined(X0X_LOCK_COORDINATE_PACK) || !defined(X0X_LOCK_VALUE_PACK)
#error Dense registry requires the complete private value-packed layout
#endif
#define LOCK_DENSE_LANE(c) ((c)<11?(c):(c)==11?255u:(c)<23?(c)-1:(c)==23?255u:(c)<26?(c)-2:(c)==28?11u:(c)==29?22u:255u)
#define LOCK_PAIR_CODE(v,l) ((LOCK_LANE_INIT(v)==11&&(l)==11)?28u:(LOCK_LANE_INIT(v)==23&&(l)==22)?29u:LOCK_LANE_INIT(v))
#define LOCK_PAIR_INIT(v,l) (LOCK_PAIR_CODE(v,l)+0u*sizeof(char[((l)==LOCK_DENSE_LANE(LOCK_PAIR_CODE(v,l)))?1:-1]))
#define MX_MODULE_VALID(v) (((v)>=5894&&(v)<=5971)||((v)>=1019&&(v)<=1888&&((v)-1019)%28<2))
#define MX_MODULE_INIT(v) (((v)>=5894?(v)-5830:(((v)-1019)/28)*2+((v)-1019)%28)+0u*sizeof(char[MX_MODULE_VALID(v)?1:-1]))
#ifdef __clang__
#define LOCK_DENSE_COLD __attribute__((noinline,minsize))
#else
#define LOCK_DENSE_COLD __attribute__((noinline))
#endif
static LOCK_DENSE_COLD unsigned lock_registry_dense_lane(unsigned code){return LOCK_DENSE_LANE(code);}
static LOCK_DENSE_COLD unsigned mx_module_decode(unsigned code){return code>=64?code+5830u:1019u+(code>>1)*28u+(code&1u);}
#undef LOCK_NODE_LANE
#define LOCK_NODE_LANE(p) lock_registry_dense_lane((p)->lanes_code)
#define MX_NODE_MODULE(p) mx_module_decode((p)->module_code)
#define MX_ROW(lanes,id,offset,module,pattern,lane,kind,width,mask) {LOCK_PAIR_INIT(lanes,lane),id,offset,MX_MODULE_INIT(module),LOCK_PATTERN_INIT(pattern),kind,MX_WIDTH_INIT(width),MX_MASK_INIT(mask)},
#define SX_ROW(lanes,id,module,pattern,lane,domain) {LOCK_PAIR_INIT(lanes,lane),SX_ID_INIT(id),SX_MODULE_INIT(module),LOCK_PATTERN_INIT(pattern),domain},
#else
#define MX_NODE_MODULE(p) ((p)->module)
#define MX_ROW(lanes,id,offset,module,pattern,lane,kind,width,mask) {LOCK_LANE_INIT(lanes),id,offset,module,LOCK_PATTERN_INIT(pattern),LOCK_SINGLE_LANE_INIT(lane),kind,MX_WIDTH_INIT(width),MX_MASK_INIT(mask)},
#define SX_ROW(lanes,id,module,pattern,lane,domain) {LOCK_LANE_INIT(lanes),SX_ID_INIT(id),SX_MODULE_INIT(module),LOCK_PATTERN_INIT(pattern),LOCK_SINGLE_LANE_INIT(lane),domain},
#endif

/* Further lossless private packing: module-relative offsets and legacy IDs.
 * The decoded public record fields remain identical in every layout. */
#ifdef X0X_LOCK_RELATIVE_PACK
#ifndef X0X_LOCK_DENSE_PACK
#error Relative registry requires dense packing
#endif
#define MX_REL_ID_VALID(id,pat,kind) (((id)>=5972&&(id)<=6828)||((kind)==2&&(pat)<32&&((id)==1989+(pat)*102||(id)==1990+(pat)*102))||((kind)!=2&&(id)>=5178&&(id)<=5893))
#define MX_REL_ID_INIT(id,pat,kind) (((id)>=5972?(id)-5972:(kind)==2?857+(id)-1989-(pat)*102:(id)-4319)+0u*sizeof(char[MX_REL_ID_VALID(id,pat,kind)?1:-1]))
#define MX_REL_OFFSET_CODE(off,pat,kind) ((kind)==1?(off)-30952:(kind)==2?(off)-(pat)*528:(off))
#define MX_REL_OFFSET_VALID(off,pat,kind) ((kind)==1?((off)>=30952&&(off)<=31143):(kind)==2?((pat)<32&&(off)>=(pat)*528&&(off)-(pat)*528<2048):(off)<2048)
#define MX_REL_OFFSET_INIT(off,pat,kind) (MX_REL_OFFSET_CODE(off,pat,kind)+0u*sizeof(char[MX_REL_OFFSET_VALID(off,pat,kind)?1:-1]))
static LOCK_DENSE_COLD unsigned mx_relative_id(unsigned code,unsigned pattern){return code<857?code+5972:code<859?code+1132+pattern*102:code+4319;}
static LOCK_DENSE_COLD unsigned mx_relative_offset(unsigned code,unsigned pattern,unsigned kind){return kind==1?code+30952:kind==2?code+pattern*528:code;}
#define MX_NODE_ID(p) mx_relative_id((p)->id_code,(p)->module_code/2u)
#define MX_NODE_OFFSET(p) mx_relative_offset((p)->offset_code,(p)->module_code/2u,MX_NODE_KIND(p))
#undef MX_ROW
#define MX_ROW(lanes,id,offset,module,pattern,lane,kind,width,mask) {LOCK_PAIR_INIT(lanes,lane)+0u*sizeof(char[((pattern)==MX_REL_PATTERN_CONST(MX_MODULE_INIT(module))&&(kind)==MX_REL_KIND_CONST(MX_MODULE_INIT(module),MX_REL_OFFSET_CODE(offset,pattern,kind)))?1:-1]),MX_REL_ID_INIT(id,pattern,kind),MX_REL_OFFSET_INIT(offset,pattern,kind),MX_MODULE_INIT(module),MX_WIDTH_INIT(width),MX_MASK_INIT(mask)},
#else
#define MX_NODE_ID(p) ((p)->id)
#define MX_NODE_OFFSET(p) ((p)->offset)
#endif

/* Specialised context is a pure function of the existing module code. */
#ifdef X0X_LOCK_RELATIVE_PACK
#define SX_REL_PATTERN_CONST(n) (((n)>=25&&(n)<121)?((n)-25)/3:65535u)
#define SX_REL_DOMAIN_CONST(n) ((n)<6?(n)%3:(n)==6?3:(n)<21?4:(n)==21?5:(n)<25?6:(n)<121?7+!!(((n)-25)%3):(n)==121?9:10)
static LOCK_DENSE_COLD unsigned sx_relative_pattern(unsigned code){return SX_REL_PATTERN_CONST(code);}
static LOCK_DENSE_COLD unsigned sx_relative_domain(unsigned code){return SX_REL_DOMAIN_CONST(code);}
#endif

/* Extended immutable context is derived without changing any public field. */
#ifdef X0X_LOCK_RELATIVE_PACK
#define MX_REL_PATTERN_CONST(m) ((m)<64?(m)/2u:65535u)
#define MX_REL_KIND_CONST(m,o) ((m)<64?2u:((m)>=65&&(m)<=134&&((m)-65)%3u==0)?1u:((m)==139&&(o)==812)?3u:0u)
static LOCK_DENSE_COLD unsigned mx_relative_pattern(unsigned module){return MX_REL_PATTERN_CONST(module);}
static LOCK_DENSE_COLD unsigned mx_relative_kind(unsigned module,unsigned offset){return MX_REL_KIND_CONST(module,offset);}
#define MX_NODE_PATTERN(p) mx_relative_pattern((p)->module_code)
#define MX_NODE_KIND(p) mx_relative_kind((p)->module_code,(p)->offset_code)
#else
#define MX_NODE_PATTERN(p) LOCK_NODE_PATTERN(p)
#define MX_NODE_KIND(p) ((p)->kind)
#endif

/* Immutable extended lane/value context is derivable from retained coordinates.
 * Every initializer proves that all removed fields reconstruct exactly. */
#ifdef X0X_LOCK_DERIVED_VALUES
#ifndef X0X_LOCK_RELATIVE_PACK
#error Derived values require relative registry layout
#endif
#define MX_DERIVED_STRIP(m) ((m)>=65&&(m)<=134&&((m)-65)%3u==0)
#define MX_DERIVED_LANE_BASE(m) (((m)-64)/3u)
#define MX_DERIVED_LANE_CODE(m,o) ((m)<64?24u+((m)&1u):(m)<136?MX_DERIVED_LANE_BASE(m)+(MX_DERIVED_LANE_BASE(m)>=11)+(MX_DERIVED_LANE_BASE(m)>=22):(m)==136?((o)<512?28u:11u):(m)==137?((o)<512?29u:23u):27u)
#define MX_DERIVED_WIDTH(m,id,o) ((m)<64?((id)==857||(id)==858?4u:1u):MX_DERIVED_STRIP(m)&&((o)%8u<4)?2u:1u)
#define MX_DERIVED_MASK(m,id) (MX_DERIVED_STRIP(m)&&(id)>=176&&(id)<344&&((id)-176)%7u>=3?1u<<(((id)-176)%7u-3):255u)
static LOCK_DENSE_COLD unsigned mx_derived_lane_code(unsigned m,unsigned o){return MX_DERIVED_LANE_CODE(m,o);}
static LOCK_DENSE_COLD unsigned mx_derived_width(unsigned m,unsigned id,unsigned o){return MX_DERIVED_WIDTH(m,id,o);}
static LOCK_DENSE_COLD unsigned mx_derived_mask(unsigned m,unsigned id){return MX_DERIVED_MASK(m,id);}
#define MX_NODE_LANE(p) lock_registry_dense_lane(mx_derived_lane_code((p)->module_code,(p)->offset_code))
#define MX_NODE_LANES(p) lock_lane_masks[mx_derived_lane_code((p)->module_code,(p)->offset_code)]
#undef MX_NODE_WIDTH
#undef MX_NODE_MASK
#define MX_NODE_WIDTH(p) mx_derived_width((p)->module_code,(p)->id_code,(p)->offset_code)
#define MX_NODE_MASK(p) mx_derived_mask((p)->module_code,(p)->id_code)
#undef MX_ROW
#define MX_DERIVED_VALID(lanes,id,off,module,pattern,lane,kind,width,mask) ((pattern)==MX_REL_PATTERN_CONST(MX_MODULE_INIT(module))&&(kind)==MX_REL_KIND_CONST(MX_MODULE_INIT(module),MX_REL_OFFSET_CODE(off,pattern,kind))&&LOCK_PAIR_INIT(lanes,lane)==MX_DERIVED_LANE_CODE(MX_MODULE_INIT(module),MX_REL_OFFSET_CODE(off,pattern,kind))&&(width)==MX_DERIVED_WIDTH(MX_MODULE_INIT(module),MX_REL_ID_INIT(id,pattern,kind),MX_REL_OFFSET_CODE(off,pattern,kind))&&(mask)==MX_DERIVED_MASK(MX_MODULE_INIT(module),MX_REL_ID_INIT(id,pattern,kind)))
#define MX_ROW(lanes,id,off,module,pattern,lane,kind,width,mask) {MX_REL_ID_INIT(id,pattern,kind)+0u*sizeof(char[MX_DERIVED_VALID(lanes,id,off,module,pattern,lane,kind,width,mask)?1:-1]),MX_REL_OFFSET_INIT(off,pattern,kind),MX_MODULE_INIT(module)},
#else
#define MX_NODE_LANE(p) LOCK_NODE_LANE(p)
#define MX_NODE_LANES(p) LOCK_NODE_LANES(p)
#endif
