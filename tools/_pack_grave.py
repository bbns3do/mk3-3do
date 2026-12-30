def pack(rows,bpp):
 out=bytearray()
 for row in rows:
  fields=[];x=0
  while x<len(row):
   n=1
   if not row[x]:
    if not any(row[x:]):break   # v215: transparent to the end of the row: end-of-line, however long (was: runs of 64 first)
    while x+n<len(row) and n<64 and not row[x+n]:n+=1
    if x+n==len(row):break
    fields.extend([(2,2),(n-1,6)])
   else:
    run=1
    while x+run<len(row) and run<64 and row[x+run]==row[x]:run+=1
    if run>=3:n=run;fields.extend([(3,2),(n-1,6),(row[x],bpp)])
    else:
     while x+n<len(row) and n<64 and row[x+n] and not(x+n+2<len(row) and row[x+n]==row[x+n+1]==row[x+n+2]):n+=1
     fields.extend([(1,2),(n-1,6)]+[(v,bpp) for v in row[x:x+n]])
   x+=n
  if x<len(row):fields.append((0,2))
  buf=bytearray();acc=nb=0
  for v,bits in fields:
   acc=(acc<<bits)|v;nb+=bits
   while nb>=8:nb-=8;buf.append((acc>>nb)&255)
  if nb:buf.append((acc<<(8-nb))&255)
  words=max(2,(len(buf)+4)//4);assert words-2<256
  out.append(words-2);out.extend(buf);out.extend(bytes(words*4-1-len(buf)))
 return bytes(out)
