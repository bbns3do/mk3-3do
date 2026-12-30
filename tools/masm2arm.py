"""MK3 data converter: MASM (Win95 build) data modules -> armasm source.

The MK3 data files only use: labels, PUBLABEL/PUBLIC/EXTERN, DB/DW/DD (numbers,
strings, symbols, symbol arithmetic), ALIGN, '=' / equ constants, include,
BEGIN_DATA/END_DATA/BEGIN_OVERLAY/END_OVERLAY (from the missing win95.i /
overlay.i).  armasm assembles big-endian, so every DW/DD comes out in the 3DO's
byte order; DB data stays byte-for-byte.

Naming: Microsoft C prefixed '_' to C symbols, so asm '_foo' is C 'foo'.  Every
identifier that starts with '_' loses one underscore.

OVLEXTRN.I's '_X equ _start_ - N' fixup placeholders are dropped: the module is
linked statically, so _X resolves to the real resident symbol.

usage: masm2arm.py <module.asm> <out.s> <areaname> [--overlay]
"""
import os,re,sys

ROOT='/home/claude/mk3win/source_windows_final_7_29_96/ASM'
ident_re=re.compile(r'[A-Za-z_$?@][\w$?@]*')

def resolve(base_dir,inc):
    """case-insensitive include lookup (DOS paths)"""
    inc=inc.strip().strip('"').replace('\\','/')
    for start in (base_dir,ROOT):
        cur=start; ok=True
        for part in inc.split('/'):
            if part in ('','.'): continue
            if part=='..': cur=os.path.dirname(cur); continue
            try: m=[x for x in os.listdir(cur) if x.lower()==part.lower()]
            except NotADirectoryError: m=[]
            if not m: ok=False; break
            cur=os.path.join(cur,m[0])
        if ok and os.path.isfile(cur): return cur
    return None

def cname(s):
    return s[1:] if s.startswith('_') and len(s)>1 else s

def conv_num(tok):
    t=tok
    if re.fullmatch(r'[0-9][0-9A-Fa-f]*[hH]',t): return '0x'+t[:-1]
    if re.fullmatch(r'[01]+[bB]',t): return str(int(t[:-1],2))
    if re.fullmatch(r'[0-9]+[dD]',t): return t[:-1]
    return None

