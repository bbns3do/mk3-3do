"""Packed row codec and original image decoder from the port conversion tools."""

def unbetter(b):
    n=(b[0]|(b[1]<<8)|(b[2]<<16))-4
    n=n+n//3-(b[3]>>6)
    d=b[4:]; vals=[]
    for i in range(0,len(d)-2,3):
        c1,c2,c3=d[i],d[i+1],d[i+2]
        vals+= [c1>>2,(c2>>4)|((c1<<4)&0x30),((c2<<2)&0x3c)|(c3>>6),c3&0x3f]
    vals=vals[:n]; o=[]; k=0
    while k<len(vals):
        i=vals[k]; k+=1
        if i<32: o+=[vals[k]]*(i+1); k+=1
        else:
            i-=32; o+=vals[k:k+i+1]; k+=i+1
    return o

def bits_pack(fields):
    """[(value, nbits)] -> bytes, MSB first"""
    acc=0; n=0; out=bytearray()
    for v,b in fields:
        acc=(acc<<b)|(v&((1<<b)-1)); n+=b
        while n>=8: n-=8; out.append((acc>>n)&255)
    if n: out.append((acc<<(8-n))&255)
    return out

def row6(line):
    f=[]; x=0; sw=len(line)
    while x<sw:
        k=1
        if line[x]==0:
            while x+k<sw and k<64 and line[x+k]==0: k+=1
            if x+k==sw: break                       # trailing transparency: end of row
            f.append((2,2)); f.append((k-1,6))
        else:
            r=1
            while x+r<sw and r<64 and line[x+r]==line[x]: r+=1
            if r>=3: k=r; f+= [(3,2),(k-1,6),(line[x],6)]
            else:
                while x+k<sw and k<64 and line[x+k]!=0 and not (x+k+2<sw and line[x+k]==line[x+k+1]==line[x+k+2]): k+=1
                f+= [(1,2),(k-1,6)]+[(v,6) for v in line[x:x+k]]
        x+=k
    f.append((0,8))                                 # end of row
    body=bits_pack(f)
    words=max(2,(1+len(body)+3)//4)
    assert words-2<256, 'row too long for an 8-bit offset'
    r=bytearray([words-2])+body
    return bytes(r+b'\0'*(words*4-len(r)))

def unrow6(data,off,w):
    """decode one row (as the cel engine does) -> (slots, next offset)"""
    words=data[off]+2; nxt=off+words*4
    bitpos=(off+1)*8; line=[]
    def rd(b):
        nonlocal bitpos
        v=0
        for _ in range(b):
            v=(v<<1)|((data[bitpos>>3]>>(7-(bitpos&7)))&1); bitpos+=1
        return v
    while len(line)<w:
        t=rd(2)
        if t==0: break
        n=rd(6)+1
        if t==1: line+=[rd(6) for _ in range(n)]
        elif t==2: line+=[0]*n
        else: v=rd(6); line+=[v]*n
    line+= [0]*(w-len(line))
    return line[:w], nxt
