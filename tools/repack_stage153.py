"""Losslessly minimize native packed row instructions. No new runtime decoding.

Keep all animation frames, exact palette indices, transparency, dimensions,
coordinates and floor bytes. Remove only three disabled, superseded cell
descriptors; live distant CELs retain their three separate color masks.
"""
from pathlib import Path
import struct,json,sys,hashlib
from repack_stage62 import unpack_rows
R=Path(__file__).resolve().parents[1]

def optimal(rows,bpp):
 out=bytearray()
 for row in rows:
  w=len(row);cost=[0]*(w+1);choice=[None]*w;packets=[0]*(w+1)
  zero=w
  while zero and row[zero-1]==0:zero-=1
  for x in range(w-1,-1,-1):
   if x>=zero:cost[x]=2;packets[x]=1;choice[x]=(0,w-x);continue
   best=(10**9,10**9);pick=None
   # literal and repeated packets may contain zero indices: the CEL's
   # unchanged transparency flags still leave those destination pixels alone.
   run=1
   while x+run<w and run<64 and row[x+run]==row[x]:run+=1
   for n in range(1,min(64,w-x)+1):
    v=(8+n*bpp+cost[x+n],1+packets[x+n])
    if v<best:best=v;pick=(1,n)
    if n<=run:
     mode=2 if row[x]==0 else 3;bits=8 if mode==2 else 8+bpp
     v=(bits+cost[x+n],1+packets[x+n])
     if v<best:best=v;pick=(mode,n)
   cost[x],packets[x]=best;choice[x]=pick
  fields=[];x=0
  while x<w:
   mode,n=choice[x];fields.append((mode,2))
   if not mode:break
   fields.append((n-1,6))
   if mode==1:fields.extend((a,bpp) for a in row[x:x+n])
   elif mode==3:fields.append((row[x],bpp))
   x+=n
  body=bytearray();acc=nb=0
  for v,bits in fields:
   acc=(acc<<bits)|v;nb+=bits
   while nb>=8:nb-=8;body.append((acc>>nb)&255)
  if nb:body.append((acc<<(8-nb))&255)
  words=max(2,(1+len(body)+3)//4);assert words-2<256
  out.append(words-2);out.extend(body);out.extend(bytes(words*4-1-len(body)))
 return bytes(out)

def main():
 report=[];positions={}
 for mode,oldro in [('shared',189280),('static',188852)]:
  original=(R/'stage153_reference'/('ARTGRAV_'+mode+'.BIN')).read_bytes();pre=4+12*int.from_bytes(original[:4],'big');b=original[pre:];nt,nf,hb=struct.unpack_from('>3I',b,4);assert nt==26 and nf==1
  new=bytearray(b[:hb]);tile_saving=0;pixel_checks=0
  for i in range(nt):
   at=16+48*i;_,_,_,_,w,h,off=struct.unpack_from('>BBHHHHI',b,at);rows,n=unpack_rows(b,off,w,h,6);encoded=optimal(rows,6)
   assert unpack_rows(encoded,0,w,h,6)[0]==rows and len(encoded)<=n
   struct.pack_into('>I',new,at+10,len(new));new.extend(encoded);tile_saving+=n-len(encoded);pixel_checks+=w*h
  at=16+48*nt;rowt,fh,off=struct.unpack_from('>HHI',b,at);struct.pack_into('>I',new,at+4,len(new));new.extend(b[off:off+rowt*fh*6//8])
  oldgo=88184;count=struct.unpack_from('>I',b,oldgo+4)[0];groups=[];payload=bytearray();near_saving=0
  for i in range(count):
   r=struct.unpack_from('>6H3I32B',b,oldgo+16+56*i);pl,pa,x,y,w,h,off,bpp,n,*rep=r
   if not pl:continue
   rows,used=unpack_rows(b,off,w,h,bpp);assert used==n;encoded=optimal(rows,bpp)
   assert unpack_rows(encoded,0,w,h,bpp)[0]==rows and len(encoded)<=n
   groups.append((pl,pa,x,y,w,h,len(payload),bpp,len(encoded),rep));payload.extend(encoded);near_saving+=n-len(encoded);pixel_checks+=w*h
  go=len(new);base=go+16+56*len(groups)
  new.extend(struct.pack('>4s3I',b'G129',len(groups),13,56))
  new.extend(b''.join(struct.pack('>6H3I32B',*g[:6],base+g[6],*g[7:9],*g[9]) for g in groups));new.extend(payload)
  oldfar=175840;head=list(struct.unpack_from('>4s7I',b,oldfar));far=len(new);head[7]=far+32;records=[];payload=bytearray();far_saving=0
  for i in range(head[2]):
   r=list(struct.unpack_from('>6H2I32H',b,oldfar+32+84*i));x,y,w,h,bpp,pad,off,n,*rep=r;rows,used=unpack_rows(b,off,w,h,bpp);assert used==n;encoded=optimal(rows,bpp)
   assert unpack_rows(encoded,0,w,h,bpp)[0]==rows and len(encoded)<=n
   r[6]=far+32+84*head[2]+len(payload);r[7]=len(encoded);records.append(struct.pack('>6H2I32H',*r));payload.extend(encoded);far_saving+=n-len(encoded);pixel_checks+=w*h
  new.extend(struct.pack('>4s7I',*head));new.extend(b''.join(records));new.extend(payload)
  rgb=len(new);tail=bytearray(b[oldro:]);shift=rgb-oldro
  for at in [16,20,24]:struct.pack_into('>I',tail,at,struct.unpack_from('>I',tail,at)[0]+shift)
  assert struct.unpack_from('>I',tail,8)[0]==0
  new.extend(tail);out=original[:pre]+new
  (R/'grave_assets'/('ARTGRAV_'+mode+'.BIN')).write_bytes(out)
  positions[mode]=(go,far,rgb,len(groups));report.append(dict(mode=mode,old_bytes=len(original),bytes=len(out),old_allocated=((len(original)+2047)//2048)*2048+16,allocated=((len(out)+2047)//2048)*2048+16,animation_bytes_saved=tile_saving,near_bytes_saved=near_saving,far_bytes_saved=far_saving,pixels_verified=pixel_checks,floor_bytes_unchanged=rowt*fh*6//8,live_near_cels=len(groups),source_indices_equal=True,sha256=hashlib.sha256(out).hexdigest()))
 go,far,_,n=positions['shared'];assert positions['static'][0]==go and positions['static'][1]==far
 h=(R/'stage153_reference/grave122_bank.h').read_text().replace('GRAVE127_GROUPS 22','GRAVE127_GROUPS '+str(n)).replace('GRAVE127_OFFSET 88184','GRAVE127_OFFSET '+str(go)).replace('GRAVE139_OFFSET 175840','GRAVE139_OFFSET '+str(far)).replace('GRAVE135_OFFSET 189280','GRAVE135_OFFSET '+str(positions['shared'][2])).replace('GRAVE135_OFFSET 188852','GRAVE135_OFFSET '+str(positions['static'][2]))
 (R/'rt/grave122_bank.h').write_text(h)
 (R/'build_assets/BKGDS/ARTGRAV.BIN').write_bytes((R/'grave_assets/ARTGRAV_shared.BIN').read_bytes())
 (R/'stage153_audit.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
if __name__=='__main__':main()
