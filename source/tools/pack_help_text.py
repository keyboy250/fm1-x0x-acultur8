"""Generate lossless, bounded UI-only help text from the retained C oracle."""
from pathlib import Path
from collections import Counter
import re,ast,heapq,json,hashlib
s=Path(__file__).resolve().parent.parent;ui=s/'firmware/src/app/ui.c';v=ui.read_text();start=v.index('static POLY_COLD int help_lines(');end=v.rfind('\n#else\n',start,v.index('#include "help_text_packed.inc"',start));old=v[start:end]
# Live UI overrides wrap the packed bases; retain their original codec domain.
private_live_hook=re.compile(r'^#ifdef (?:X0X_EUCLIDEAN_LIVE_UI|X0X_MAIN_EUCLIDEAN_SCOPE)\n.*?^#endif\n',re.M|re.S)
old=private_live_hook.sub('',old)
literal=re.compile(r'"(?:\\.|[^"\\])*"');strings=[];records=[]
packing_source=old.replace('        static char cp[40], cl[32];\n','')
cp='put_s(put_i(put_s(cp, "+ WHITE KEY: PASTE P"), seq.ppat[PART_909] + 1), " THERE")'
cl='put_s(put_s(cl, "+ REC: CLEAR "), PART_N[ui.part])'
assert cp in packing_source and cl in packing_source
packing_source=packing_source.replace('        '+cp+';\n','').replace('        '+cl+';\n','')
packing_source=packing_source.replace('L(cp)',cp.replace('cp,','l[n++],')).replace('L(cl)',cl.replace('cl,','l[n++],'))

for m in re.finditer(r'(?<!\w)L\(',packing_source):
 at=m.end();depth=1;quoted=False;escape=False;i=at
 while depth:
  c=packing_source[i]
  if quoted:
   if escape:escape=False
   elif c=='\\':escape=True
   elif c=='"':quoted=False
  elif c=='"':quoted=True
  elif c=='(':depth+=1
  elif c==')':depth-=1
  i+=1
 arg=packing_source[at:i-1]
 if not literal.search(arg):continue
 def index(match):
  value=ast.literal_eval(match[0]);assert isinstance(value,str) and value.isascii() and len(value)<40
  if value not in strings:strings.append(value)
  return str(strings.index(value))
 expression=literal.sub(index,arg);records.append((m.start(),i,'LC('+expression+')'))
packed=packing_source
for a,b,new in reversed(records):packed=packed[:a]+new+packed[b:]
assert packed.count('const char *l[HELP_LINES]')==1
packed=packed.replace('const char *l[HELP_LINES]','char l[HELP_LINES][40]')
packed=packed.replace('static char cp[40], cl[32];','char cp[40], cl[32];')
assert packed.count('#define L(s) (l[n++] = (s))')==1
packed=packed.replace('#define L(s) (l[n++] = (s))','#define LC(i) help_unpack_line(l[n++],(unsigned)(i))').replace('#undef L','#undef LC')
footer_start=v.index('static POLY_COLD uint16_t footer_text(')
footer_end=v.rfind('\n#else\n',footer_start,v.index('#include "footer_text_packed.inc"',footer_start))
footer_original=private_live_hook.sub('',v[footer_start:footer_end])
footer=literal.sub(lambda m:str(int(index(m))+1),footer_original)
footer=footer.replace('footer_text(const char **a, const char **b, const char **c)','footer_codes(uint16_t *a,uint16_t *b,uint16_t *c)')
page_start=v.index('static POLY_COLD void build_pages(void)')
page_end=v.index('\n#else\n#include "page_titles_packed.inc"',page_start)
page_original=v[page_start:page_end];page_replacements=[];page_literals=[]
for match in re.finditer(r'(?<!\w)add_page\(',page_original):
 at=match.end();depth=1;quoted=False;escape=False;i=at
 while True:
  ch=page_original[i]
  if quoted:
   if escape:escape=False
   elif ch=='\\':escape=True
   elif ch=='"':quoted=False
  elif ch=='"':quoted=True
  elif ch=='(':depth+=1
  elif ch==')':depth-=1
  elif ch==',' and depth==1:break
  i+=1
 expression=page_original[at:i]
 if not literal.search(expression):continue
 def title_index(m):
  original=ast.literal_eval(m[0]);value=original[:11];assert isinstance(value,str) and value.isascii()
  if value not in strings:strings.append(value)
  idx=strings.index(value);page_literals.append(dict(index=idx,literal=original,cached=value));return str(idx)
 encoded=literal.sub(title_index,expression)
 page_replacements.append((match.start(),i,'add_page_packed('+encoded))
page=page_original
for a,b,replacement in reversed(page_replacements):page=page[:a]+replacement+page[b:]
page='static void packed_text_to(char *out,unsigned capacity,unsigned index);\nstatic ARP_UI_COLD void add_page_packed(unsigned index,pref_t a,pref_t b,pref_t c,pref_t d){\n unsigned before=pg.n;add_page("",a,b,c,d);if(pg.n!=before)packed_text_to(pg.title[before],sizeof pg.title[before],index);\n}\n'+page
freq=Counter(c for value in strings for c in value+'\0');queue=[];serial=0
for ch,n in sorted(freq.items()):heapq.heappush(queue,(n,serial,ord(ch)));serial+=1
while len(queue)>1:
 a=heapq.heappop(queue);b=heapq.heappop(queue);heapq.heappush(queue,(a[0]+b[0],serial,(a[2],b[2])));serial+=1
