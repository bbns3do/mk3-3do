"""Repack existing CEL4 banks without changing palette slots or frame pixels."""
from pathlib import Path
import struct,json,argparse
from repack_stage62 import unpack_rows
from convert_fighters63 import row4 as legacy_row4

def encode_row(row,mode):
    fields=[];x=0;w=len(row)
    while x<w:
        n=1
        if not row[x]:
            while x+n<w and n<64 and not row[x+n]:n+=1
            if x+n==w:break
            fields.extend([(2,2),(n-1,6)])
        else:
            repeat=1
            while x+repeat<w and repeat<64 and row[x+repeat]==row[x]:repeat+=1
            if repeat>=3:n=repeat;fields.extend([(3,2),(n-1,6),(row[x],4)])
            else:
                while x+n<w and n<64 and row[x+n] and not(x+n+2<w and row[x+n]==row[x+n+1]==row[x+n+2]):n+=1
                fields.extend([(1,2),(n-1,6)]+[(v,4) for v in row[x:x+n]])
        x+=n
    if mode=='legacy':fields.append((0,8))
    elif mode=='short' or x<w:fields.append((0,2))
    body=bytearray();acc=nb=0
    for v,n in fields:
        assert 0<=v<(1<<n)
        acc=(acc<<n)|v;nb+=n
        while nb>=8:nb-=8;body.append((acc>>nb)&255)
    if nb:body.append((acc<<(8-nb))&255)
    words=max(2,(1+len(body)+3)//4);assert words-2<256
    return bytes([words-2])+body+bytes(words*4-1-len(body))

def repack(source,destination,mode):
    h=source.read_bytes();assert h[:4]==b'CEL4'
    n,nc,setid=struct.unpack_from('>III',h,4)
    chunks=[source.with_suffix('.C%02d'%i).read_bytes() for i in range(nc)]
    new=[];records=[];stats=[];nonempty=[]
    for i in range(n):
        rec=h[16+i*40:56+i*40];loc,w,height=struct.unpack_from('>IHH',rec)
        rows,used=unpack_rows(chunks[loc>>24],loc&0xffffff,w,height,4)
        old=b''.join(legacy_row4(row,legacy=True) for row in rows)
        assert old==chunks[loc>>24][loc&0xffffff:(loc&0xffffff)+used],(source,i,'legacy encoder differs')
        encoded=b''.join(encode_row(row,mode) for row in rows)
        got,consumed=unpack_rows(encoded,0,w,height,4)
        assert got==rows and consumed==len(encoded)
        assert len(encoded)<=len(old)
        if not new or len(new[-1])+len(encoded)>16384:new.append(bytearray())
        assert len(encoded)<=16384 and len(new)<=48
        off=(len(new)-1)<<24|len(new[-1]);new[-1].extend(encoded)
        records.append(struct.pack('>I',off)+rec[4:])
        stats.append(dict(frame=i,w=w,h=height,old_bytes=used,new_bytes=len(encoded),saved=used-len(encoded)))
        nonempty.append(int(any(any(row) for row in rows)))
    destination.parent.mkdir(parents=True,exist_ok=True)
    destination.write_bytes(b'CEL4'+struct.pack('>III',n,len(new),setid)+b''.join(records))
    for i,c in enumerate(new):destination.with_suffix('.C%02d'%i).write_bytes(c)
    files=[destination,*[destination.with_suffix('.C%02d'%i) for i in range(len(new))]]
    old_alloc=sum((len(c)+15)//16*16+16 for c in [h,*chunks])
    new_alloc=sum((p.stat().st_size+15)//16*16+16 for p in files)
    return dict(fighter=source.stem,mode=mode,frames=n,old_chunks=nc,new_chunks=len(new),logical_before=len(h)+sum(map(len,chunks)),logical_after=len(h)+sum(map(len,new)),allocated_before=old_alloc,allocated_after=new_alloc,allocated_saved=old_alloc-new_alloc,frame_stats=stats,nonempty=nonempty)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('source',type=Path);ap.add_argument('destination',type=Path);ap.add_argument('--mode',choices=['legacy','short','omit'],default='omit');ap.add_argument('--report',type=Path);a=ap.parse_args()
    r=repack(a.source,a.destination,a.mode)
    if a.report:a.report.write_text(json.dumps(r,indent=2))
    print(json.dumps({k:v for k,v in r.items() if k not in ['frame_stats','nonempty']}))
