"""Lossless optional font metrics; glyph/Huffman payloads are untouched."""
import re
def packed(values,bits):
 out=bytearray((len(values)*bits+7)//8+2) # bounded three-byte decoder lookahead
 for i,value in enumerate(values):
  assert value<1<<bits
  for bit in range(bits):out[(i*bits+bit)//8]|=((value>>bit)&1)<<((i*bits+bit)%8)
 return ','.join(map(str,out)),len(out)
def pack_header(text):
 assert 'FONT_METRICS_PACKED' not in text
 if '#define FONT_HUFFMAN 1' not in text:return text
 arrays={name:list(map(int,data.split(','))) for name,data in re.findall(r'static const uint(?:8|16)_t (FONT_[A-Z]+_(?:ADV|BW|OFF|PREFIX))\[\d+\] = \{([^}]+)\};',text)}
 # Retain legacy generator modes/font sets unchanged when they do not use this
 # reviewed geometry. A packed firmware build diagnoses the absent marker.
 for face in re.finditer(r'static const felucca_font_t FONT_([A-Z]+) = \{ (\d+), (\d+),',text):
  name,h,pad=face[1],int(face[2]),int(face[3]);advance=arrays['FONT_'+name+'_ADV'];width=arrays['FONT_'+name+'_BW'];offsets=arrays['FONT_'+name+'_OFF']
  if h>=64 or pad!=2 or max(advance).bit_length() not in [4,5] or max(offsets).bit_length() not in [11,12] or width!=[v+4 if v else 0 for v in advance]:return text
 bits_by_name={}
 def array(match):
  raw,name,data=match[0],match[1],match[2];values=arrays[name]
  if name.endswith('_BW'):
   advance=arrays[name[:-2]+'ADV'];assert values==[v+4 if v else 0 for v in advance]
   return '#ifndef X0X_CONTROL_METADATA_PACK\n'+raw+'\n#endif'
  bits=max(values).bit_length();bits_by_name[name]=bits
  encoded,n=packed(values,bits)
  return '#ifdef X0X_CONTROL_METADATA_PACK\nstatic const uint8_t '+name+'_PACKED['+str(n)+']={'+encoded+'};\n#else\n'+raw+'\n#endif'
 text=re.sub(r'static const uint(?:8|16)_t (FONT_[A-Z]+_(?:ADV|BW|OFF|PREFIX))\[\d+\] = \{([^}]+)\};',array,text)
 def face(match):
  name,h,pad,first,last=match[1],*map(int,match.group(2,3,4,5));a=bits_by_name['FONT_'+name+'_ADV'];o=bits_by_name['FONT_'+name+'_OFF']
  assert h<64 and pad==2 and a in [4,5] and o in [11,12]
  flags=h|((a-4)<<6)|((o-11)<<7)
  line='static const felucca_font_t FONT_'+name+'={'+','.join(map(str,[flags,pad,first,last]))+',FONT_'+name+'_ADV_PACKED,FONT_'+name+'_OFF_PACKED,FONT_'+name+'_DATA};'
  return '#ifdef X0X_CONTROL_METADATA_PACK\n'+line+'\n#else\n'+match[0]+'\n#endif'
 text=re.sub(r'static const felucca_font_t FONT_([A-Z]+) = \{ (\d+), (\d+), (\d+), (\d+), [^\n]+\};',face,text)
 assert bits_by_name['FONT_HUFFMAN_PREFIX']==12
 return '#define FONT_METRICS_PACKED 1\n'+text