root=queue[0][2];codes={};tree=[]
def visit(node,path):
 if isinstance(node,int):codes[node]=path;return node|128
 index=len(tree)//2;tree.extend([0,0]);tree[2*index]=visit(node[0],path+[0]);tree[2*index+1]=visit(node[1],path+[1]);return index
assert visit(root,[])==0 and len(tree)//2<128
bits=[];offsets=[]
for value in strings:
 offsets.append(len(bits))
 for ch in value+'\0':bits.extend(codes[ord(ch)])
assert max(offsets)<65536
data=[sum(bit<<(i%8) for i,bit in enumerate(bits[base:base+8])) for base in range(0,len(bits),8)]
def decode(index):
 bit=offsets[index];out=[]
 while True:
  node=0
  while node<128:node=tree[2*node+((data[bit//8]>>(bit%8))&1)];bit+=1
  ch=node&127
  if not ch:return ''.join(out)
  out.append(chr(ch))
assert all(decode(i)==value for i,value in enumerate(strings))
def array(kind,name,values):
 return 'static const '+kind+' '+name+'['+str(len(values))+']={\n'+''.join(' '+','.join(map(str,values[i:i+20]))+',\n' for i in range(0,len(values),20))+'};\n'
header='/* Generated by tools/pack_help_text.py. UI text only, no persistent decode buffer. */\n'
header+=array('uint8_t','help_text_tree',tree)+array('uint16_t','help_text_offsets',offsets)+array('uint8_t','help_text_bits',data)
header+='''static POLY_COLD void packed_text_to(char *out,unsigned capacity,unsigned index){
 if(!capacity)return;
 if(index>=sizeof(help_text_offsets)/sizeof(help_text_offsets[0])){out[0]=0;return;}
 unsigned bit=help_text_offsets[index];
 for(unsigned i=0;i+1<capacity;i++){
  unsigned node=0;
  while(node<128){node=help_text_tree[2*node+((help_text_bits[bit>>3]>>(bit&7))&1u)];bit++;}
  out[i]=(char)(node&127u);if(!out[i])return;
 }
 out[capacity-1]=0;
}
'''+'static POLY_COLD void help_unpack_line(char out[40],unsigned index){packed_text_to(out,40,index); }\n'+packed+'\n'
target=s/'firmware/src/app/help_text_packed.inc';target.write_text(header,newline='\n')
(s/'firmware/src/app/footer_text_packed.inc').write_text(footer+'\nstatic POLY_COLD uint16_t footer_text(char rows[3][40],const char **a,const char **b,const char **c){\n uint16_t code[3];uint16_t color=footer_codes(code,code+1,code+2);const char **out[3]={a,b,c};\n for(unsigned i=0;i<3;i++){if(code[i]){help_unpack_line(rows[i],code[i]-1);*out[i]=rows[i];}else *out[i]=0;}\n return color;\n}\nstatic POLY_COLD uint32_t footer_text_key(const char *a,const char *b,const char *c){\n const char *text[3]={a,b,c};uint32_t hash=2166136261u;\n for(unsigned i=0;i<3;i++){\n  if(!text[i])hash=(hash^255u)*16777619u;\n  else{const unsigned char *p=(const unsigned char *)text[i];do{hash=(hash^*p)*16777619u;}while(*p++);}\n }\n return hash;\n}\n',newline='\n')
(s/'firmware/src/app/page_titles_packed.inc').write_text(page,newline='\n')
sha=lambda data:hashlib.sha256(data).hexdigest()
capacity=int(re.search(r'#define HELP_LINES (\d+)',v)[1])
report=dict(status='PASS_GENERATED_HELP_HUFFMAN_ROUNDTRIP',strings=len(strings),literal_call_sites=len(records),maximum_literal_length=max(map(len,strings)),original_unique_literal_bytes=sum(len(value)+1 for value in strings),packed_bitstream_bytes=len(data),tree_bytes=len(tree),offset_bytes=2*len(offsets),packed_table_bytes=len(data)+len(tree)+2*len(offsets),caller_line_storage_bytes=40*capacity,direct_dynamic_rows=True,page_constructor_sites=len(page_replacements),page_literals=page_literals,page_builder_source_sha256=sha(page_original.encode()),page_header_sha256=sha((s/'firmware/src/app/page_titles_packed.inc').read_bytes()),footer_source_sha256=sha(footer_original.encode()),footer_header_sha256=sha((s/'firmware/src/app/footer_text_packed.inc').read_bytes()),removed_static_temporary_bytes=72,original_function_sha256=sha(old.encode()),generated_header_sha256=sha(target.read_bytes()),generator_sha256=sha(Path(__file__).read_bytes()),strings_oracle=strings)
(s/'tools/help_text_pack.json').write_text(json.dumps(report,indent=2)+'\n',newline='\n');print(json.dumps({k:v for k,v in report.items() if k not in ['strings_oracle','page_literals']}))
