#!/usr/bin/env python3
"""The whole game: the select program, every arena's fight programs, one ISO.

    python tools/build_disc.py --sdk ..\\lab\\sdk --compiler ..\\lab\\sdt --tool ..\\devkit\\3dt.exe --output ..\\build

--sdk, --compiler: as tools/build_windows.py wants them; --tool: 3dt of the 3do-devkit, which writes the ISO.
--only GRAVE PIT: just these arenas (GRAVE is always built: the rest of the disc comes from it)
--jobs N: arenas built at the same time. --keep: use what is already built in --output
--no-one-button: without the one-button finishers' switch in the menus
The logs are OUTPUT/NAME.build. The disc is OUTPUT/mk3.iso, its files OUTPUT/disc."""
import argparse, concurrent.futures, shutil, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
COMMON = '--cached --fast --fast-keys --meter small --steady-far --normalize-fades --blood-fast --combat-bank combat --far-mode shared --engine-opt space --fighters subzero-lao --release'.split()
ARENAS = {      # the folder on the disc: the arena's own options
    'GRAVE': '--stage graveyard', 'SOUL': '--stage soul --knock-through', 'BALCONY': '--stage tower --boss motaro',
    'BANK': '--stage bank --knock-through --lock-back --rubble light', 'ROOF': '--stage roof', 'SUBWAY': '--stage subway --knock-through',
    'STREET': '--stage street', 'BRIDGE': '--stage bridge', 'TEMPLE': '--stage temple', 'PIT': '--stage pit --pit4', 'BELL': '--stage bell',
    'PORTAL': '--stage portal', 'DORFEN': '--stage nowall', 'KAHN': '--stage kahn'}
PROGRAMS = {'DORFEN': '--programs noob', 'KAHN': '--programs boss --boss shaokahn'}


def disc(out, name):
    d = list((out / name).glob('objects/*/disc'))
    return d[0] if len(d) == 1 and (d[0] / 'LaunchMe').exists() else None


def build(a, name, *options):
    if a.keep and disc(a.output, name): print(name, 'kept', flush=True); return
    shutil.rmtree(a.output / name, ignore_errors=True)
    cmd = [sys.executable, str(ROOT / 'tools/build_windows.py'), *([] if a.no_one_button else ['--one-button']), '--sdk', str(a.sdk), '--compiler', str(a.compiler),
           '--assets', 'build_assets', *COMMON, *options, '--output', str(a.output / name), 'native']
    log = a.output / (name + '.build')
    with open(log, 'w') as f: r = subprocess.run(cmd, cwd=ROOT, stdout=f, stderr=subprocess.STDOUT)
    if r.returncode or not disc(a.output, name): raise SystemExit('%s did not build: see %s' % (name, log))
    print(name, 'built', flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ('--sdk', '--compiler', '--tool', '--output'): p.add_argument(o, type=lambda s: Path(s).resolve(), required=True)
    p.add_argument('--only', nargs='+', choices=list(ARENAS)); p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--keep', action='store_true'); p.add_argument('--no-one-button', action='store_true')
    a = p.parse_args(); a.output.mkdir(parents=True, exist_ok=True)
    names = [n for n in ARENAS if not a.only or n in a.only or n == 'GRAVE']
    build(a, 'select', '--stage', 'bridge', '--selprog'); launcher = str(disc(a.output, 'select') / 'LaunchMe')
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        list(ex.map(lambda n: build(a, n, *ARENAS[n].split(), *PROGRAMS.get(n, '--programs all').split(), '--fightprog', launcher), names))
    shutil.rmtree(a.output / 'disc', ignore_errors=True); iso = a.output / 'mk3.iso'; iso.unlink(missing_ok=True)
    subprocess.run([sys.executable, str(ROOT / 'tools/make_disc228.py'), str(a.output / 'disc'), '--root', str(disc(a.output, 'GRAVE')),
                    *[x for n in names for x in ('--arena', '%s=%s' % (n, disc(a.output, n)))], '--iso', str(iso), '--tool', str(a.tool)], check=True)
    subprocess.run([str(a.tool), 'verify', str(iso)], check=True)


if __name__ == '__main__': main()