class Conv:
    def __init__(self,overlay=False):
        self.out=[]; self.exports=set(); self.imports=set(); self.labels=set()
        self.equs={}; self.overlay=overlay; self.skip_stack=[]; self.defined_syms=set()
        self.in_macro=False; self.used=set()
        self.stub_images=False; self.stubbing=None; self.images=[]   # (label, first DB line index)

    def expr(self,e):
        """MASM expression -> armasm expression"""
        e=e.strip()
        def tok(m):
            t=m.group(0)
            n=conv_num(t)
            if n is not None: return n
            if t[0].isdigit(): return t
            if t.upper() in ('OR','AND','XOR','SHL','SHR','NOT','MOD'): return ':%s:'%t.upper()
            name=cname(t)
            if name in self.equs: return self.equs[name]
            self.used.add(name); return name
        # hex like 0ffffH, idents, decimal
        return re.sub(r'[0-9][0-9A-Fa-f]*[hH]\b|[0-9]+\b|[A-Za-z_$?@][\w$?@]*',tok,e)

    def split_args(self,s):
        args=[]; cur=''; q=None
        for c in s:
            if q:
                cur+=c
                if c==q: q=None
            elif c in '"\'':
                q=c; cur+=c
            elif c==',':
                args.append(cur); cur=''
            else: cur+=c
        if cur.strip()!='' or args: args.append(cur)
        return [a.strip() for a in args]

    def data(self,kind,args):
        a=self.split_args(args)
        if kind=='DB':
            parts=[]
            for x in a:
                if x[:1] in '"\'':
                    body=x[1:-1]
                    # armasm strings: escape double quotes and $
                    parts.append('"'+body.replace('"','""').replace('$','$$')+'"' if body else '')
                elif re.fullmatch(r'(\d+)\s+dup\s*\((.*)\)',x,re.I):
                    m=re.fullmatch(r'(\d+)\s+dup\s*\((.*)\)',x,re.I)
                    parts+= [self.expr(m.group(2))]*int(m.group(1))
                else: parts.append(self.expr(x))
            parts=[p for p in parts if p!='']
            for i in range(0,len(parts),16):
                self.out.append('\tDCB\t'+','.join(parts[i:i+16]))
        else:
            d={'DW':'DCWU','DD':'DCDU'}[kind]
            # big-endian: "worldtlxN+16/8" (or +2) addresses the integer half of
            # a 32-bit POS; on the 3DO that half comes first (mksony.h POS swap)
            args=re.sub(r'\b(_?worldtlx\d?)\s*\+\s*(16\s*/\s*8|2)\b',r'\1',args,flags=re.I)
            a=self.split_args(args)
            vals=[]
            for x in a:
                m=re.fullmatch(r'(\d+)\s+dup\s*\((.*)\)',x,re.I)
                if m: vals+=[self.expr(m.group(2))]*int(m.group(1))
                else: vals.append(self.expr(x))
            for i in range(0,len(vals),8):
                self.out.append('\t%s\t%s'%(d,','.join(vals[i:i+8])))

    def line(self,raw,fname):
        s=raw.split(';')[0].rstrip() if '"' not in raw and "'" not in raw else self.strip_comment(raw)
        st=s.strip()
        if not st: return
        up=st.upper(); first=up.split()[0]
        # conditional assembly (only ifndef/ifdef OVERLAY_SYMBOLS appear)
        if first=='IF':
            try: val=int(eval(self.expr(st.split(None,1)[1]).replace(':OR:','|').replace(':AND:','&'),{}))
            except Exception: raise SystemExit('cannot evaluate %r in %s'%(st,fname))
            self.skip_stack.append(val==0); return
        if first in ('IFNDEF','IFDEF'):
            sym=st.split()[1]
            defined= sym.upper()=='OVERLAY_SYMBOLS'
            self.skip_stack.append(defined if first=='IFNDEF' else not defined); return
        if first=='ELSE': self.skip_stack[-1]=not self.skip_stack[-1]; return
        if first=='ENDIF': self.skip_stack.pop(); return
        if any(self.skip_stack): return
        if self.in_macro:
            if first=='ENDM': self.in_macro=False
            return
        toks=st.split()
        if len(toks)>1 and toks[1].upper()=='MACRO': self.in_macro=True; return
        if first=='INCLUDE':
            inc=st.split(None,1)[1].strip()
            inc=re.sub(r'TPGSUFF','tpg',inc,flags=re.I)      # COMPRESS.I: TPGSUFF equ tpg (uncompressed art)
            if inc.lower() in ('win95.i','ovlextrn.i','overlay.i','compress.i'): return
            p=resolve(os.path.dirname(fname),inc)
            if p is None: raise SystemExit('include not found: %s (from %s)'%(inc,fname))
            self.file(p); return
        if first in ('BEGIN_DATA','END_DATA','END_OVERLAY','END','.386','.386P','.MODEL','ASSUME'): return
        if first=='BEGIN_OVERLAY':
            self.out.append('start_'); self.labels.add('start_'); return
        if 'SEGMENT' in up.split()[1:2] or 'ENDS' in up.split()[1:2]: return
        if first=='PUBLIC' or first=='GLOBAL':
            for n in self.split_args(st.split(None,1)[1]): self.exports.add(cname(n.split(':')[0].strip()))
            return
        if first in ('EXTERN','EXTRN'):
            for n in self.split_args(st.split(None,1)[1]):
                self.imports.add(cname(n.split(':')[0].strip()))
            return
        if first=='PUBLABEL':
            n=cname(st.split()[1]); self.exports.add(n); self.label(n); return
        if first=='ALIGN':
            n=int(self.expr(st.split()[1]),0) if len(st.split())>1 else 4
            self.out.append('\tALIGN\t%d'%n); return
        if first in ('CNOP',): return
        m=re.match(r'^([A-Za-z_$?@][\w$?@]*)\s*(=|equ\b)\s*(.*)$',st,re.I)
        if m:
            name=cname(m.group(1)); val=m.group(3).strip()
            if re.search(r'\b_start_\b',val): return            # overlay fixup placeholder
            v=self.expr(val)
            if name in self.equs:
                return
            self.equs[name]='('+v+')'; return
        m=re.match(r'^([A-Za-z_$?@][\w$?@]*)\s*:\s*(.*)$',st)
        if m:
            self.label(cname(m.group(1)))
            rest=m.group(2).strip()
            if rest: self.line(rest,fname)
            return
        m=re.match(r'^(?:([A-Za-z_$?@][\w$?@]*)\s+)?(DB|DW|DD)\b\s*(.*)$',st,re.I)
        if m:
            if m.group(1): self.label(cname(m.group(1)))
            if self.stubbing and m.group(2).upper()=='DB': return
            self.data(m.group(2).upper(),m.group(3)); return
        raise SystemExit('unhandled line in %s: %r'%(fname,raw))

    def strip_comment(self,raw):
        out=''; q=None
        for c in raw:
            if q:
                out+=c
                if c==q: q=None
            elif c in '"\'': q=c; out+=c
            elif c==';': break
            else: out+=c
        return out.rstrip()

    def label(self,n):
        self.stubbing=None
        if self.stub_images and n.upper().endswith('_IMG'):
            # pixel data replaced by a stub: 'MK3C' + image id (see build_cels.py)
            self.stubbing=n; self.images.append(n)
            self.labels.add(n); self.out.append(n)
            self.out.append('\tDCDU\t0x4D4B3343,%d'%(len(self.images)-1)); return
        if n in self.labels: n_alt=n+'__dup%d'%len(self.labels); self.out.append(n_alt); return
        self.labels.add(n); self.out.append(n)

    def file(self,path):
        for raw in open(path,errors='replace'):
            self.line(raw.rstrip('\r\n').replace('\x1a',''),path)

