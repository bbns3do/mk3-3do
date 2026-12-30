"""frames.py PSX BIN CEL : animation -> frames; which frames belong to which animations, with packed sizes"""
import re,sys,struct
psx,binf,cel=sys.argv[1:4]
b=open(binf,'rb').read();h=open(cel,'rb').read();n,nc,_=struct.unpack_from('>3I',h,4)
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from repack_stage62 import unpack_rows
ch=[Path(cel).with_suffix('.C%02d'%i).read_bytes() if Path(cel).with_suffix('.C%02d'%i).exists() else b'' for i in range(99)]
size={};chunk={}
for i in range(n):
    loc,w,H=struct.unpack_from('>IHH',h,16+40*i);chunk[i]=loc>>24
    size[i]=unpack_rows(ch[loc>>24],loc&0xffffff,w,H,4)[1] if w else 0
off=0;lab={};anims={};order=[];cur=None;tabs={};ct=None
for l in open(psx,errors='replace').read().splitlines():
    s=l.split(';')[0].rstrip()
    m=re.match(r'^(\w+):',s)
    if m:
        nm=m[1];lab[nm]=off
        if 'anitab' in nm.lower():ct=nm;tabs[ct]=[];cur=None
        elif nm.startswith('a_'):cur=nm;anims[cur]=[];order.append(cur);ct=None
        s=s[m.end():]
    m=re.match(r'\s*(DD|DW|DB|ALIGN)\s+(.*)',s,re.I)
    if not m:continue
    items=[x.strip() for x in m[2].split(',') if x.strip()]
    if m[1].upper()=='ALIGN':off=(off+3)&~3;continue
    if m[1].upper()=='DD':
        for x in items:
            mm=re.match(r'(\w+)\s*-',x)
            if not mm:
                if ct:tabs[ct].append(x)
                continue
            if ct:tabs[ct].append(mm[1])
            elif cur:anims[cur].append(mm[1])
    off+={'DD':4,'DW':2,'DB':1}[m[1].upper()]*len(items)
be=lambda o:struct.unpack('>I',b[o:o+4])[0]
def ids(fr):
    o=lab[fr];r=[]
    while len(r)<9:
        if o+4>len(b):break
        sub=be(o);o+=4
        if not sub or sub+4>len(b):break
        img=be(sub)
        if img+8<=len(b) and b[img:img+4]==b'MK3C':r.append(be(img+4)&0xffff)
        else:break
    return r
A={}
for a in order:
    s=[]
    for f in anims[a]:
        if f in lab and not f.startswith('a_'):s+=ids(f)
    A[a]=s
use={}
for a,s in A.items():
    for i in s:use.setdefault(i,set()).add(a)
if __name__=='__main__':
    print('label end',off,'file',len(b));print({k:len(v) for k,v in tabs.items()})
    for t,v in tabs.items():print(t,' '.join('%d:%s'%(i,x) for i,x in enumerate(v)))
    miss=[i for i in range(n) if i not in use];print('unmapped frames',miss)
    for a in order:
        o=[i for i in set(A[a]) if use[i]=={a}]
        print('%-24s frames %2d  own %2d  own bytes %6d %s'%(a,len(set(A[a])),len(o),sum(size[i] for i in o),'DEFERRED '+str([i for i in A[a] if chunk[i]>=32]) if any(chunk[i]>=32 for i in A[a]) else ''))
