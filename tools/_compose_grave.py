from pathlib import Path
from array import array
import sys,struct,json,collections,hashlib,argparse
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
from make_pit64 import parse,num
from repack_stage62 import pack6,unpack_rows
from convert_fighters63 import palettes
def build(destination,width=0,planes_out=None):
 labels=parse(ROOT/'grave_reference/MKGRAV.s');paltables=parse(ROOT/'data/mkpalrgb.s');pals=palettes(ROOT/'data/mkpalrgb.s')
 src=(ROOT/'grave_reference/ARTGRAV_unmerged.BIN').read_bytes();pages=struct.unpack_from('>I',src)[0];prefix=4+12*pages;old=src[prefix:];nt,nf,hbytes=struct.unpack_from('>III',old,4)
 tiles={}
 for i in range(nt):
  r=old[16+48*i:64+48*i];pg,_,x,y,w,h,off=struct.unpack_from('>BBHHHHI',r);rows,used=unpack_rows(old,off,w,h,6);rep=r[14:46]
  tiles[(pg,x,y,w,h)]=(rows,rep,r,old[off:off+used])
 palette_names=[];planes=[];cells=[];composite_hashes=[]
 for plane in range(1,8):
  mod='GRAVE%dBMOD'%plane;v=labels[mod];mw,mh,count=map(num,v[:3]);blocks=labels[v[3]];headers=labels[v[4]];clut=paltables[v[5]]
  entries=[]
  for i in range(count):
   x,y,z,flags,hi=map(num,blocks[i*5:i*5+5]);key=tuple(map(num,headers[hi*5:hi*5+5]));pal=clut[(flags>>8)&255]
   if pal not in palette_names:palette_names.append(pal)
   assert pals[pal][0]==0 and len(pals[pal])<=64
   entries.append((x,y,z,flags,key,pal,i))
  cw=max(x+k[3] for x,y,z,f,k,p,i in entries);ch=max(y+k[4] for x,y,z,f,k,p,i in entries)
  canvas=[array('H',[0])*cw for _ in range(ch)]
  # OBJECT insertion is descending z/y, followed by newest-first OT drawing.
  for x,y,z,flags,key,pal,i in sorted(entries,key=lambda e:(e[2],e[1],-e[6])):
   rows,rep,_,_=tiles[key];pi=palette_names.index(pal)
   for yy,row in enumerate(rows):
    dy=y+(len(rows)-1-yy if flags&32 else yy)
    for xx,slot in enumerate(row):
     ix=rep[slot] if slot else 0
     if not ix or not pals[pal][ix]:continue
     dx=x+(len(row)-1-xx if flags&16 else xx)
     canvas[dy][dx]=1+pi*64+ix
  if planes_out is not None:planes_out.append((plane,canvas,cw,ch,list(palette_names)))
  composite_hashes.append(hashlib.sha256(b''.join(row.tobytes() for row in canvas)).hexdigest())
  start=len(cells)
  for xstrip in range(0,cw,width or cw):
   end=min(cw,xstrip+(width or cw));present=set((v-1)//64 for row in canvas for v in row[xstrip:end] if v)
   for pi in sorted(present):
    points=[(x,y) for y,row in enumerate(canvas) for x in range(xstrip,end) if row[x] and (row[x]-1)//64==pi]
    x0=min(p[0] for p in points);x1=max(p[0] for p in points)+1;y0=min(p[1] for p in points);y1=max(p[1] for p in points)+1
    rows=[[((v-1)&63) if v and (v-1)//64==pi else 0 for v in row[x0:x1]] for row in canvas[y0:y1]]
    encoded=pack6(rows);decoded,used=unpack_rows(encoded,0,x1-x0,y1-y0,6);assert decoded==rows and used==len(encoded)
    used_ix=set(v for row in rows for v in row if v);passes=int(any(v<32 for v in used_ix))+2*int(any(v>=32 for v in used_ix))
    cells.append(dict(plane=plane,palette=pi,x=x0,y=y0,w=x1-x0,h=y1-y0,passes=passes,pixels=encoded,bytes=len(encoded)))
  # Reconstruct from every chunk and compare palette/index identity, not RGB.
  decoded_canvas=[array('H',[0])*cw for _ in range(ch)]
  for c in cells[start:]:
   rows,_=unpack_rows(c['pixels'],0,c['w'],c['h'],6)
   for yy,row in enumerate(rows):
    for xx,ix in enumerate(row):
     if ix:
      assert not decoded_canvas[c['y']+yy][c['x']+xx]
      decoded_canvas[c['y']+yy][c['x']+xx]=1+c['palette']*64+ix
  assert canvas==decoded_canvas
  planes.append(dict(plane=plane,old_blocks=count,width=cw,height=ch,chunks=len(cells)-start,cels=sum(c['passes'].bit_count() for c in cells[start:])))
 # Retain only moon/tombstone regions in the ordinary runtime tile bank.
 animation=[]
 for name in ['MOONA'+str(i) for i in range(2,29,2)]+['BOON','BERAN','TOBIAS','MICHIC','GOSKIE','VOGEL','LYDY','MAY','MILLER','SCHWARTZ','GUIDO','ABBOT']:
  v=labels[name];key=tuple(map(num,labels[v[0].split('-')[0].strip()][:3]))+(num(v[1]),num(v[2]));animation.append(key)
 animation=sorted(set(animation));assert len(animation)==26
 newhb=16+48*len(animation)+40;payload=bytearray();records=[]
 for k in animation:
  rows,rep,r,encoded=tiles[k];rr=bytearray(r);struct.pack_into('>I',rr,10,newhb+len(payload));records.append(rr);payload.extend(encoded)
 fr=bytearray(old[16+48*nt:56+48*nt]);rowt,fh,fo=struct.unpack_from('>HHI',fr);fb=old[fo:fo+rowt*6//8*fh];struct.pack_into('>I',fr,4,newhb+len(payload));payload.extend(fb)
 group_offset=newhb+len(payload);record_bytes=24;group_header_bytes=16+record_bytes*len(cells);group_payload=bytearray();group_records=[]
 for c in cells:
  group_records.append(struct.pack('>6H3I',c['plane'],c['palette'],c['x'],c['y'],c['w'],c['h'],group_offset+group_header_bytes+len(group_payload),c['passes'],c['bytes']));group_payload.extend(c['pixels'])
 bank=src[:prefix]+b'T6P '+struct.pack('>III',len(animation),1,newhb)+b''.join(records)+fr+payload+struct.pack('>4sIII',b'G127',len(cells),len(palette_names),record_bytes)+b''.join(group_records)+group_payload
 destination.mkdir(parents=True,exist_ok=True);(destination/'ARTGRAV.BIN').write_bytes(bank)
 report=dict(strip_width=width,bank_bytes=len(bank),allocated=((len(bank)+2047)//2048)*2048+16,group_offset=group_offset,static_chunks=len(cells),max_static_cels=sum(c['passes'].bit_count() for c in cells),palettes=palette_names,planes=planes,cells=[{k:v for k,v in c.items() if k!='pixels'} for c in cells],composite_hashes=composite_hashes,bank_sha256=hashlib.sha256(bank).hexdigest())
 (destination/'report.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k not in ['cells','composite_hashes']},indent=2),flush=True)
 return report
