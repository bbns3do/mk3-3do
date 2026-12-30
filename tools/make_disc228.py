"""v228: one disc with every arena and every fighter.

The root holds the system files, the launcher (LaunchMe), the select program (MK3SEL) and the select screen's files.
Each arena's fight programs (MK3FIG0 ..., MK3X..), pictures, music and arena sounds are in a folder of their own, named as the
launcher names them (launch/arena202.h). What is the same in every arena (the fighters' folders, FXDATA, the fighters'
and finishers' sounds) is on the disc once, in F; rt/rt_gpu.c rt228_path decides by the same rule as shared() here.

usage: make_disc228.py OUT_DIR --root DISC --arena NAME=DISC ... [--iso FILE.iso --tool 3dt]"""
import argparse, hashlib, shutil, subprocess, sys
from pathlib import Path

SYSTEM = {'System', 'AppStartup', 'BannerScreen', 'Disc label', 'layout.json', 'rom_tags', 'signatures'}
ROOT_ONLY = {'LaunchMe', 'MK3SEL', 'CELBENCH', 'MK3LAD', 'LADDER', 'MK3END', 'END', 'MK3TIT', 'TITLE', 'MK3PAUSE', 'MK3VS', 'VS', 'MK3HID', 'HID'}


def shared(rel):   # rel: Path in an arena build's disc
    p = rel.parts
    if len(p) == 1: return False
    if p[0] == 'SOUND': return not p[1].startswith(('SND', 'EV', 'MUS'))
    return p[0] not in ('BKGDS', 'COLD')


def put(src, dest):
    dest.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(src, dest)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('out', type=Path); ap.add_argument('--root', type=Path, required=True)
    ap.add_argument('--arena', action='append', default=[], help='FOLDER=disc directory of that arena\'s --fightprog build')
    ap.add_argument('--iso', type=Path); ap.add_argument('--tool', type=Path)
    a = ap.parse_args()
    if a.out.exists(): raise SystemExit('%s is there already' % a.out)
    a.out.mkdir(parents=True)
    for item in a.root.iterdir():
        if item.name in SYSTEM or item.name in ROOT_ONLY:
            (shutil.copytree if item.is_dir() else shutil.copy2)(item, a.out / item.name)
    sys.path.insert(0, str(Path(__file__).resolve().parent)); import dsp260; d = a.out / 'System/Audio/dsp/decodeadpcm.dsp'; d.write_bytes(dsp260.widen(d.read_bytes()))      # v260: no voice on the cells an FZ-1 has a bad one in
    for rel in ('ATTRACT', 'SELECT', 'SOUND/SNDSEL.BIN', 'SOUND/MUSSEL.BIN', 'SOUND/EVSEL.BIN'):
        src = a.root / rel
        for f in ([src] if src.is_file() else src.rglob('*') if src.exists() else []):
            if f.is_file(): put(f, a.out / f.relative_to(a.root))
    seen = {}; first = None
    for spec in a.arena:
        name, disc = spec.split('=', 1); disc = Path(disc); mine = set()
        assert (disc / 'MK3FIG0').exists() or (disc / 'MK3FIGHT').exists(), (disc, 'not a --fightprog disc')
        for f in sorted(disc.rglob('*')):
            rel = f.relative_to(disc)
            if not f.is_file() or rel.parts[0] in SYSTEM or rel.parts[0] in ROOT_ONLY or rel.parts[0] in ('SELECT', 'ATTRACT') or rel.name in ('SNDSEL.BIN', 'MUSSEL.BIN', 'EVSEL.BIN'): continue
            if not shared(rel): put(f, a.out / name / rel); continue
            h = hashlib.sha1(f.read_bytes()).hexdigest(); mine.add(str(rel))
            if str(rel) not in seen:
                assert first is None, (name, 'has a file the other arenas lack', rel)
                put(f, a.out / 'F' / rel); seen[str(rel)] = h
            assert seen[str(rel)] == h, (name, 'differs from the other arenas', rel)
        if first is not None: assert mine == set(seen), (name, 'lacks', sorted(set(seen) - mine)[:5])
        first = first or name
    size = lambda d: sum(f.stat().st_size for f in d.rglob('*') if f.is_file())
    print('disc tree', a.out, size(a.out), 'bytes,', len(a.arena), 'arenas; shared', size(a.out / 'F'), 'bytes in', len(seen), 'files')
    if a.iso:
        subprocess.run([str(a.tool), 'pack', str(a.out), '-o', str(a.iso)], check=True)
        subprocess.run([str(a.tool), 'verify', str(a.iso)], check=True)


if __name__ == '__main__':
    main()
