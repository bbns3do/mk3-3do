"""Build packed native Pit III scenery from its original pages and module geometry."""
from pathlib import Path
import ast,struct,json,hashlib,collections
from convert_fighters63 import palettes
from repack_stage62 import pack6,unpack_rows
root=Path(__file__).resolve().parents[1]
def parse(path):
    lab={};cur=[];fresh=False
    for line in path.read_text().splitlines():
        if not line.strip():continue
        if not line[0].isspace():
            if 'EQU' in line:continue
            if not fresh:cur=[]
            name=line.strip();cur.append(name);lab.setdefault(name,[]);fresh=True;continue
        t=line.split(None,1)
        if len(t)>1 and t[0] in ('DCDU','DCWU','DCB','DCD','DCW'):
            fresh=False
            for name in cur:lab[name].extend(v.strip() for v in t[1].split(','))
    return lab
def num(expr):
    e=ast.parse(expr,mode='eval');allowed=(ast.Expression,ast.Constant,ast.UnaryOp,ast.UAdd,ast.USub,ast.BinOp,ast.Add,ast.Sub,ast.Mult,ast.Div,ast.FloorDiv,ast.Mod,ast.LShift,ast.RShift,ast.BitAnd,ast.BitOr,ast.BitXor,ast.Invert)
    assert all(isinstance(n,allowed) for n in ast.walk(e));return int(eval(compile(e,'<pit64>','eval'),{'__builtins__':{}}))
def pack8(rows):
    out=bytearray()
    for row in rows:
        body=bytearray();x=0
        while x<len(row):
            n=1
            if not row[x]:
                while x+n<len(row) and n<64 and not row[x+n]:n+=1
                if x+n==len(row):break
                body.append(128+n-1)
            else:
                run=1
                while x+run<len(row) and run<64 and row[x+run]==row[x]:run+=1
                if run>=3:n=run;body.extend((192+n-1,row[x]))
                else:
                    while x+n<len(row) and n<64 and row[x+n] and not(x+n+2<len(row) and row[x+n]==row[x+n+1]==row[x+n+2]):n+=1
                    body.append(64+n-1);body.extend(row[x:x+n])
            x+=n
        body.append(0);words=max(2,(len(body)+2+3)//4);out.extend(struct.pack('>H',words-2));out.extend(body);out.extend(bytes(words*4-2-len(body)))
    return bytes(out)
def build():
    labels=parse(root/'build_reference/mkpit64.s');palTables=parse(root/'data/mkpalrgb.s');paldata=palettes(root/'data/mkpalrgb.s');raw=(root/'build_reference/ARTPIT.raw').read_bytes();pages=struct.unpack_from('>I',raw)[0];offs=struct.unpack_from('>'+str(pages)+'I',raw,4)
    tiles={}
    for name in ('MKPIT1BMOD','MKPIT2BMOD','MKPIT3BMOD','MKPIT4BMOD'):
        v=labels[name];count=num(v[2]);blocks=labels[v[3]];headers=labels[v[4]];clut=palTables[v[5]]
        for i in range(count):
            flags,hi=num(blocks[i*5+3]),num(blocks[i*5+4]);key=tuple(num(v) for v in headers[hi*5:hi*5+5]);tiles[key]=clut[(flags>>8)&255]
    static=len(tiles)
    for image,pal in [('SAW2','SAW_P'),('SAW4','SAW_P'),('SAW6','SAW_P'),('THRONEWALL','BGHD3_P')]:
        v=labels[image];header=labels[v[0].split('-')[0].strip()];tiles[tuple(num(v) for v in header[:3])+(num(v[1]),num(v[2]))]=pal
    n=len(tiles);headerbytes=16+n*48;blobs={6:bytearray(),8:bytearray()};records={6:[],8:[]};stats=[];digest=hashlib.sha256()
    for key,palname in sorted(tiles.items()):
        page,x,y,w,h=key;assert page<pages and x+w<=256 and y+h<=256
        rows=[list(raw[offs[page]+(y+j)*256+x:offs[page]+(y+j)*256+x+w]) for j in range(h)];count=collections.Counter(v for row in rows for v in row if v);order=sorted(count,key=lambda i:-count[i])[:31];pal=paldata[palname]
        def rgb(i):
            c=pal[i] if i<len(pal) else 0;return c&31,(c>>5)&31,(c>>10)&31
        mapping={0:0}
        for v in count:
            target=v if v in order else min(order,key=lambda k:sum((a-b)**2 for a,b in zip(rgb(v),rgb(k))))
            mapping[v]=1+order.index(target)
        slots=[[mapping[v] for v in row] for row in rows];rep=bytes([0]+order+[0]*(31-len(order)));digest.update(bytes(v for row in slots for v in row))
        sizes={}
        for bits,pack in ((6,pack6),(8,pack8)):
            packed=pack(slots);decoded,length=unpack_rows(packed,0,w,h,bits);assert decoded==slots and length==len(packed)
            offset=headerbytes+len(blobs[bits]);records[bits].append(struct.pack('>BBHHHHI',page,0,x,y,w,h,offset)+rep+b'\0\0');blobs[bits].extend(packed);sizes[bits]=len(packed)
        stats.append({'page':page,'x':x,'y':y,'width':w,'height':h,'palette':palname,'bytes6':sizes[6],'bytes8':sizes[8]})
    prefix=struct.pack('>I',pages)+b''.join(struct.pack('>I',4+4*pages+8*i) for i in range(pages))+b''.join(struct.pack('>II',0x50360000+i,pages) for i in range(pages))
    result={}
    for bits,path in ((6,root/'build_reference/ARTPIT64.BIN'),(8,root/'build_reference/ARTPIT8.BIN')):
        bank=prefix+('T%dP '%bits).encode()+struct.pack('>III',n,0,headerbytes)+b''.join(records[bits])+blobs[bits];path.parent.mkdir(exist_ok=True);path.write_bytes(bank);result[str(bits)]={'bytes':len(bank),'sha256':hashlib.sha256(bank).hexdigest()}
    (root/'rt/pit64_bank.h').write_text('/* Generated by tools/make_pit64.py. */\n#define PIT64_TILES %d\n'%n)
    report={'static_regions':static,'total_regions':n,'floor_banks':0,'pixel_index_sha256':digest.hexdigest(),'banks':result,'regions':stats,'raw_source_sha256':hashlib.sha256(raw).hexdigest()};(root/'pit64_asset.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='regions'},indent=2))
if __name__=='__main__':build()