def align_labels(out):
    """ARM needs naturally aligned LDR/halfword loads; x86 did not.  A label
    (or run of labels) whose data holds DD (or DW) gets ALIGN 4 (or 2) in front.
    References are symbolic, so the padding only moves the labels."""
    res=[]; run=[]
    def is_label(l): return l and not l[0].isspace() and ' EQU' not in l and '\tEQU' not in l
    i=0
    while i<len(out):
        l=out[i]
        if is_label(l):
            j=i
            while j<len(out) and is_label(out[j]): j+=1
            k=j; kinds=set()
            while k<len(out) and not is_label(out[k]):
                w=out[k].split()[:1]
                if w and w[0] in ('DCB','DCWU','DCDU'): kinds.add(w[0])
                k+=1
            if 'DCDU' in kinds: res.append('\tALIGN\t4')
            elif 'DCWU' in kinds: res.append('\tALIGN\t2')
            res.extend(out[i:j]); i=j; continue
        res.append(l); i+=1
    return res

def main():
    src,dst,area=sys.argv[1],sys.argv[2],sys.argv[3]
    ov='--overlay' in sys.argv
    c=Conv(ov)
    c.stub_images='--stub-images' in sys.argv
    c.file(src if os.path.isabs(src) else resolve(ROOT,src))
    lines=['; generated by masm2arm.py from %s -- do not edit'%src,
           '\tAREA\t|%s|, DATA, ALIGN=2'%area]
    # equates
    eq=[]
    for k,v in c.equs.items():
        eq.append('%s\tEQU\t%s'%(k,v))
    used_ext=(c.used|c.imports)-c.labels-set(c.equs)
    for n in sorted(c.exports & c.labels): lines.append('\tEXPORT\t%s'%n)
    for n in sorted(used_ext): lines.append('\tIMPORT\t%s'%n)
    if ov:
        lines.append('\tEXPORT\t%s_start'%area); lines.append('\tEXPORT\t%s_end'%area)
        lines.append('%s_start'%area)
    body=align_labels(c.out)
    if ov: body=body+['%s_end'%area]
    open(dst,'w').write('\n'.join(eq+lines+body+['\tEND'])+'\n')
    if c.stub_images:
        open(dst[:-2]+'.images.txt','w').write('\n'.join(c.images)+'\n')
    print('%s: %d lines, %d labels, %d exports, %d imports'%(dst,len(body),len(c.labels),len(c.exports&c.labels),len(used_ext)))

if __name__=='__main__': main()
