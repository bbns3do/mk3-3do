"""Preserve exact solid-fill palettes while using one packed four-bit texel.

Run after make_coded143.py regenerates the original HUD header. The original
packed fill data stays available for --original-bars and independent oracles.
"""
from pathlib import Path
import re,struct,json
from repack_stage62 import unpack_rows
from _pack_grave import pack
R=Path(__file__).resolve().parents[1]

def convert(path):
 s=path.read_text()
 if '#ifdef RT151_TINY_BARS' in s:return
 head,tail=s.split('static const u32 hud45_words[]={')
 blob=b''.join(struct.pack('>I',int(v,16)) for v in re.findall(r'0x([0-9a-fA-F]+)u',tail))
 entries=re.findall(r'^ \{([^\n]+)\},$',head,re.M);assert len(entries)==50
 proof=[]
 for i in [27,28]:
  e=entries[i];f=e.split(',');off,w,h=map(int,f[:3]);rows,n=unpack_rows(blob,off,w,h,4)
  assert all(v==1 for row in rows for v in row)
  f[:4]=[str(len(blob)),'1','1','8'];tiny=','.join(f);old=' {'+e+'},'
  head=head.replace(old,'#ifdef RT151_TINY_BARS\n {'+tiny+'},\n#else\n'+old+'\n#endif',1)
  proof.append(dict(asset=i,original_width=w,original_height=h,pixels_checked=w*h,all_index=1))
 tiny=pack([[1]],4);assert len(tiny)==8;at=tail.rfind('};')
 tail=tail[:at]+'#ifdef RT151_TINY_BARS\n '+','.join('0x%08xu'%v[0] for v in struct.iter_unpack('>I',tiny))+'\n#endif\n'+tail[at:]
 path.write_text(head+'static const u32 hud45_words[]={'+tail)
 return proof
if __name__=='__main__':print(json.dumps(convert(R/'rt/native_hud45_data.h'),indent=2))
