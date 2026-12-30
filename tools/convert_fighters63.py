"""Offline 6-bit fighter bank -> 4-bit native CEL bank with palette-index medoids."""
from pathlib import Path
import argparse,struct,json,hashlib,collections
from repack_stage62 import unpack_rows

def palettes(path):
    labels={};current=[];fresh=False
    for raw in path.read_text().splitlines():
        if not raw.strip():continue
        if not raw[0].isspace():
            if 'EQU' in raw:continue
            if not fresh:current=[]
            name=raw.strip();current.append(name);labels.setdefault(name,[]);fresh=True;continue
        t=raw.split(None,1)
        if len(t)>1 and t[0] in ('DCDU','DCWU','DCB'):
            fresh=False
            try:values=[int(v.strip(),0) for v in t[1].split(',')]
            except ValueError:continue  # Unrelated assembly pointer tables.
            for name in current:labels[name].extend(values)
    for v in labels.values():
        if v and v[0]==256 and 64<len(v)<257:v+=[0]*(257-len(v))   # v228: WAGON1P says 256 and lists 99
    return {k:v[1:1+v[0]] for k,v in labels.items() if v and len(v)>=v[0]+1}

def row4(row,legacy=False):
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
    # Packed EOL is a two-bit packet. A completed row needs no marker;
    # the row offset and word padding still delimit the stored row.
    if legacy:fields.append((0,8))
    elif x<w:fields.append((0,2))
    body=bytearray();acc=nb=0
    for v,n in fields:
        assert 0<=v<(1<<n)
        acc=(acc<<n)|v;nb+=n
        while nb>=8:nb-=8;body.append((acc>>nb)&255)
    if nb:body.append((acc<<(8-nb))&255)
    words=max(2,(1+len(body)+3)//4);assert words-2<256
    return bytes([words-2])+body+bytes(words*4-1-len(body))

def select_colors(count,rep,pals):
    used=sorted(count)
    def color(p,i):return p[rep[i]] if rep[i]<len(p) else 0
    signature={i:tuple(bool(color(p,i)) for p in pals) for i in used}
    def rgb(p,i):
        c=color(p,i);return(c&31,(c>>5)&31,(c>>10)&31)
    distance={i:{j:(sum(sum((a-b)**2 for a,b in zip(rgb(p,i),rgb(p,j))) for p in pals) if signature[i]==signature[j] else 10**12) for j in used} for i in used}
    if len(used)<=15:return used,{i:i for i in used},distance
    groups={sig:[i for i in used if signature[i]==sig] for sig in set(signature.values())}
    assert len(groups)<=15
    selected=[max(group,key=lambda i:(count[i],-i)) for _,group in sorted(groups.items())]
    def cost(chosen):return sum(count[i]*min(distance[i][j] for j in chosen) for i in used)
    while len(selected)<15:
        candidate=min((i for i in used if i not in selected),key=lambda i:(cost(selected+[i]),-count[i],i))
        selected.append(candidate)
    # Partition refinement chooses an existing source index for each cluster.
    for _ in range(6):
        clusters={j:[] for j in selected}
        for i in used:clusters[min(selected,key=lambda j:(distance[i][j],j))].append(i)
        refined=[]
        for j,cluster in clusters.items():
            if not cluster:refined.append(j);continue
            refined.append(min(cluster,key=lambda c:(sum(count[i]*distance[i][c] for i in cluster),-count[c],c)))
        if cost(refined)>=cost(selected):break
        selected=refined
    selected.sort(key=lambda i:(-count[i],i))
    mapping={i:min(selected,key=lambda j:(distance[i][j],j)) for i in used}
    assert all(signature[i]==signature[j] for i,j in mapping.items())
    return selected,mapping,distance

def convert(source,destination,paldata,palnames):
    assert source.resolve()!=destination.resolve(), 'Keep the six-bit reference bank separate'
    h=source.read_bytes();assert h[:4]==b'CEL7'
    n,nc,setid=struct.unpack_from('>III',h,4);assert len(h)==16+40*n
    chunks=[source.with_suffix('.C%02d'%i).read_bytes() for i in range(nc)]
    pals=[paldata[p] for p in palnames];newchunks=[];records=[];stats=[];changed=weighted_error=opaque=0
    errors={name:{'changed_pixels':0,'squared_rgb5_error':0} for name in palnames}
    for frame in range(n):
        off,w,height=struct.unpack_from('>IHH',h,16+40*frame);rep=list(h[24+40*frame:56+40*frame])
        rows,_=unpack_rows(chunks[off>>24],off&0xffffff,w,height,6)
        count=collections.Counter(v for row in rows for v in row if v)
        selected,mapping,distance=select_colors(count,rep,pals)
        slot={color:i+1 for i,color in enumerate(selected)};mp={0:0,**{i:slot[j] for i,j in mapping.items()}}
        reduced=[[mp[v] for v in row] for row in rows];encoded=b''.join(row4(row) for row in reduced)
        decoded,used=unpack_rows(encoded,0,w,height,4);assert decoded==reduced and used==len(encoded)
        assert all((a==0)==(b==0) for row,newrow in zip(rows,reduced) for a,b in zip(row,newrow))
        newrep=[0]+[rep[i] for i in selected]+[0]*(31-len(selected))
        def pc(p,index):return p[index] if index<len(p) else 0
        for p in pals:
            assert all(bool(pc(p,rep[i]))==bool(pc(p,newrep[mp[i]])) for i in count)
        for name,p in zip(palnames,pals):
            for i,j in mapping.items():
                ca,cb=pc(p,rep[i]),pc(p,rep[j])
                errors[name]['changed_pixels']+=count[i]*(ca!=cb)
                errors[name]['squared_rgb5_error']+=count[i]*sum((((ca>>shift)&31)-((cb>>shift)&31))**2 for shift in (0,5,10))
        numchanged=sum(count[i] for i,j in mapping.items() if any(pc(p,rep[i])!=pc(p,rep[j]) for p in pals))
        changed+=numchanged;opaque+=sum(count.values());weighted_error+=sum(count[i]*distance[i][mapping[i]] for i in count)
        if not newchunks or len(newchunks[-1])+len(encoded)>16384:newchunks.append(bytearray())
        assert len(encoded)<=16384 and len(newchunks)<=48
        location=((len(newchunks)-1)<<24)|len(newchunks[-1]);newchunks[-1].extend(encoded)
        records.append(struct.pack('>IHH',location,w,height)+bytes(newrep))
        stats.append({'frame':frame,'width':w,'height':height,'source_indices':len(count),'changed_pixels':numchanged,'opaque_pixels':sum(count.values()),'packed_bytes':len(encoded)})
    destination.parent.mkdir(parents=True,exist_ok=True)
    for stale in destination.parent.glob(destination.stem+'.C[0-9][0-9]'):stale.unlink()
    destination.write_bytes(b'CEL4'+struct.pack('>III',n,len(newchunks),setid)+b''.join(records))
    for i,c in enumerate(newchunks):destination.with_suffix('.C%02d'%i).write_bytes(c)
    oldbytes=len(h)+sum(map(len,chunks));newbytes=destination.stat().st_size+sum(map(len,newchunks))
    return {'source':source.name,'set_id':setid,'frames':n,'old_chunks':nc,'new_chunks':len(newchunks),'source_bank_bytes':oldbytes,'four_bit_bank_bytes':newbytes,'saved_bytes':oldbytes-newbytes,'lossless_frames':sum(x['changed_pixels']==0 for x in stats),'opaque_pixels':opaque,'changed_pixels':changed,'mean_squared_rgb5_error_per_channel_per_palette':weighted_error/max(1,opaque*len(pals)*3),'palettes':palnames,'palette_error':errors,'frame_stats':stats}

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('destination',type=Path);p.add_argument('--palette-file',type=Path,required=True);p.add_argument('--palettes',nargs='+',required=True);p.add_argument('--report',type=Path);a=p.parse_args()
    r=convert(a.source,a.destination,palettes(a.palette_file),a.palettes)
    if a.report:a.report.write_text(json.dumps(r,indent=2))
    print(json.dumps({k:v for k,v in r.items() if k!='frame_stats'},indent=2))
