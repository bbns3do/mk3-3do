"""Replace the data under a label with one word (buffers the 3DO port never
uses for this matchup).  usage: stripdata.py file.s LABEL..."""
import sys
f=sys.argv[1]; labs=set(sys.argv[2:])
out=[]; skip=False; n=0
for l in open(f):
    if l.strip() and not l[0].isspace():
        if skip: skip=False
        out.append(l)
        if l.strip() in labs: skip=True; out.append('\tDCD\t0\t; 3DO: data removed (tools/stripdata.py)\n')
        continue
    if skip and l.split() and l.split()[0] in ('DCB','DCW','DCD','DCDU','DCWU','ALIGN'):
        n+=1; continue
    out.append(l)
open(f,'w').write(''.join(out))
print('stripdata',f,n,'lines')
