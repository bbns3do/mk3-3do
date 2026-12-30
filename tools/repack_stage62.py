"""Losslessly repack existing T8P stage tile indices as packed six-bit T6P CELs."""
from pathlib import Path
import argparse,struct,json,hashlib

def unpack_rows(data,offset,w,h,bits):
    rows=[];start=offset
    for y in range(h):
        head=2 if bits==8 else 1
        words=int.from_bytes(data[offset:offset+head],'big')+2
        end=offset+words*4;pos=(offset+head)*8
        assert offset+head<=end<=len(data)
        def read(n):
            nonlocal pos
            assert pos+n<=end*8
            v=0
            for _ in range(n):v=(v<<1)|((data[pos>>3]>>(7-(pos&7)))&1);pos+=1
            return v
        row=[]
        while len(row)<w:
            mode=read(2)
            if mode==0:break
            n=read(6)+1
            if mode==1:row.extend(read(bits) for _ in range(n))
            elif mode==2:row.extend([0]*n)
            else:row.extend([read(bits)]*n)
            assert len(row)<=w
        row.extend([0]*(w-len(row)));rows.append(row);offset=end
    return rows,offset-start

def pack6(rows):
    out=bytearray()
    for row in rows:
        fields=[];x=0;w=len(row)
        while x<w:
            n=1
            if row[x]==0:
                while x+n<w and n<64 and row[x+n]==0:n+=1
                if x+n==w:break
                fields.extend([(2,2),(n-1,6)])
            else:
                repeat=1
                while x+repeat<w and repeat<64 and row[x+repeat]==row[x]:repeat+=1
                if repeat>=3:n=repeat;fields.extend([(3,2),(n-1,6),(row[x],6)])
                else:
                    while x+n<w and n<64 and row[x+n]!=0 and not(x+n+2<w and row[x+n]==row[x+n+1]==row[x+n+2]):n+=1
                    fields.extend([(1,2),(n-1,6)]+[(v,6) for v in row[x:x+n]])
            x+=n
        fields.append((0,8));acc=0;nb=0;body=bytearray()
        for v,n in fields:
            assert 0<=v<(1<<n)
            acc=(acc<<n)|v;nb+=n
            while nb>=8:nb-=8;body.append((acc>>nb)&255)
        if nb:body.append((acc<<(8-nb))&255)
        words=max(2,(1+len(body)+3)//4);assert words-2<256
        out.append(words-2);out.extend(body);out.extend(bytes(words*4-1-len(body)))
    return bytes(out)

def convert(source,destination):
    data=source.read_bytes();pages=struct.unpack_from('>I',data)[0];prefix=4+12*pages
    assert data[prefix:prefix+4]==b'T8P '
    old=data[prefix:];nt,nf,dataoff=struct.unpack_from('>III',old,4)
    assert dataoff==16+48*nt+40*nf
    header=bytearray(old[:dataoff]);header[:4]=b'T6P ';payload=bytearray();records=[];pixelhash=hashlib.sha256()
    for i in range(nt):
        rec=16+48*i;w,h=struct.unpack_from('>HH',old,rec+6);offset=struct.unpack_from('>I',old,rec+10)[0]
        rows,oldbytes=unpack_rows(old,offset,w,h,8)
        assert all(0<=v<32 for row in rows for v in row)
        packed=pack6(rows);decoded,n=unpack_rows(packed,0,w,h,6)
        assert decoded==rows and n==len(packed)
        pixelhash.update(bytes(v for row in rows for v in row))
        struct.pack_into('>I',header,rec+10,dataoff+len(payload));payload.extend(packed)
        records.append({'tile':i,'width':w,'height':h,'old_bytes':oldbytes,'new_bytes':len(packed)})
    floors=[]
    for i in range(nf):
        rec=16+48*nt+40*i;rowt,rows,offset=struct.unpack_from('>HHI',old,rec)
        length=((rowt*6+31)//32)*4*rows;floor=old[offset:offset+length];assert len(floor)==length
        struct.pack_into('>I',header,rec+4,dataoff+len(payload));payload.extend(floor)
        floors.append({'row_texels':rowt,'rows':rows,'bytes':length,'sha256':hashlib.sha256(floor).hexdigest()})
    new=data[:prefix]+header+payload;destination.parent.mkdir(parents=True,exist_ok=True);destination.write_bytes(new)
    # Check the final file, including rep tables and all relocated source offsets.
    b=new[prefix:]
    for i,record in enumerate(records):
        r=16+48*i;assert b[r:r+10]==old[r:r+10] and b[r+14:r+48]==old[r+14:r+48]
        offset=struct.unpack_from('>I',b,r+10)[0];reference=struct.unpack_from('>I',old,r+10)[0]
        assert unpack_rows(b,offset,record['width'],record['height'],6)[0]==unpack_rows(old,reference,record['width'],record['height'],8)[0]
    report={'source_bytes':len(data),'output_bytes':len(new),'saved_bytes':len(data)-len(new),'tiles':records,'floors':floors,'unchanged_pixel_index_sha256':pixelhash.hexdigest(),'source_sha256':hashlib.sha256(data).hexdigest(),'output_sha256':hashlib.sha256(new).hexdigest()}
    return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('destination',type=Path);p.add_argument('--report',type=Path);a=p.parse_args()
    r=convert(a.source,a.destination)
    if a.report:a.report.write_text(json.dumps(r,indent=2))
    print(json.dumps({k:v for k,v in r.items() if k not in ('tiles','floors')},indent=2))
