"""Keep original compressed fallback pixels on disc, with stable linked tokens.

Original source files remain the authoritative reference. Animation tables,
descriptors, palettes and exported identities are assembled normally; only DCB
image payloads in three banks become bounded 16-byte resource references.
"""
from pathlib import Path
import json
import re
import struct
from asset_inventory import assembly_layout
from blood_codec import unbetter

NAMES=[('mkbloodt','BLOOD'),('mkexplod','EXPLODE'),('mkfight','FIGHT')]
def fnv(data):
    h=2166136261
    for v in data: h=((h^v)*16777619)&0xffffffff
    return h

def generate(root,out):
    root,out=Path(root),Path(out)
    out.mkdir(parents=True,exist_ok=True)
    banks=out/'cold160_files';banks.mkdir(exist_ok=True)
    overrides={};proof=[];sizes=[]
    for bank,(stem,file) in enumerate(NAMES,1):
        original=root/'data'/(stem+'.s')
        labels,exports,images=assembly_layout(original)
        payload=bytearray();spec={}
        for name,raw in images.items():
            while len(payload)%4: payload.append(0)
            offset=len(payload);payload.extend(raw)
            kind=raw[3]&63
            assert kind in [0,3],(name,kind)
            decoded=bytes(raw[4:]) if kind==0 else unbetter(raw)
            spec[name]=(bank,offset,len(raw))
            proof.append(dict(name=name,bank=bank,offset=offset,raw_bytes=len(raw),raw_hash=fnv(raw),decoded_bytes=len(decoded),decoded_hash=fnv(decoded),compression=kind))
        (banks/(file+'.BIN')).write_bytes(payload);sizes.append(len(payload))
        lines=[];active=None
        for line in original.read_text().splitlines(keepends=True):
            code=line.split(';',1)[0].rstrip()
            if code and not code[0].isspace():
                active=code.strip() if code.strip() in spec else None
                if active:
                    b,o,n=spec[active]
                    lines.append(f'\tALIGN\t4\n\tEXPORT\t{active}\n{active}\n\tDCD\t0x43313630,{b},{o},{n}\n')
                    continue
            if active and code.split() and code.split()[0]=='DCB':continue
            lines.append(line)
        target=out/(stem+'_cold160.s');target.write_text(''.join(lines));overrides[stem]=target
        if stem=='mkbloodt':
            packed_labels,_,_=assembly_layout(target)
            remap={labels[n]-labels['blood_anims']:packed_labels[n]-packed_labels['blood_anims'] for n in images}
            for name in ['native_blood54_data.h','native_blood55_data.h']:
                text=(root/'rt'/name).read_text()
                pattern=r'(static const struct \{ u16 source, frame; \} blood41_sources\[\] = \{)(.*?)(\n\};)'
                m=re.search(pattern,text,re.S);assert m,name
                pairs=[(remap[int(a)],int(b)) for a,b in re.findall(r'\{\s*(\d+),\s*(\d+)\s*\}',m[2])]
                assert len(pairs)==55 and pairs==sorted(pairs)
                body='\n'+''.join(f'  {{ {key}, {frame} }},\n' for key,frame in pairs).rstrip('\n')
                text=text[:m.start(2)]+body+text[m.end(2):]
                (out/('cold160_'+name)).write_text(text)
    # v224: MERCY_13 is a native cel (FXDATA\\MERCY.CEL, read as the mercy starts): 72 images
    assert len(proof)==59,len(proof)   # v228: without the eight BIGXPLOD images (tools/make_xpld228.py)
    (out/'cold160_manifest.json').write_text(json.dumps(dict(banks=sizes,images=proof),indent=2))
    header=['/* Generated from the original assembly pixels, not native CEL output. */']
    for p in proof:header.append(f"extern const unsigned char {p['name']}[];")
    header.append('static const struct {const unsigned char *token;unsigned long raw_bytes,raw_hash,decoded_bytes,decoded_hash;} cold160_checks[]={')
    for p in proof:header.append('  {%s,%du,%du,%du,%du},'%(p['name'],p['raw_bytes'],p['raw_hash'],p['decoded_bytes'],p['decoded_hash']))
    header.append('};\n')
    (out/'cold160_checks.h').write_text('\n'.join(header))
    return overrides,banks,sizes

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);args=p.parse_args()
    generate(Path(__file__).resolve().parents[1],args.output)
