"""v234: which strikes and effects use an entry that tools/roster225.py files under somebody else (a program without him drops it).
The robots share a strike table; each has only his own weapons, so their net, bomb, rocket and spear lines are expected."""
import re,sys
from pathlib import Path;R=str(Path(__file__).resolve().parent.parent)+'/';sys.path.insert(0,R+'tools');import roster225 as r
s=open(R+'src/mkreact.c',encoding='latin-1').read();i=s.index('JUMPTBL reaction_tables []')
b=re.sub(r'/\*.*?\*/|//[^\n]*','',s[i:s.index('};',i)],flags=re.S);T=[x.strip() for x in b[b.index('{')+1:].split(',') if x.strip()]
L=open(R+'data/mkstk.s').read().split('\n');lab={};cur=[]
for l in L:
    if l and not l[0].isspace():
        n=l.split()[0]
        if 'EQU' in l or l[0]==';':continue
        cur=lab.setdefault(n,[]) if not (cur is not None and False) else cur
        continue
    t=l.split(None,1)
    if t and t[0] in('DCDU','DCWU'):cur.append(t[1].strip().strip('()'))
# consecutive labels share data
order=[l.split()[0] for l in L if l and not l[0].isspace() and 'EQU' not in l and l[0]!=';']
def data(n):
    k=order.index(n)
    while not lab[order[k]]:k+=1
    return lab[order[k]]
def react(n):
    d=data(n);return int(d[4],16)>>8
bad=[];badf=[]
for f in r.ALL:
    tb=r.STRIKES[f]
    for k,e in enumerate(data(tb)):
        if e in('0',''):continue
        try:x=react(e)
        except Exception as ex:print(f,k,e,'?',ex);continue
        nm=T[x]
        if nm in r.OWNER and f not in r.OWNER[nm]:badf.append((f,nm))
        if nm in r.OWNER and f not in r.OWNER[nm] and '--quiet' not in sys.argv:print('%-8s strike %2x %-22s -> %s, filed under %s'%(f,k,e,nm,r.OWNER[nm]));bad.append(nm)
gun={'robo1':('r_net','r_robo_bomb','r_spear'),'robo2':('r_rocket','r_spear'),'smoke':('r_net','r_rocket','r_robo_bomb')}
wrong=[(f,n) for f,n in badf if n not in gun.get(f,())]
if wrong:sys.exit('v234: a strike whose reaction is filed under other fighters only (tools/roster225.py OWNER): %s'%wrong)
if '--quiet' in sys.argv:sys.exit(0)
import glob,os
def tab(f,n):
    o={};r.table(open(R+'src/'+f,encoding='latin-1').read().replace('\r\n','\n'),n,lambda k,v:o.__setitem__(k,v));return o
src={os.path.basename(f):open(f,encoding='latin-1').read() for f in glob.glob(R+'src/*.[ch]')};D={}
for t in src.values():
    for m in re.finditer(r'#define\s+(FX_\w+)\s+(0x[0-9a-fA-F]+|\d+)',t):D[m[1]]=int(m[2],0)
fx=tab('mkfx.c','fx_table')
for n,k in sorted(D.items(),key=lambda x:x[1]):
    if fx.get(k) in r.OWNER:
        u=[]
        for f,t in src.items():
            fn='?'
            for l in t.split('\n'):
                m=re.match(r'^(?:static |__inline )?(?:void|WORD|short|int)\s+(\w+)\s*\(',l)
                if m and not l.rstrip().endswith(';'):fn=m[1]
                if re.search(r'create_fx\w*\s*\([^;]*\b%s\b'%n,l):u.append(f+':'+fn)
        if u:print('effect %-22s of %-20s used in %s'%(fx[k],'/'.join(r.OWNER[fx[k]]),' '.join(sorted(set(u)))))
