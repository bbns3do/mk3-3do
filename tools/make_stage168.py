#!/usr/bin/env python3
"""v168/v170: build a stage bank (BKGDS/ART<STG>.BIN) in the Graveyard's
native format, straight from the Win95 sources. One settings entry per
arena in STAGES; usage: make_stage168.py <bridge|soul>

(The notes below describe the Bridge; the Soul Chamber uses the same layout.)

Inputs (bridge_reference/, copied from the Win95 source):
  MULTI.TPG    the Bridge art: 3 texture pages of 256x256 8-bit indices
  MKBRIG.s     MKBRIG.ASM converted by tools/masm2arm.py (modules, headers,
               animations, floor texels)
  brgroad.raw  the floor texels (960 x 55, 8-bit indices of BRGRD_P)
  data/mkpalrgb.s for palettes

Bank layout (big-endian), the same as ARTGRAV165 without the far composite
and culling sections:
  prefix  N=3, offsets[3] -> 8-byte 'P6' page entries (page, N)
  'T6P '  ntiles nfloor dataoff; tile[ntiles] (48 bytes); floor[1] (40 bytes);
          tile pixels (packed coded 6-bit), floor texels (unpacked 6-bit rows)
          Tiles are only the animated paper/leaf images; static scenery is
          composed below.
  'G129'  count npals 56; cell[count]: plane palette x y w h (6 x u16),
          offset bpp bytes (3 x u32), rep[32]; then packed cell pixels
          Each plane's blocks are composed in the original drawing order and
          split per palette (and per 31 colours) into tight cells.
  'R135'  1 0 npals descoff paloff dataoff 0; palette colours (64 x u16 each)

Outputs: grave_assets/ARTBRIG168.BIN, rt/bridge168_bank.h, bridge168_report.json
"""
from pathlib import Path
import collections, hashlib, json, re, struct, sys
from array import array

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from _pack_grave import pack
from repack_stage62 import unpack_rows, pack6
from convert_fighters63 import palettes

# Per-arena settings.
#   planes: runtime plane (= baklst number) -> module number of <prefix><n>BMOD
#   merge:  (plane baked in, plane it goes into, fixed worldtlx of that plane) or None;
#           the baked-in plane must be static (it is drawn at screen x origin-320)
#   strips: (target plane, strip width, covering planes drawn after it)
#   tiles:  images of the stage anims drawn as ordinary objects
STAGES = {
    'bridge': dict(ref='bridge_reference', asm='MKBRIG.s', module='bridge_module', prefix='BRIDGE',
                   planes={1: 1, 2: 2, 3: 3}, npages=3, floor='brgroad.raw', floor_w=960, floor_h=55, floor_pal='BRGRD_P',
                   merge=(3, 2, 320), strips=[(2, 32, (1,))],
                   tiles=['PAPER%d' % i for i in range(1, 10)] + ['LGSHEET%d' % i for i in range(1, 10)] +
                         ['SMSHEET%d' % i for i in range(1, 10)] + ['LEAF%d' % i for i in range(1, 9)],
                   out='ARTBRIG168.BIN', tag='bridge168'),
    'soul': dict(ref='soul_reference', asm='MKSOUL.s', module='soul_module', prefix='SOUL',
                 planes={1: 1, 2: 2, 4: 3, 5: 4, 6: 5}, npages=5, floor='soflor.raw', floor_w=960, floor_h=50, floor_pal='soflor_PAL',
                 merge=None, strips=[],
                 # camera range (scroll limits, start) and each plane's scroll ratio (scroll table
                 # entry / 0x20000); planes in the module's centre list start at (xsize-320)/2
                 hidden_cull=True, world=(0, 640, 320), ratio={1: 0x1c000, 2: 0x18000, 4: 0x10000, 5: 0x0c000, 6: 0x08000},
                 tiles=['SONADO%d' % i for i in range(1, 13)] + ['SOUL_STBREAK%d' % i for i in range(1, 4)],
                 out='ARTSOUL170.BIN', tag='soul170'),
}
# v171: the Soul Chamber with its back two planes (columns, monks) locked at the
# round-start position and baked into one layer, cut into occlusion strips.
STAGES['soul_lock'] = dict(STAGES['soul'], lock=dict(into=6, planes=(6, 5), camera=320),
                           strips=[(6, 16, (4, 2, 1))], out='ARTSOUL171L.BIN', tag='soul171l')
# v172: the Balcony (tower_module, in MKSOUL.ASM): the arena above the Soul Chamber.
STAGES['tower'] = dict(ref='soul_reference', asm='MKSOUL.s', module='tower_module', prefix='BALCONY',
                       planes={1: 1, 2: 2, 3: 3, 4: 4, 5: 5}, npages=5, floor='balcflr.raw', floor_w=960, floor_h=76, floor_pal='BALCO_P',
                       merge=None, strips=[], hidden_cull=True, world=(0x10, 0x268, 320),
                       ratio={1: 0x16000, 2: 0x10000, 3: 0x0c000, 4: 0x08000, 5: 0x04000},
                       tiles=['BALFIRE%d' % i for i in range(1, 7)] + ['TOWER_SMALL%02d' % i for i in range(1, 13)] +
                             ['TOWER_MEDIUM%02d' % i for i in range(1, 13)] + ['TOWER_LARGE%02d' % i for i in range(1, 13)] +
                             ['TOWER_XPLODE%02d' % i for i in range(1, 6)] + ['SOUL_STBREAK%d' % i for i in range(1, 4)],
                       out='ARTBALC172.BIN', tag='balc172')
# v201: the character select screen (psel_module): one still plane (MKSELECTBMOD) and the
# screen's permanent images (psel_vram_list in src/mksel.c: mugshots, the box flip, the
# cursor, the spinning coin) as tiles.
# v202: the select screen's camera sits at world x 0 (psel_module word 4), not at the module's centre:
# without start=0 the off-screen cut took the 12 left-most columns the screen shows
def _psel_cover():
    # v202: the mugshots' screen places (src/mksel.h, mksel.c mug_shot_table; SCX = 0.8, SCY = 0.85, as floats);
    # the Smoke box (row 2, column 3) flips open and is left out
    import numpy as np
    scx = lambda v: int(np.float32(0.8) * np.float32(v)); scy = lambda v: int(np.float32(0.85) * np.float32(v))
    x0, y0, dx, dy = scx(0x45) + 1 - 3, scy(0x25) + 7, scx(53), scy(65)
    names = ['HDSHANG', 'HDBRIDE', 'HDJAX', 'HDKANO', 'HDLIUKANG', 'HDSONYA', 'HDSWAT', None, 'HDSUBZERO', 'HDMUSTARD',
             'HDKETCHUP', 'HDINDIAN', 'HDSHEGORO', 'HDLAO', 'HDTUSKAN']
    return [(n, x0 + dx * (i % 5), y0 + dy * (i // 5)) for i, n in enumerate(names) if n]
STAGES['psel'] = dict(start={1: -3}, bake_x=-3, bake_plane=1,   # v204: the picture 3 px right (centred grid)
    ref='psel_reference', asm='MKPSEL.s', module='psel_module', prefix='MKSELECT',
    planes={1: 1}, plane_names={1: 'MKSELECTBMOD'}, npages=5, module_palettes=True, floor=None, floor_w=8, floor_h=1, floor_pal='SEL_P1P',
    merge=None, strips=[], hidden_cull=False, world=(0, 0, 0), ratio={1: 0},
    tiles=['HDSHANG', 'HDSUBZERO', 'HDSWAT', 'HDBRIDE', 'HDJAX', 'HDLAO', 'HDSONYA', 'HDKANO', 'HDMUSTARD', 'HDLIUKANG',
           'HDSHEGORO', 'HDINDIAN', 'HDKETCHUP', 'HDTUSKAN', 'HDSHAO', 'HDMOTARO', 'HDSMOKE', 'HDQUESTION'] +
          ['BOX_%02d' % i for i in range(1, 10)] + ['SCURSOR'] + ['MKCOIN_%02d' % i for i in range(1, 10)],
    pick={'HDSHAG_P', 'HDSUBZ_P', 'HDSWAT_P', 'HDBRDE_P', 'HDJAX_P', 'HDLAO_P', 'HDSOYN_P', 'HDKANO_P', 'HDMUST_P', 'HDKANG_P', 'HDGORO_P', 'HDINDY_P', 'HDKETC_P', 'HDSAND_P', 'HDSMOK_P'},
    out='ARTPSEL201.BIN', tag='psel201')
# v200: Noob's Dorfen (nowall_module): the Balcony without its wall (list 1 skipped) and
# without its setup routine (no fires, no torches).
STAGES['nowall'] = dict(STAGES['tower'], module='nowall_module', planes={2: 2, 3: 3, 4: 4, 5: 5},
                        ratio={2: 0x10000, 3: 0x0c000, 4: 0x08000, 5: 0x04000}, tiles=[],
                        out='ARTNOWL200.BIN', tag='nowl200')
# v172: the Soul bank for the knock-through build. The uppercut rushes the camera
# up through the whole chamber, so no rows above the screen may be dropped.
STAGES['soul_knock'] = dict(STAGES['soul'], vup=400, out='ARTSOUL172K.BIN', tag='soul172k')
# v176: the Bell Tower (bell_module). Seven planes, all behind the fighters; the
# camera runs from -272 to 280 and starts at 0 (module scroll limits and start).
# The tower-fall fatality's images (floor holes, spikes) are tiles; its tower
# picture (bell2_module) is a separate bank, built as 'bell_fall'.
STAGES['bell'] = dict(ref='bell_reference', asm='MKBELL.s', module='bell_module', prefix='MKBELL',
                      planes={1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 6: 6, 7: 7}, npages=5, floor='bellflor.raw', floor_w=960, floor_h=77,
                      floor_pal='BELFLR_P', merge=None, strips=[], hidden_cull=True, world=(-272, 280, 0),
                      ratio={1: 0x28000, 2: 0x18000, 3: 0x14000, 4: 0x10000, 5: 0x0d000, 6: 0x08000, 7: 0x04000},
                      tiles=['BELLHOLE2', 'BELLHOLE1A', 'BELLHOLE1B', 'EJBSPIKE'], block_tiles=['MKTOWERBMOD'],
                      out='ARTBELL176.BIN', tag='bell176')
# v176: occlusion strips on the back wall (plane 6, behind the mid and fore
# walls) and the moon (plane 7, behind the back wall). Lossless.
# v177 options (visual changes), locked at the round-start camera and baked into one layer:
#   --lock-back: the back wall and the moon (planes 6, 7)
#   --lock-mid:  the mid wall too (planes 4, 6, 7), cut into occlusion strips behind the fore wall
# (strips on the two-plane lock were tried too: +0.03 FPS for 18 KB, dropped.)
STAGES['bell_lock'] = dict(STAGES['bell'], lock=dict(into=6, planes=(6, 7), camera=0), out='ARTBELL177L.BIN', tag='bell177l')
# v178 option (--lock-front, visual change): the fore wall, mid ropes and mid wall locked
# into one layer (keeps their depth order); the back wall and moon keep scrolling, the back
# wall cut into occlusion strips behind the locked layer.
STAGES['bell_lockfront'] = dict(STAGES['bell'], lock=dict(into=2, planes=(2, 3, 4), camera=0), strips=[(6, 32, (2,))], out='ARTBELL177F.BIN', tag='bell177f')
STAGES['bell_lock3'] = dict(STAGES['bell'], lock=dict(into=4, planes=(4, 6, 7), camera=0), strips=[(4, 32, (2,))], out='ARTBELL177L3.BIN', tag='bell177l3')
# v179: the Bank (bank_module) and the Rooftop (roof_module) share one texture level
# (LVL_CITY, ARTCITY.BIN), the floor and the knock-through pieces.
STAGES['bank'] = dict(ref='city_reference', asm='MKCITY.s', module='bank_module', prefix='BANK',
                      planes={1: 1, 2: 2}, npages=5, floor='ruuf.raw', floor_w=960, floor_h=55, floor_pal='CITYFLR_P',
                      merge=None, strips=[], hidden_cull=True, world=(0, 640, 320), ratio={1: 0x18000, 2: 0}, worldy=0x40,
                      tiles=['BANK_STBREAK%d' % i for i in range(1, 4)], out='ARTBANK179.BIN', tag='bank179')
# (v179: occlusion strips on the Bank's static skyline: +0.04 FPS for 7 KB and 10 KB less free memory; dropped)
# v179: the Bank bank for the knock-through build: the uppercut rushes the camera up
# through the ceiling, so rows up to the top of the art stay.
STAGES['roof'] = dict(ref='city_reference', asm='MKCITY.s', module='roof_module', prefix='mkcity',
                      planes={1: 1, 2: 2, 3: 3, 5: 4, 6: 5}, npages=5, floor='ruuf.raw', floor_w=960, floor_h=55, floor_pal='CITYFLR_P',
                      merge=None, strips=[], hidden_cull=True, world=(0x20, 630, 320),
                      ratio={1: 0x1d000, 2: 0x18000, 3: 0x10000, 5: 0x8000, 6: 0}, worldy=0x40,
                      tiles=['BURNING%d' % i for i in range(1, 9)] + ['CSTORM%02d' % i for i in (1, 3, 5, 7, 9, 11)] +
                            ['CITY_SMALL%02d' % i for i in range(1, 13)] + ['CITY_MEDIUM%02d' % i for i in range(1, 13)] +
                            ['CITY_LARGE%02d' % i for i in range(1, 13)] + ['CITY_XPLODE%02d' % i for i in range(1, 13)] +
                            ['BANK_STBREAK%d' % i for i in range(1, 4)],
                      out='ARTROOF179.BIN', tag='roof179')
# (v179: occlusion strips on the Rooftop's static city backdrop: 57.74 FPS, slower; dropped)
# v179 option: the far city (module plane 5, ratio 0.25) baked into the static city
# backdrop at the round-start camera (a visual change: the far city stops scrolling).
STAGES['roof_lock'] = dict(STAGES['roof'], lock=dict(into=5, planes=(5, 6), camera=320), out='ARTROOF179L.BIN', tag='roof179l')
# v182: the Subway (subway_module) and the Street (street_module) share one texture
# level (LVL_SUBWAY_STREET, ARTSBST.BIN) and one anim table (street_anims =
# bkgd_subway_anims); each has its own floor (the Street's is RLE-packed in the
# source, decoded into street.raw).
_LIGHTS = ['%s:%s' % kv for kv in (('LITE1', 'P_LITE1'), ('LITE2', 'P_LITE1'), ('LITE3', 'P_LITE3'), ('LITE4', 'P_LITE3'), ('LITE6', 'P_LITE6'),
           ('LITE7', 'P_LITE6'), ('LITE8', 'P_LITE8'), ('LITE9', 'P_LLITE'), ('LITE10', 'P_LLITE'), ('LITE11', 'P_LITE11'),
           ('DARK1', 'P_DARK1'), ('DARK2', 'P_DARK1'), ('DARK3', 'P_DARK3'), ('DARK4', 'P_DARK3'), ('DARK6', 'P_DARK6'),
           ('DARK7', 'P_DARK6'), ('DARK8', 'P_DARK8'), ('DARK9', 'P_DLITE'), ('DARK10', 'P_DLITE'), ('DARK11', 'P_DARK11'))]
# v193: the Temple (temple_module, MKTEMP.ASM). Each picture goes on the list of its
# place in the module (lists 1-5); the display lists draw back to front 4, 3, (7), 2,
# floor, 1, the fighters, 5 (the front columns), 6 (the candles). List 2 is drawn with
# worldtlx2, which the module never centres: it keeps the round-start x (320).
# Scroll ratios from temple_scroll; the camera runs from 32 to 600 and starts at 320.
STAGES['temple'] = dict(ref='temple_reference', asm='MKTEMP.s', module='temple_module', prefix='temple',
                        planes={1: 1, 2: 2, 3: 3, 4: 4, 5: 0}, npages=2, floor='tempfl.raw', floor_w=960, floor_h=63,
                        floor_pal='templfl_p', merge=None, strips=[], hidden_cull=True, world=(32, 600, 320),
                        ratio={1: 0x16000, 2: 0x14000, 3: 0x10000, 4: 0x0a000, 5: 0x28000}, start={2: 320},
                        depth=[4, 3, 2, 1, 5],
                        tiles=['SKTORCH%d' % i for i in range(1, 7)] + ['wik%d' % i for i in range(1, 5)] + ['KANDLE1'],
                        out='ARTTEMP193.BIN', tag='temp193')
# v194 option (--lock-back, visual change): the back wall (plane 4) baked into the arches
# (plane 3) at the round-start camera; the combined layer no longer scrolls.
STAGES['temple_lock'] = dict(STAGES['temple'], lock=dict(into=3, planes=(4, 3), camera=320), out='ARTTEMP194L.BIN', tag='temp194l')
# v195 option (--lock-mid, visual change): the middle layer (plane 2) too. Plane 1 cannot join:
# it is drawn after the floor, and the torches (list 7) sit between planes 3 and 2.
STAGES['temple_lock3'] = dict(STAGES['temple'], lock=dict(into=3, planes=(4, 3, 2), camera=320), out='ARTTEMP195L3.BIN', tag='temp195l3')
# v198: the Pit 3 (pit_module, MKPIT.ASM). Four planes, all behind the fighters, drawn
# back to front 4, 3, 2, 1; the floor is part of plane 1. The fighting bank holds the
# top 266 rows of plane 1 (the 43-block fighting list of the v65 data, MKPIT_fight.s);
# the shaft, the bottom and the fatality images go in a second bank (pit_fatal).
# Scroll ratios from pit_scroll (plane 4 static); the camera runs from 0 to 640, starts at 320.
STAGES['pit'] = dict(ref='pit_reference', asm='MKPIT_fight.s', module='pit_module', prefix='MKPIT',
                     planes={1: 1, 2: 2, 3: 3, 4: 4}, npages=5, floor=None, floor_w=8, floor_h=1, floor_pal='BIHD1_P',
                     merge=None, strips=[], hidden_cull=True, world=(0, 640, 320),
                     # v220: what the bridge and its wall (planes 1, 2) hide of planes 3 and 4 in a fight is cut from them
                     # as before, and kept as cells of their own whose pixels are a file read as the fall starts (they
                     # showed as a black band at the bottom of the fall); the fight draws exactly what it did
                     fall_band=dict(planes=(3, 4), ignore=(1, 2), out='ARTPITB_198.BIN'),
                     ratio={1: 0x20000, 2: 0x0c000, 3: 0x08000, 4: 0}, taller=(1, 2), tiles=[], out='ARTPIT198.BIN', tag='pit198',
                     # v198: the fatality's fall. The camera stops at worldtly 1985 (measured; module rows
                     # 2015..2255 on screen): view = the rows that can show there, with 40 rows for shakes
                     # and the stop's 22-row step; blocks below it are never seen.
                     # v198: planes 1 and 2 (the bridge and the wall behind it) leave the screen early in the
                     # fall: their pixels are a file of their own, freed there and read again for the next round
                     tail=dict(planes=(1, 2), chunk=62000, out='ARTPIT%d_198.BIN'),   # the gore is read into the first piece
                     fall=dict(asm='MKPIT.s', block_min_y=266, view=(1975, 2295), tiles=['SAW2', 'SAW4', 'SAW6', 'THRONEWALL'],
                               out='PITFALL198.BIN', chunk=10240,
                               # the mulch (src/mkfx.c ge_pit_mulch: a_arm2, a_leg, a_bone, a_pork; pit_blood_explode:
                               # bursts 1..9), from the v65 fatality file the fighting build's offsets point into
                               gore=dict(asm='data/mkpit.s', file='pit_assets/PITFATAL.BIN', out='PITGORE198.BIN',
                                         used=r'(ARM_B\d+|LEG\d+|BONE\d+|SKULL\d+|BLDXPD[1-9]_SUB)')))
# v199: the Hidden Portal (Smoke's arena). baklst3 = the sky and portal (HIDDEN2, static),
# baklst2 = the floor strip (HIDDEN1, scrolls with the fighters), baklst1 = the portal's
# lightning (an animation, tiles). No floor bitmap.
STAGES['portal'] = dict(ref='portal_reference', asm='MKPORTAL.s', module='portal_module', prefix='HIDDEN',
    planes={2: 1, 3: 2}, npages=3, floor=None, floor_w=8, floor_h=1, floor_pal='PORGRD_P',
    merge=None, strips=[], hidden_cull=True, world=(0, 640, 320),
    ratio={2: 0x20000, 3: 0}, tiles=['PORTAL%02d' % n for n in (1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 17)],
    out='ARTPORT199.BIN', tag='port199', band=64, band_min=100)   # v207: narrower bands
# v245: Shao Kahn's Pit (mockpit_module, MKMOCK.ASM): the Pit's scenery without its floor-drop, on pages of its own; no
# animations, no set-up routine. Its art asks for the Pit's palettes in the same order (mockpit_CLT = MKTHRONE_CLT).
STAGES['kahn'] = dict(ref='mock_reference', asm='MKMOCK.s', module='mockpit_module', prefix='MKPIT',
                      planes={1: 1, 2: 2, 3: 3, 4: 4}, npages=4, floor=None, floor_w=8, floor_h=1, floor_pal='BIHD1_P',
                      merge=None, strips=[], hidden_cull=True, world=(0, 640, 320),
                      ratio={1: 0x20000, 2: 0x0c000, 3: 0x08000, 4: 0}, taller=(1, 2), tiles=[], out='ARTMOCK245.BIN', tag='mock245',
                      cap15=(2, 4), band=64, band_min=100)   # as the Pit's --pit4 (wall and far background 4-bit): FZ-1 model 54.3 -> 59.0 FPS against him
# v198: the Pit fatality bank: the whole shaft (MKPIT1, 152 blocks) and the three far planes.
# v201 (visual change, build option --pit4): the far background (plane 4) and the wall behind the
# bridge (plane 2) at 15 colours per palette, so their cells are 4-bit: the fatality's fall needs the
# room once the launcher holds its memory page. Same fall and gore, under their own names.
STAGES['pit4'] = dict(STAGES['pit'], cap15=(2, 4),   # v206: bands, except the fall's cells (its file head must stay under one chunk)
                      out='ARTPIT201.BIN', tag='pit201',
                      tail=dict(STAGES['pit']['tail'], out='ARTPIT%d_201.BIN'),
                      fall_band=dict(STAGES['pit']['fall_band'], out='ARTPITB_201.BIN'),
                      fall=dict(STAGES['pit']['fall'], out='PITFALL201.BIN', pieces='PITFL%d_201.BIN',
                                cap15=True,   # v216i (visual change, the user's call): the shaft 4-bit
                                gore=dict(STAGES['pit']['fall']['gore'], out='PITGORE201.BIN')))
STAGES['pitfall'] = dict(STAGES['pit'], asm='MKPIT.s', blocks=(1,), hidden_cull=False, fall=None, out='ARTPITF198.BIN', tag='pitf198')   # a study, not shipped
# v198: only what the fall adds: the shaft below the fighting rows (module y >= 266, below the
# 43 fighting blocks) as shared block cells, and the saws and the slab as tiles.
STAGES['pitshaft'] = dict(STAGES['pitfall'], planes={1: 1}, block_min_y=266, tiles=['SAW2', 'SAW4', 'SAW6', 'THRONEWALL'],
                          ratio={1: 0x20000}, out='ARTPITS198.BIN', tag='pits198')
STAGES['subway'] = dict(ref='sbst_reference', asm='MKSBST.s', module='subway_module', prefix='SUBWAY',
                        planes={5: 1, 7: 2}, npages=5, floor='subflor.raw', floor_w=960, floor_h=84, floor_pal='subflor_PAL',
                        merge=None, strips=[], hidden_cull=True, world=(64, 880, 480), ratio={5: 0x14000, 7: 0x8000}, worldy=16,
                        tiles=['TRAINA', 'TRAINB', 'TRAINC'],   # the rails, gleams and lights are object planes (below)
                        out='ARTSUBW182.BIN', tag='subw182')
def _scx(v): import numpy as np; return int(np.float32(0.8) * np.float32(v))
def _scy(v): import numpy as np; return int(np.float32(0.85) * np.float32(v))
def _lights(kind):
    L = 'LITE' if kind == 'lit' else 'DARK'
    P = {'lit': {1: 'P_LITE1', 2: 'P_LITE1', 3: 'P_LITE3', 4: 'P_LITE3', 6: 'P_LITE6', 7: 'P_LITE6', 8: 'P_LITE8', 9: 'P_LLITE', 10: 'P_LLITE', 11: 'P_LITE11'},
         'dark': {1: 'P_DARK1', 2: 'P_DARK1', 3: 'P_DARK3', 4: 'P_DARK3', 6: 'P_DARK6', 7: 'P_DARK6', 8: 'P_DARK8', 9: 'P_DLITE', 10: 'P_DLITE', 11: 'P_DARK11'}}[kind]
    y10 = 17 + (14 if kind == 'lit' else 13) + _scy(0x29)       # LITE10 and DARK10 differ by one row in bkgdsbst.c
    t = [(1, 17+15+_scy(0x1d), 1+14+_scx(0x154), 0), (2, 17+15+_scy(0x1d), 1+14+_scx(0x1c2), 0), (4, 17+15+_scy(0x22), 1+12+_scx(0x165), 0),
         (6, 17+15+_scy(0x84), 1+16+_scx(0x155), 0), (7, 17+15+_scy(0x84), 1+12+_scx(0x1c2), 0), (9, 17+13+_scy(0x28), 1+14+_scx(0x19f), 0),
         (1, 17+15+_scy(0x1d), 14+_scx(0x53b), 1), (2, 17+15+_scy(0x1d), 13+_scx(0x4cc), 1), (3, 17+15+_scy(0x22), 14+_scx(0x594), 1),
         (6, 17+15+_scy(0x84), 12+_scx(0x53d), 1), (7, 17+15+_scy(0x84), 13+_scx(0x4cc), 1), (9, 17+13+_scy(0x28), 14+_scx(0x513), 1),
         (1, 17+15+_scy(0x1d), 730, 1), (1, 17+15+_scy(0x1d), 642, 0), (3, 17+15+_scy(0x22), 800+1, 1), (4, 17+15+_scy(0x22), 653-1, 0),
         (8, 17+15+_scy(0x84), 640, 0), (8, 17+15+_scy(0x84), 729, 1), (10, y10, 701, 0),
         (11, 17+19+_scy(0x5f), 705, 0), (11, 17+19+_scy(0x5f), 728, 1)]
    return [('%s%d' % (L, n), P[n], x, y, f) for n, y, x, f in t]
def _gleams(x, n):
    y = 16+21-7+_scy(0xac); out = []
    for i in range(n):
        out += [('RAILGLEAM', 'P_RAILGLM', x, y, 0), ('RAILGLEAM', 'P_RAILGLM', x, y+_scy(0x15)+2, 0)]; x += _scx(0xe0)*2
    return out
_SUBWAY_OBJECTS = {1: _gleams(8+_scx(0x180), 3), 2: _gleams(8+_scx(0x260), 2),
                   3: [('BKRAIL', 'RAIL_P', 480, 16+22-8+_scy(0xac), 0), ('BKRAIL', 'RAIL_P', 480+161, 16+22-8+_scy(0xac), 0),
                       ('FRTRAIL', 'RAIL_P', 480, 16+23-8+_scy(0xc1), 0), ('FRTRAIL', 'RAIL_P', 480+161, 16+23-8+_scy(0xc1), 0)],
                   4: _lights('lit'), 6: _lights('dark')}
STAGES['street'] = dict(ref='sbst_reference', asm='MKSBST.s', module='street_module', prefix='street',
                        planes={1: 1, 2: 2, 3: 3, 5: 4}, npages=5, floor='street.raw', floor_w=960, floor_h=55, floor_pal='street_PAL',
                        merge=None, strips=[], hidden_cull=True, world=(0, 694, 320), ratio={1: 0x1a000, 2: 0x14000, 3: 0x10000, 5: 0}, worldy=0,
                        tiles=['STORM%02d' % i for i in (1, 3, 5, 7, 9, 11)] + ['PAPER%d_STRT' % i for i in range(1, 10)] +
                              ['LGSHEET%d_STRT' % i for i in range(1, 10)] + ['SMSHEET%d_STRT' % i for i in range(1, 10)] +
                              ['LEAF%d_STRT' % i for i in range(1, 9)],
                        out='ARTSTRT182.BIN', tag='strt182')
# The knock-through builds: the ceiling pieces (STBREAK, Subway images) fall onto the
# Street with the rubble from the hole (light rubble: small and medium rocks, the
# crumble; the large rocks are not thrown). Alone, neither arena shows them.
# v182: occlusion strips on the Street's static tower (plane 5) behind the buildings (lossless; +1.4 FPS)
STAGES['street']['strips'] = [(5, 32, (3, 2))]
STAGES['street'].update(band=64, band_min=100)   # v207: narrower bands (the Street has memory to spare; the knock-through bank keeps its own)
# v182: the Subway's never-moving scenery objects composed into planes (lossless; 49.6 -> 57.5 FPS)
STAGES['subway']['object_planes'] = _SUBWAY_OBJECTS
# (v182: strips on the Subway's back wall behind the front plane: nothing to crop; dropped)
STAGES['subway_knock'] = dict(STAGES['subway'], vup=160, tiles=STAGES['subway']['tiles'] + ['STBREAK%d' % i for i in range(1, 4)],
                              out='ARTSUBW182K.BIN', tag='subw182k', band=192, band_min=256)   # v206: wider bands (memory: the Subway is the tightest arena)
STAGES['street_knock'] = dict(STAGES['street'], tiles=STAGES['street']['tiles'] + ['SMALL%02d' % i for i in range(1, 9)] +
                              ['MEDIUM%02d' % i for i in range(1, 11)] + ['XPLODE%02d' % i for i in range(1, 13)] +
                              ['STBREAK%d' % i for i in range(1, 4)], out='ARTSTRT182K.BIN', tag='strt182k',
                              band=192, band_min=256)   # v206: shares the Subway's memory
STAGES['bank_knock'] = dict(STAGES['bank'], vup=96, out='ARTBANK179K.BIN', tag='bank179k', band=96, band_min=150)   # v207: narrower bands (memory allows 96, not 64)
# v207 (visual change, the user's call: "whatever arenas need more memory should get 4-bit
# treatment"): in the arenas short of memory, layers from the farthest in keep 15 colours per
# palette (4-bit cells) until the arena reaches about 30 KB free in a forced finisher, and the
# memory left over pays for narrower bands. Set after every derived stage, so only these change.
STAGES['soul_knock'].update(cap15=(6, 5, 4, 3, 2, 1), band=48, band_min=80)  # v208 (speed, the user's call): all layers; 48 px bands (the FZ-1 pays for every row)
STAGES['soul_knock'].update(floor4=True)                                   # v216 (the user's call): 4-bit floor
STAGES['tower'].update(floor4=True)                                        # v216e: the Soul knock-through program draws this floor too (one floor depth per program)
STAGES['tower'].update(cap15=(5, 4, 3, 2, 1), band=64, band_min=100)       # all 5: its bulk is the nearest (shares Soul's slot)
STAGES['bell'].update(cap15=(7, 6, 5, 4), band=48, band_min=80)
STAGES['bell'].update(cap15=(7, 6, 5, 4, 3, 2, 1), floor4=True, block_tiles15=True)   # v216i (the user's call): every plane, the floor and the tower picture 4-bit            # 4 far layers
STAGES['bank_knock'].update(cap15=(2, 1), band=64, band_min=100)           # both layers (far alone leaves about 27 KB)
STAGES['subway_knock'].update(floor4=True, cap15=(7, 5))                   # 4-bit floor; v208 (speed): back wall (7) and main layer (5)
STAGES['street_knock'].update(floor4=True)                                 # one program draws both floors
STAGES['street_knock'].update(cap15=(4, 3), band=64, band_min=100)   # v216e: as the standalone Street (v208's 4-bit far layers had missed this copy; 6-bit plane 3 and 192 px bands cost the FZ-1 about 11 FPS)
STAGES['roof_lock'].update(band=64, band_min=100)                         # v208: lossless, narrower bands (the Rooftop and the Bank's second half)
STAGES['bridge'].update(cap15=(3, 2), band=64, band_min=100)              # v208 (speed): the two far layers
STAGES['street'].update(cap15=(4, 3))                                      # v208 (speed): the far layers (4 has 15 colours already)
STAGES['temple_lock'].update(cap15=(3,))
STAGES['temple_lock'].update(cap15=(3, 1, 2, 5), floor4=True)                # v216i (the user's call): every plane and the floor 4-bit                                   # the locked back wall (64-wide bands left 25 KB)
CFG = STAGES[sys.argv[1] if len(sys.argv) > 1 else 'bridge']
import os
BAND = int(os.environ.get('MK3_BAND', '128'))
BAND_MIN = int(os.environ.get('MK3_BAND_MIN', '200'))   # only cells wider than this are cut (v206 sweep: 128 px bands of cells over 200 px matched 64 px bands on the Bridge with far fewer cells)
MIXED = int(os.environ.get('MK3_MIXED', '0'))
_NOBAND = [False]   # v206: set while the Pit's fall cells are built (its file head must stay under one chunk)
TILEH = int(os.environ.get('MK3_TILEH', '0'))
if os.environ.get('MK3_BAND_FORCE'):   # experiments: the environment's band settings win over the stage's own
    CFG = dict(CFG, band=BAND, band_min=BAND_MIN)
if os.environ.get('MK3_CAP15') is not None:   # v207 option (visual change): these bank planes keep 15 colours per palette (4-bit cells)
    CFG = dict(CFG, cap15=tuple(int(v) for v in os.environ['MK3_CAP15'].split(',') if v))   # v206: also cut bands into row chunks this tall (0: no)   # v206: every plane as mixed-palette cells in bands this wide (RT193_MIXED)   # only cells wider than this are cut
# v206: each cell is cut into vertical bands this wide, each trimmed to its own pixels. A real 3DO's
# cel engine walks every source pixel of a cel, on screen or not (CELBENCH on an FZ-1: an off-screen
# 64x64 cel costs 175 us), so wide cells cost their whole width every frame; bands off the screen are
# skipped by the runtime's box test. MK3_BAND=0 builds the pre-v206 whole cells (bit-identical banks).
REF = ROOT / CFG['ref']
FLOOR_W, FLOOR_H = CFG['floor_w'], CFG['floor_h']
MERGE = CFG['merge']
STRIPS = CFG['strips']
PLANES = CFG['planes']
# v201: a module plane's label; a module whose plane has no number names it in plane_names
def BMOD(n): return CFG.get('plane_names', {}).get(n, '%s%dBMOD' % (CFG['prefix'], n))
CULL_MARGIN = 8   # columns kept beyond the computed reach, for fixed-point drift
HC_MARGIN_X, HC_MARGIN_Y = 3, 2
# The camera rises up to SCY(0x10) = 13 px above the ceiling when a fighter goes
# high (src/mkbkgd.c, scroll up); every plane moves with it. Rows that far above
# the screen top can show, so crops keep VUP rows above it.
VUP = CFG.get('vup', 16)
# v179: the camera's resting world y (the module's initial world y); plane origins are
# world rows, the screen shows rows WY0-VUP .. WY0+239.
WY0 = CFG.get('worldy', 0)

def labels_of(path):
    lab = {}; cur = []; fresh = False
    for line in path.read_text().splitlines():
        if not line.strip(): continue
        if not line[0].isspace():
            if 'EQU' in line: continue
            if not fresh: cur = []
            name = line.strip(); cur.append(name); lab.setdefault(name, []); fresh = True; continue
        t = line.split(None, 1)
        if len(t) > 1 and t[0] in ('DCDU', 'DCWU', 'DCB', 'DCD', 'DCW'):
            fresh = False
            for name in cur: lab[name].extend(v.strip() for v in t[1].split(','))
    return lab

def num(e):
    e = e.replace(' ', '')
    return int(eval(e, {'__builtins__': {}}))

def s16(v): return ((v + 0x8000) & 0xffff) - 0x8000   # v182: also an expression that is already negative (14 - 0x10)

def tpg_pages(path):
    s = path.read_text(errors='replace'); pages = {}
    parts = re.split(r'\n(\w+):', s)
    for i in range(1, len(parts), 2):
        m = re.search(r'_(\d+)$', parts[i])
        if not m: continue
        vals = [int(v[:-1], 16) for v in re.findall(r'\b[0-9A-Fa-f]{2,3}H\b', parts[i + 1])]
        if len(vals) == 65540: vals = vals[4:]          # v193: the Temple's pages carry a 4-byte header (04 00 01 00)
        if len(vals) == 65536: pages[int(m.group(1))] = vals
    return [pages[k] for k in sorted(pages)]

def rgb(c):
    v = ((c & 31) << 10) | (c & 0x3e0) | ((c >> 10) & 31)
    return (v or 1) if c else 0

def reduce31(counts, pal):
    """Keep the 31 most used indices; others map to the nearest kept colour."""
    order = sorted((i for i in counts if i), key=lambda i: (-counts[i], i))[:31]
    def c5(v): return (v & 31, (v >> 5) & 31, (v >> 10) & 31)
    mp = {}
    for i in counts:
        if not i: continue
        if i in order: mp[i] = order.index(i) + 1
        else: mp[i] = 1 + min(range(len(order)), key=lambda k: sum((a - b) ** 2 for a, b in zip(c5(pal[i]), c5(pal[order[k]]))))
    return [0] + order + [0] * (31 - len(order)), mp

def build_cells_mixed(cells, plane, canvas, cw, ch, strip):
    """v193: cells that mix palettes (RT193_MIXED), one set per vertical band of
    `strip` columns: the band's colours (palette, index) are grouped 31 at a
    time in order of where they start, so each cell's box covers only the part
    of the plane that uses them. The cell's 32 codes (palette << 6 | index,
    0xffff unused; code 0 = mask of the palettes it uses) go just before its
    pixels; its rep is 0..n so the runtime sees which entries are used."""
    assert len(set((v - 1) // 64 for row in canvas for v in row if v)) <= 16 or True
    for sx in range(0, cw, strip):
        bb = {}
        for yy, row in enumerate(canvas):
            for xx in range(sx, min(cw, sx + strip)):
                v = row[xx]
                if not v: continue
                b = bb.setdefault(v, [xx, xx, yy, yy])
                if xx < b[0]: b[0] = xx
                if xx > b[1]: b[1] = xx
                if yy > b[3]: b[3] = yy
        order = sorted(bb, key=lambda v: (bb[v][0], bb[v][2], v))
        for first in range(0, len(order), 31):
            grp = order[first:first + 31]; mp = {v: j + 1 for j, v in enumerate(grp)}
            x0 = min(bb[v][0] for v in grp); x1 = max(bb[v][1] for v in grp) + 1
            y0 = min(bb[v][2] for v in grp); y1 = max(bb[v][3] for v in grp) + 1
            rows = [[mp.get(v, 0) for v in row[x0:x1]] for row in canvas[y0:y1]]
            bpp = 4 if len(grp) <= 15 else 6
            blob = pack(rows, bpp)
            dec, used = unpack_rows(blob, 0, x1 - x0, y1 - y0, bpp); assert dec == rows and used == len(blob)
            mask = 0
            for v in grp: mask |= 1 << ((v - 1) // 64)
            assert mask < 1 << 16
            codes = [mask] + [((v - 1) // 64) << 6 | ((v - 1) & 63) for v in grp] + [0xffff] * (31 - len(grp))
            cells.append(dict(plane=plane, palette=0x8000, x=x0, y=y0, w=x1 - x0, h=y1 - y0, bpp=bpp,
                              rep=list(range(len(grp) + 1)) + [0] * (31 - len(grp)), pixels=blob, codes=codes))
    # the plane rebuilt from its mixed cells must be the canvas (palette/index identity)
    check = [array('H', [0]) * cw for _ in range(ch)]
    for c in cells:
        if c['plane'] != plane or 'codes' not in c: continue
        rows, _ = unpack_rows(c['pixels'], 0, c['w'], c['h'], c['bpp'])
        for yy, row in enumerate(rows):
            for xx, v in enumerate(row):
                if v:
                    assert not check[c['y'] + yy][c['x'] + xx]
                    check[c['y'] + yy][c['x'] + xx] = 1 + c['codes'][v]
    assert check == canvas, 'plane %d does not round-trip (mixed)' % plane


def build_block_cells(cells, plane, entries, pages, pals, palette_names, keep, canvas):
    """v198: a tall plane made of repeated blocks (the Pit shaft): one set of cells per
    block, in composing order, so a block image placed many times is stored once
    (the writer shares identical pixels). Blocks wholly outside the columns the
    camera can reach are dropped. The plane rebuilt from its cells must be the canvas."""
    start = len(cells); ch = len(canvas); cw = len(canvas[0])
    for x, y, z, flags, key, pal, i in entries:
        pg, u, vv, w, h = key; pi = palette_names.index(pal); page = pages[pg]
        if keep and (x + w <= keep[0] or x >= keep[1]): continue      # whole blocks only: a part would not be shared
        if y < CFG.get('block_min_y', -1 << 30): continue              # v198: the shaft file leaves the fighting blocks to the stage bank
        blk = [array('H', [0]) * w for _ in range(h)]                   # unflipped; a mirrored block is drawn flipped
        for yy in range(h):
            dy = h - 1 - yy if flags & 32 else yy
            for xx in range(w):
                ix = page[(vv + yy) * 256 + u + xx]
                if not ix or ix >= len(pals[pal]) or not pals[pal][ix]: continue
                blk[dy][xx] = 1 + pi * 64 + ix
        if not any(v for row in blk for v in row): continue
        k = len(cells); build_cells(cells, plane, blk, w, h)
        for c in cells[k:]:
            if flags & 16: c['x'] = w - (c['x'] + c['w']); c['flip'] = 1
            c['x'] += x; c['y'] += y
    # composing check: later cells cover earlier ones, as the runtime draws them
    check = [array('H', [0]) * cw for _ in range(ch)]
    for c in cells[start:]:
        rows, _ = unpack_rows(c['pixels'], 0, c['w'], c['h'], c['bpp'])
        for yy, row in enumerate(rows):
            for xx, v in enumerate(row):
                if v: check[c['y'] + yy][c['x'] + (c['w'] - 1 - xx if c.get('flip') else xx)] = 1 + c['palette'] * 64 + c['rep'][v]
    if 'block_min_y' in CFG:
        canvas = [array('H', [0]) * cw for _ in range(ch)]
        for x, y, z, flags, key, pal, i in entries:
            if y < CFG['block_min_y'] or (keep and (x + key[3] <= keep[0] or x >= keep[1])): continue
            pg, u, vv, w, h = key; pi = palette_names.index(pal); page = pages[pg]
            for yy in range(h):
                for xx in range(w):
                    ix = page[(vv + yy) * 256 + u + xx]
                    if ix and ix < len(pals[pal]) and pals[pal][ix]: canvas[y + (h - 1 - yy if flags & 32 else yy)][x + (w - 1 - xx if flags & 16 else xx)] = 1 + pi * 64 + ix
        keep = None
    if keep:   # the canvas lost the columns outside the camera's reach; whole blocks keep theirs
        for row in check:
            for xx in range(cw):
                if not keep[0] <= xx < keep[1]: row[xx] = 0
    assert [list(r) for r in check] == [list(r) for r in canvas], 'plane %d blocks do not rebuild the canvas' % plane


_PALS = {}; _PNAMES = []; CAP15_LOG = []
def rgb_dist(pal, a, b): return sum((((pal[a] >> k) & 31) - ((pal[b] >> k) & 31)) ** 2 for k in (0, 5, 10)) ** 0.5
def reduce15(counts, pal):
    """v201: the 15 colours of a palette that best stand for all of its pixels (weighted
    k-medoids on 5-bit RGB, starting from the most used); every other colour maps to its
    nearest kept one. Kept colours are palette entries, so fades still work on them."""
    cs = sorted((c for c in counts if c), key=lambda c: (-counts[c], c))
    c5 = lambda v: (v & 31, (v >> 5) & 31, (v >> 10) & 31)
    d = {(a, b): sum((x - y) ** 2 for x, y in zip(c5(pal[a]), c5(pal[b]))) ** 0.5 for a in cs for b in cs}
    cost = lambda k: sum(counts[c] * min(d[c, m] for m in k) for c in cs)
    keep = cs[:15]; best = cost(keep); better = True
    while better:
        better = False
        for i in range(15):
            for c in cs:
                if c in keep: continue
                t = keep[:i] + [c] + keep[i + 1:]; v = cost(t)
                if v < best - 1e-9: keep, best, better = t, v, True
    near = {c: min(keep, key=lambda m: (d[c, m], m)) for c in cs}
    return keep, near

def build_cells(cells, plane, canvas, cw, ch):
        start = len(cells)
        present = sorted(set((val - 1) // 64 for row in canvas for val in row if val))
        for pi in present:
            counts = collections.Counter((val - 1) & 63 for row in canvas for val in row if val and (val - 1) // 64 == pi)
            colors = sorted(counts, key=lambda c: (-counts[c], c))
            if plane in CFG.get('cap15', ()) and len(colors) > 15:
                # v201 (visual change, --pit4): this plane's palette keeps 15 of its colours, so its cells are 4-bit
                keepc, near = reduce15(counts, _PALS[_PNAMES[pi]])
                canvas = [array('H', [(1 + pi * 64 + near[(v - 1) & 63]) if v and (v - 1) // 64 == pi else v for v in row]) for row in canvas]
                CAP15_LOG.append(dict(plane=plane, palette=_PNAMES[pi], colors=len(colors), pixels=sum(counts.values()),
                                      changed=sum(counts[c] for c in colors if near[c] != c),
                                      mean_shift=round(sum(counts[c] * rgb_dist(_PALS[_PNAMES[pi]], c, near[c]) for c in colors) / max(1, sum(counts[c] for c in colors if near[c] != c)), 2),
                                      max_shift=round(max(rgb_dist(_PALS[_PNAMES[pi]], c, near[c]) for c in colors), 2)))
                colors = sorted(keepc, key=lambda c: (-counts[c], c))
            for first in range(0, len(colors), 31):
                chosen = colors[first:first + 31]; mp = {c: j + 1 for j, c in enumerate(chosen)}
                pts = [(xx, yy) for yy, row in enumerate(canvas) for xx, val in enumerate(row)
                       if val and (val - 1) // 64 == pi and ((val - 1) & 63) in mp]
                X0 = min(p[0] for p in pts); X1 = max(p[0] for p in pts) + 1
                band = CFG.get('band', BAND) if X1 - X0 > CFG.get('band_min', BAND_MIN) else 0
                band = band if band and not _NOBAND[0] else (X1 - X0)
                th = CFG.get('tileh', TILEH)
                Y0 = min(p[1] for p in pts); Y1 = max(p[1] for p in pts) + 1
                for bx, by in [(bx, by) for bx in range(X0, X1, band) for by in (range(Y0, Y1, th) if th else [Y0])]:   # v206: vertical bands (and row chunks), each trimmed to its own pixels
                    bp = [p for p in pts if bx <= p[0] < bx + band and (not th or by <= p[1] < by + th)]
                    if not bp: continue
                    x0 = min(p[0] for p in bp); x1 = max(p[0] for p in bp) + 1; y0 = min(p[1] for p in bp); y1 = max(p[1] for p in bp) + 1
                    rows = [[mp.get((val - 1) & 63, 0) if val and (val - 1) // 64 == pi else 0 for val in row[x0:x1]] for row in canvas[y0:y1]]
                    bpp = 4 if len(chosen) <= 15 else 6
                    blob = pack(rows, bpp)
                    dec, used = unpack_rows(blob, 0, x1 - x0, y1 - y0, bpp); assert dec == rows and used == len(blob)
                    cells.append(dict(plane=plane, palette=pi, x=x0, y=y0, w=x1 - x0, h=y1 - y0, bpp=bpp,
                                      rep=[0] + chosen + [0] * (31 - len(chosen)), pixels=blob))
        # reconstruct the plane from its cells: palette/index identity
        check = [array('H', [0]) * cw for _ in range(ch)]
        for c in cells[start:]:
            rows, _ = unpack_rows(c['pixels'], 0, c['w'], c['h'], c['bpp'])
            for yy, row in enumerate(rows):
                for xx, s in enumerate(row):
                    if s:
                        assert not check[c['y'] + yy][c['x'] + xx]
                        check[c['y'] + yy][c['x'] + xx] = 1 + c['palette'] * 64 + c['rep'][s]
        assert check == canvas, 'plane %d does not round-trip' % plane


def plane_x(p, wx, origins, sizes):
    """Screen x of plane p's canvas for camera position wx (a locked plane does not move)."""
    lk = CFG.get('lock')
    start = CFG.get('start', {}).get(p, (sizes[p][0] - 320) // 2)   # v193: a list the module never centres keeps the round-start world x
    if lk and p == lk['into']:
        return origins[p][0] - lock_worldx(sizes)
    lo, hi, w0 = CFG['world']
    return origins[p][0] - int(start + CFG['ratio'][p] / 0x20000 * (wx - w0))


def lock_worldx(sizes):
    lk = CFG['lock']; p = lk['into']; lo, hi, w0 = CFG['world']
    return int((sizes[p][0] - 320) // 2 + CFG['ratio'][p] / 0x20000 * (lk['camera'] - w0))


def lock_planes(canvases, sizes, origins, report):
    """v171: bake the locked planes (back to front) into the 'into' plane, at their
    positions for the lock camera, keeping only the screen window."""
    lk = CFG['lock']; dst = lk['into']; cam = lk['camera']
    x_dst = plane_x(dst, cam, origins, sizes)
    # canvas rows are world rows (origin y); the runtime places the 'into' plane at the
    # module's origin, so it must be the top-most of the locked planes.
    assert all(origins[p][1] >= origins[dst][1] for p in lk['planes']), 'lock into the top-most plane'
    y_dst = origins[dst][1]
    H = len(canvases[dst]); W = len(canvases[dst][0])
    for p in lk['planes']:
        H = max(H, origins[p][1] - y_dst + len(canvases[p]))
    m = [array('H', [0]) * W for _ in range(H)]
    for p in sorted(lk['planes'], reverse=True):          # back to front
        xp = origins[p][0] - int((sizes[p][0] - 320) // 2 + CFG['ratio'][p] / 0x20000 * (cam - CFG['world'][2]))
        dx = xp - x_dst; dy = origins[p][1] - y_dst
        for yy, row in enumerate(canvases[p]):
            for xx, val in enumerate(row):
                if val and 0 <= xx + dx < W and 0 <= yy + dy < H: m[yy + dy][xx + dx] = val
    for yy in range(H):
        for xx in range(W):
            if not (0 <= x_dst + xx < 320 and -VUP <= y_dst - WY0 + yy < 240): m[yy][xx] = 0
    for p in lk['planes']:
        if p != dst: canvases[p] = [array('H', [0])]; sizes[p] = (sizes[p][0], 1, 1)
    canvases[dst] = m; sizes[dst] = (sizes[dst][0], W, H)
    report['lock'] = dict(into=dst, planes=list(lk['planes']), worldx=lock_worldx(sizes), opaque=sum(1 for r in m for v in r if v))


def hidden_cull(canvases, sizes, origins, report, ignore=()):
    """v170: drop pixels that nearer scenery planes cover at every camera
    position (planes draw back to front: higher number first). All planes
    share worldy, so screen shake moves them together. A pixel is kept if any
    horizontal neighbour can show, for a one-column margin on scroll rounding."""
    import numpy as np
    lo, hi, w0 = CFG['world']
    def X(p, wx): return plane_x(p, wx, origins, sizes)
    masks = {p: np.array([[1 if v else 0 for v in row] for row in canvases[p]], bool) for p in canvases if p in PLANES}
    SH = 240 + VUP     # screen rows -VUP..239, shifted down by VUP
    def screen(p, wx):
        s = np.zeros((SH, 320), bool); m = masks[p]; x0 = X(p, wx); y0 = origins[p][1] - WY0 + VUP
        ys0, ys1 = max(0, y0), min(SH, y0 + m.shape[0]); xs0, xs1 = max(0, x0), min(320, x0 + m.shape[1])
        if ys1 > ys0 and xs1 > xs0: s[ys0:ys1, xs0:xs1] = m[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0]
        return s
    order = sorted((p for p in canvases if p in PLANES), reverse=True)   # v182: not the object planes
    if CFG.get('depth'): order = [p for p in CFG['depth'] if p in order]   # v193: drawing order when list numbers are not depth order
    for T in order[:-1]:
        nearer = [Q for Q in order[order.index(T) + 1:] if Q not in ignore]; m = masks[T]; shown = np.zeros_like(m)   # v220 ignore: planes that do not stay in front (the Pit's fall)
        for wx in range(lo, hi + 1):
            cov = np.zeros((SH, 320), bool)
            for Q in nearer: cov |= screen(Q, wx)
            x0 = X(T, wx); y0 = origins[T][1] - WY0 + VUP
            ys0, ys1 = max(0, y0), min(SH, y0 + m.shape[0]); xs0, xs1 = max(0, x0), min(320, x0 + m.shape[1])
            if ys1 > ys0 and xs1 > xs0:
                shown[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] |= ~cov[ys0:ys1, xs0:xs1]
        keep = shown.copy()
        for d in range(1, HC_MARGIN_X + 1): keep[:, d:] |= shown[:, :-d]; keep[:, :-d] |= shown[:, d:]
        k2 = keep.copy()
        for d in range(1, HC_MARGIN_Y + 1): keep[d:, :] |= k2[:-d, :]; keep[:-d, :] |= k2[d:, :]
        cut = m & ~keep
        for yy, xx in zip(*np.nonzero(cut)): canvases[T][yy][xx] = 0
        masks[T] = m & keep
        report.setdefault('hidden_cull', []).append(dict(plane=int(T), px_cut=int(cut.sum())))


def other_canvas(ref, asm, bmod, palette_names):
    import numpy as np
    lab = labels_of(ROOT / ref / asm); pages = tpg_pages(ROOT / ref / 'MULTI.TPG'); v = lab[bmod]; blocks = lab[v[3]]; headers = lab[v[4]]; clut = labels_of(ROOT / 'data/mkpalrgb.s')[v[5]]
    E = [tuple(num(t) for t in blocks[i * 5:i * 5 + 5]) for i in range(num(v[2]))]; O = np.zeros((1024, 2048), np.int64)
    for i in sorted(range(len(E)), key=lambda i: (E[i][2], E[i][1], -i)):
        x, y, z, flags, hi = E[i]; pg, u, vv, w, h = (num(t) for t in headers[hi * 5:hi * 5 + 5]); pal = clut[(flags >> 8) & 255]; pi = palette_names.index(pal) if pal in palette_names else 1000
        c = np.array([list(pages[pg][(vv + r) * 256 + u:(vv + r) * 256 + u + w]) for r in range(h)], np.int64)
        if flags & 16: c = c[:, ::-1]
        if flags & 32: c = c[::-1]
        p = _PALS[pal]; ok = np.array([bool(k and k < len(p) and p[k]) for k in range(256)])[c]
        O[y:y + h, x:x + w][ok] = (1 + pi * 64 + c)[ok]
    return O


def taller(plane, canvas, oy, palette_names):
    """v271 (visual change, the user's call): the Pit's pictures stop below the top of the screen, in the source too: the stone
    necks behind (plane 2) at row 15, the wall at the right end (plane 1) at row 9 (in Shao Kahn's at row -11), and the temple at the left end two columns from the
    side. They go on, in the game's own pixels, to the rows a shake can show (VUP above the top). -> the canvas, the rows put above it"""
    import numpy as np
    A = np.array([list(r) for r in canvas], np.int64); top = WY0 - VUP - oy; pad = max(0, -top); W = A.shape[1]
    if pad: A = np.vstack([np.zeros((pad, W), np.int64), A]); top = 0
    if plane == 2:                                     # two pillars, one the other's mirror; a ring of the neck every 13 rows, leaning 2 columns
        for x0, x1, lean in ((0, W // 2, 4), (W // 2, W, -4)):
            B = A[:, x0:x1]; T = int(np.nonzero(B.any(1))[0][0]); assert T - top == 31, (T, top)
            for j in range(T - top):
                src = B[T + 25 - j % 26]; s = lean * (j // 26 + 1); r = np.zeros_like(src)
                if s > 0: r[s:] = src[:-s]
                else: r[:s] = src[-s:]
                o = np.nonzero(src)[0]; out = np.arange(len(src)) < o[0] + s if s > 0 else np.arange(len(src)) > o[-1] + s
                B[T - 1 - j] = np.where(out, src, r)
    else:
        x0 = W // 2 + 200; B = A[:, x0:]; T = int(np.nonzero(B.any(1))[0][0])
        if T == 39:                                    # Shao Kahn's Pit has the wall's upper end, 20 rows of it
            M = other_canvas('mock_reference', 'MKMOCK.s', 'MKPIT1BMOD', palette_names); assert (M[39:100, x0:W] == B[39:100]).mean() > .99, (M[39:100, x0:W] == B[39:100]).mean()
            B[:39] = M[:39, x0:W]; T = int(np.nonzero(B.any(1))[0][0])
        assert 0 < T - top <= 5, (T, top)
        for j in range(T - top): B[T - 1 - j] = B[T + j]
        c = int(np.nonzero(A[:, :W // 2].any(0))[0][0]); A[:, c - 4:c] = A[:, c:c + 4][:, ::-1]
    return [array('H', [int(v) for v in r]) for r in A], pad


def main():
    lab = labels_of(REF / CFG['asm'])
    pals = palettes(ROOT / 'data/mkpalrgb.s')
    ptab = labels_of(ROOT / 'data/mkpalrgb.s')
    if CFG.get('module_palettes'):   # v201: a module that carries its own palettes (the select screen's selpal.mas)
        pals.update(palettes(REF / CFG['asm'])); ptab.update(labels_of(REF / CFG['asm']))
    pages = tpg_pages(REF / 'MULTI.TPG'); assert len(pages) == CFG['npages'], len(pages)
    module = lab[CFG['module']]
    # planes with their world origins (signed DW pairs after each module)
    origins = {}
    for p, n in PLANES.items():
        i = module.index(BMOD(n)); origins[p] = (s16(num(module[i + 1])), s16(num(module[i + 2])))
    report = dict(planes=[], cells=[], tiles=[])
    palette_names = []; cells = []; canvases = {}; sizes = {}; block_lists = {}; keeps = {}
    global _PNAMES; _PALS.update(pals); _PNAMES = palette_names
    for plane in sorted(PLANES):
        v = lab[BMOD(PLANES[plane])]
        mw, mh, count = num(v[0]), num(v[1]), num(v[2]); blocks = lab[v[3]]; headers = lab[v[4]]; clut = ptab[v[5]]
        entries = []
        for i in range(count):
            x, y, z, flags, hi = (num(t) for t in blocks[i * 5:i * 5 + 5])
            key = tuple(num(t) for t in headers[hi * 5:hi * 5 + 5])
            pal = clut[(flags >> 8) & 255]
            if pal not in palette_names: palette_names.append(pal)
            assert pals[pal][0] == 0 and len(pals[pal]) <= 64, pal
            entries.append((x, y, z, flags, key, pal, i))
        cw = max(x + k[3] for x, y, z, f, k, p, i in entries); ch = max(y + k[4] for x, y, z, f, k, p, i in entries)
        canvas = [array('H', [0]) * cw for _ in range(ch)]
        # same order as the Graveyard composer: OBJECT insertion is descending z/y, newest first
        block_lists[plane] = sorted(entries, key=lambda e: (e[2], e[1], -e[6]))
        for x, y, z, flags, key, pal, i in sorted(entries, key=lambda e: (e[2], e[1], -e[6])):
            pg, u, vv, w, h = key; pi = palette_names.index(pal); page = pages[pg]
            for yy in range(h):
                dy = y + (h - 1 - yy if flags & 32 else yy)
                for xx in range(w):
                    ix = page[(vv + yy) * 256 + u + xx]
                    if not ix or ix >= len(pals[pal]) or not pals[pal][ix]: continue
                    dx = x + (w - 1 - xx if flags & 16 else xx)
                    canvas[dy][dx] = 1 + pi * 64 + ix
        if plane in CFG.get('taller', ()):
            canvas, pad = taller(plane, canvas, origins[plane][1], palette_names); ch += pad; origins[plane] = (origins[plane][0], origins[plane][1] - pad)
            block_lists[plane] = [(x, y + pad, *q) for x, y, *q in block_lists[plane]]
        if 'world' in CFG:
            # drop columns that can never reach the screen over the camera's whole range
            lo, hi, w0 = CFG['world']; r = CFG['ratio'][plane] / 0x20000; start = CFG.get('start', {}).get(plane, (mw - 320) // 2)
            reach = [int(start + r * (wx - w0)) for wx in (lo, hi)]
            c0 = min(reach) - origins[plane][0] - CULL_MARGIN; c1 = max(reach) - origins[plane][0] + 320 + CULL_MARGIN
            cut = sum(1 for row in canvas for xx, val in enumerate(row) if val and not c0 <= xx < c1)
            for row in canvas:
                for xx in range(cw):
                    if not c0 <= xx < c1: row[xx] = 0
            report.setdefault('offscreen', []).append(dict(plane=plane, keep=(c0, c1), canvas=cw, px_cut=cut)); keeps[plane] = (c0, c1)
        for nm, sx, sy in CFG.get('cover', {}).get(plane, ()):
            # v202: pixels always under an opaque object image (the select screen's mugshots, drawn
            # over the picture) are never seen: the cel engine would only draw them to cover them
            v = lab[nm]; tpg = lab[v[0].split('-')[0].strip()]
            w, h, ox, oy = (s16(num(t)) for t in v[1:5]); pg, u, vv = (num(t) for t in tpg[:3]); ipal = pals[v[5].strip()]
            cut = 0
            for yy in range(h):
                for xx in range(w):
                    ix = pages[pg][(vv + yy) * 256 + u + xx]
                    if not ix or ix >= len(ipal) or not ipal[ix]: continue
                    cx = sx - ox + xx - origins[plane][0]; cy = sy - oy + yy - origins[plane][1]
                    if 0 <= cy < len(canvas) and 0 <= cx < cw and canvas[cy][cx]: canvas[cy][cx] = 0; cut += 1
            report.setdefault('covered', []).append(dict(plane=plane, image=nm, x=sx, y=sy, px_cut=cut))
        canvases[plane] = canvas; sizes[plane] = (mw, cw, ch)
        opaque = sum(1 for row in canvas for val in row if val)
        report['planes'].append(dict(plane=plane, origin=origins[plane], module=(mw, mh), canvas=(cw, ch), blocks=count, opaque=opaque))
    # v182: scenery objects that never move on their list (the Subway's rails, rail
    # gleams and platform lights) composed into extra planes, drawn in their list's
    # place. Canvas coordinates are the list's world coordinates (origin = top left).
    for plane, objs in sorted(CFG.get('object_planes', {}).items()):
        assert plane not in canvases, plane
        placed = []
        for nm, pal, x, y, flip in objs:
            v = lab[nm]; tpg = lab[v[0].split('-')[0].strip()]
            w, h = num(v[1]), num(v[2]); pg, u, vv = (num(t) for t in tpg[:3])
            if pal not in palette_names: palette_names.append(pal)
            placed.append((x, y, w, h, pg, u, vv, pal, flip))
        x0 = min(e[0] for e in placed); y0 = min(e[1] for e in placed)
        cw = max(e[0] + e[2] for e in placed) - x0; ch = max(e[1] + e[3] for e in placed) - y0
        canvas = [array('H', [0]) * cw for _ in range(ch)]
        for x, y, w, h, pg, u, vv, pal, flip in placed:          # list order: later objects on top
            pi = palette_names.index(pal); page = pages[pg]; P = pals[pal]
            for yy in range(h):
                for xx in range(w):
                    ix = page[(vv + yy) * 256 + u + xx]           # as rt168_tile: a flipped tile mirrors its own texels
                    if not ix or ix >= len(P) or not P[ix]: continue
                    dx = x - x0 + (w - 1 - xx if flip else xx)
                    canvas[y - y0 + yy][dx] = 1 + pi * 64 + ix
        canvases[plane] = canvas; sizes[plane] = (cw, cw, ch); origins[plane] = (x0, y0)
        report['planes'].append(dict(plane=plane, objects=len(objs), origin=(x0, y0), canvas=(cw, ch),
                                     opaque=sum(1 for row in canvas for val in row if val)))
    if CFG.get('lock'):
        lock_planes(canvases, sizes, origins, report)
    if __import__('os').environ.get('STAGE168_DUMP'):
        import numpy as np, pickle
        pickle.dump(dict(canvases={p: np.array([list(r) for r in c], np.uint16) for p, c in canvases.items()}, sizes=sizes, origins=origins),
                    open(__import__('os').environ['STAGE168_DUMP'], 'wb'))
    fall_cells = []
    if CFG.get('fall'):
        # v198: the Pit fall file: the shaft below the fighting blocks as shared block
        # cells, in the module's composing order. Their palettes join this bank's list
        # (registered in the calla), so a fall cell's palette is a stage palette index.
        F = CFG['fall']; flab = labels_of(REF / F['asm']); v = flab['%s%dBMOD' % (CFG['prefix'], PLANES[1])]
        count = num(v[2]); fblocks = flab[v[3]]; fheaders = flab[v[4]]; fclut = ptab[v[5]]; fent = []
        for i in range(count):
            x, y, z, flags, hi = (num(t) for t in fblocks[i * 5:i * 5 + 5])
            key = tuple(num(t) for t in fheaders[hi * 5:hi * 5 + 5]); pal = fclut[(flags >> 8) & 255]
            if y < F['block_min_y'] or y >= F['view'][1]: continue          # fighting rows, and rows below the last view
            keep = keeps.get(1)
            if keep and (x + key[3] <= keep[0] or x >= keep[1]): continue
            if pal not in palette_names: palette_names.append(pal)
            fent.append((x, y, z, flags, key, pal, i))
        near15 = {}
        if F.get('cap15'):
            # v216i (visual change, the user's call): the shaft's palettes keep 15 colours each, chosen over
            # every placed block of that palette, so the fall's cells are 4-bit (the saws and the slab stay exact)
            fcount = collections.defaultdict(collections.Counter)
            for x, y, z, flags, key, pal, i in fent:
                pg, u, vv, w, h = key; page = pages[pg]
                for yy in range(h):
                    for xx in range(w):
                        ix = page[(vv + yy) * 256 + u + xx]
                        if ix and ix < len(pals[pal]) and pals[pal][ix]: fcount[pal][ix] += 1
            for pal, counts in fcount.items():
                if len(counts) <= 15: continue
                keepc, near = reduce15(counts, pals[pal]); near15[pal] = near
                CAP15_LOG.append(dict(plane='fall', palette=pal, colors=len(counts), pixels=sum(counts.values()),
                                      changed=sum(n for c, n in counts.items() if near[c] != c),
                                      mean_shift=round(sum(n * rgb_dist(pals[pal], c, near[c]) for c, n in counts.items()) / max(1, sum(n for c, n in counts.items() if near[c] != c)), 2),
                                      max_shift=round(max(rgb_dist(pals[pal], c, near[c]) for c in counts), 2)))
        for x, y, z, flags, key, pal, i in sorted(fent, key=lambda e: (e[2], e[1], -e[6])):
            pg, u, vv, w, h = key; pi = palette_names.index(pal); page = pages[pg]; nr = near15.get(pal)
            blk = [array('H', [0]) * w for _ in range(h)]
            for yy in range(h):
                dy = h - 1 - yy if flags & 32 else yy
                for xx in range(w):
                    ix = page[(vv + yy) * 256 + u + xx]
                    if ix and ix < len(pals[pal]) and pals[pal][ix]: blk[dy][xx] = 1 + pi * 64 + (nr[ix] if nr else ix)
            if not any(t for row in blk for t in row): continue
            k = len(fall_cells); _NOBAND[0] = True; build_cells(fall_cells, 1, blk, w, h); _NOBAND[0] = False
            for c in fall_cells[k:]:
                if flags & 16: c['x'] = w - (c['x'] + c['w']); c['flip'] = 1
                c['x'] += x; c['y'] += y; c['bottom'] = y + h > F['view'][0]   # seen from the camera's last position
        report['fall'] = dict(blocks=len(fent), cells=len(fall_cells))
    band = {}
    if CFG.get('hidden_cull'):
        FB = CFG.get('fall_band')
        if FB:   # v220: the cull with the fall's planes ignored, on a copy; its extra pixels become the band
            fc = {p: [list(r) for r in canvases[p]] for p in canvases}
            hidden_cull(fc, sizes, origins, {}, ignore=FB['ignore'])
        hidden_cull(canvases, sizes, origins, report)
        if FB:
            for p in FB['planes']:
                if p not in canvases: continue
                bc = [[v if v and not canvases[p][y][x] else 0 for x, v in enumerate(row)] for y, row in enumerate(fc[p])]
                if any(v for row in bc for v in row): band[p] = bc
            report['fall_band'] = {str(p): sum(1 for row in bc for v in row if v) for p, bc in band.items()}
    for plane in sorted(canvases):
        mw, cw, ch = sizes[plane]
        if plane in CFG.get('blocks', ()):
            build_block_cells(cells, plane, block_lists[plane], pages, pals, palette_names, keeps.get(plane), canvases[plane])
        elif plane in CFG.get('mixed', {}) or MIXED:
            build_cells_mixed(cells, plane, canvases[plane], cw, ch, CFG.get('mixed', {}).get(plane, MIXED))
        else:
            build_cells(cells, plane, canvases[plane], cw, ch)
        if plane in band:   # v220: the fall band's cells, right after the plane's own (plane ranges stay contiguous)
            k = len(cells); build_cells(cells, plane, band[plane], cw, ch)
            for c in cells[k:]: c['band'] = True
        [p for p in report['planes'] if p['plane'] == plane][0]['cells'] = sum(1 for c in cells if c['plane'] == plane)
    # v168 merge: the sky (static) is baked into the buildings plane, which is
    # then drawn at a fixed scroll position (the round-start centre). Pixels
    # that can never reach the screen at that position are dropped.
    if MERGE:
        src, dst, X = MERGE
        sx_src = origins[src][0] - 320          # the sky's screen x (it never scrolls)
        sx_dst = origins[dst][0] - X            # the merged plane's fixed screen x
        dx = sx_src - sx_dst; dy = origins[src][1] - origins[dst][1]
        a_, b_ = canvases[dst], canvases[src]
        W = max(len(a_[0]), len(b_[0]) + dx); H = max(len(a_), len(b_) + dy)
        m = [array('H', [0]) * W for _ in range(H)]
        for yy, row in enumerate(b_):
            for xx, val in enumerate(row):
                if val: m[yy + dy][xx + dx] = val
        for yy, row in enumerate(a_):
            for xx, val in enumerate(row):
                if val: m[yy][xx] = val
        for yy in range(H):
            for xx in range(W):
                sxx = sx_dst + xx; syy = origins[dst][1] - WY0 + yy
                if not (0 <= sxx < 320 and -VUP <= syy < 240): m[yy][xx] = 0
        cells[:] = [c for c in cells if c['plane'] not in (src, dst)]
        canvases[dst] = m; canvases[src] = [array('H', [0])]
        build_cells(cells, dst, m, W, H)
        report['merge'] = dict(into=dst, dropped=src, fixed_worldx=X, opaque=sum(1 for row in m for v in row if v),
                               cells=sum(1 for c in cells if c['plane'] == dst))
    # v168 occlusion strips: a plane drawn behind later planes is cut into vertical
    # strips; at runtime each strip is cut short where the later planes cover it
    # solidly to the bottom of the plane (K168 tables below).
    crop_tables = []
    for T, S, covers in STRIPS:
        old = [c for c in cells if c['plane'] == T]; new = []
        for c in old:
            rows, _ = unpack_rows(c['pixels'], 0, c['w'], c['h'], c['bpp'])
            for a in range(0, c['w'], S):
                sub = [r[a:a + S] for r in rows]
                ys = [i for i, r in enumerate(sub) if any(r)]
                if not ys: continue
                xs = [j for j in range(len(sub[0])) if any(r[j] for r in sub)]
                y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
                part = [r[x0:x1] for r in sub[y0:y1]]
                blob = pack(part, c['bpp']); dec, used = unpack_rows(blob, 0, x1 - x0, y1 - y0, c['bpp']); assert dec == part
                new.append(dict(c, x=c['x'] + a + x0, y=c['y'] + y0, w=x1 - x0, h=y1 - y0, pixels=blob, strip=S))
        at = cells.index(old[0]); cells[:] = [c for c in cells if c['plane'] != T]; cells[at:at] = new
        HT = len(canvases[T]); dyT = origins[T][1]; qs = []
        for Q in covers:
            q = canvases[Q]; dy = origins[Q][1] - dyT; WQ = len(q[0]); sf = []
            for col in range(WQ):
                r = HT
                while r > 0 and 0 <= r - 1 - dy < len(q) and q[r - 1 - dy][col]: r -= 1
                sf.append(r)
            wm = bytes(max(sf[c0:c0 + S]) for c0 in range(WQ - S + 1))
            assert max(wm) < 256
            qs.append((Q, wm))
        crop_tables.append((T, S, HT, qs))
        report.setdefault('strips', []).append(dict(plane=T, width=S, cells=len(new), covers=list(covers)))
    # animated images (papers, sheets, leaves): ordinary runtime tiles
    names = CFG['tiles']
    anim = {}; pal = None
    for nm in names:
        nm, _, own = nm.partition(':')       # v182: 'IMAGE:PALETTE' for images drawn with a palette of the caller's
        v = lab[nm]; tpg = lab[v[0].split('-')[0].strip()]
        w, h = num(v[1]), num(v[2]); pg, u, vv = (num(t) for t in tpg[:3])
        # only the first image of each animation names its palette; the rest share it
        pal = own or ([t for t in v if t.upper().endswith('_P')] or [pal])[0]
        anim[(pg, u, vv, w, h)] = pal
    deferred = set()
    for nm in (CFG['fall'].get('tiles', []) if CFG.get('fall') else []):   # v198: tiles whose pixels are in the fall file
        v = lab[nm]; tpg = lab[v[0].split('-')[0].strip()]
        w, h = num(v[1]), num(v[2]); pg, u, vv = (num(t) for t in tpg[:3])
        pal = ([t for t in v if t.upper().endswith('_P')] or [pal])[0]
        anim[(pg, u, vv, w, h)] = pal; deferred.add((pg, u, vv, w, h))
    gore = []
    if CFG.get('fall') and CFG['fall'].get('gore'):
        # v198: the mulch's body parts and blood bursts, decoded from the v65 fatality file
        # (6-bit RLE) into tile records of the gore file (not of this bank: the runtime
        # finds them by address). The game reaches each through its pit65_fixups slot,
        # which the runtime points at the image's first record, so nothing is decoded.
        G = CFG['fall']['gore']; gsrc = (ROOT / G['asm']).read_text(); fatal = (ROOT / G['file']).read_bytes()
        gslots = re.findall(r'\n(\w+)\npit65_image_(\d+)\n\tDCDU\t(\d+)\n\tDCWU\t(\d+),(\d+)', gsrc)
        gorder = re.findall(r'DCDU\t(pit65_image_\d+)', re.search(r'\npit65_fixups\n(.*?)\npit65_fixups_end', gsrc, re.S).group(1))
        byslot = {'pit65_image_' + k: (nm, int(o), int(w), int(h)) for nm, k, o, w, h in gslots}
        for slot in gorder:
            nm, off, w, h = byslot[slot]
            if not re.fullmatch(G['used'], nm) or any(g['off'] == off for g in gore): continue
            b = fatal[off:]; assert b[3] & 63 == 3, nm
            nb = (b[0] | b[1] << 8 | b[2] << 16) - 4; nv = nb + nb // 3 - (b[3] >> 6); d = b[4:]
            def val(k):
                g3 = d[(k >> 2) * 3:(k >> 2) * 3 + 3]
                return (g3[0] >> 2, (g3[1] >> 4) | ((g3[0] << 4) & 0x30), ((g3[1] << 2) & 0x3c) | (g3[2] >> 6), g3[2] & 0x3f)[k & 3]
            px = []; k = 0
            while k < nv:
                v = val(k); k += 1
                if v < 32: px += [val(k)] * (v + 1); k += 1
                else: px += [val(k + j) for j in range(v - 31)]; k += v - 31
            stride = (w + 3) & ~3          # the decoded rows are padded to 4 pixels
            assert len(px) == stride * h, (nm, len(px), stride, h)
            gore.append(dict(name=nm, off=off, key=(9, len(gore), 0, w, h), rows=[px[r * stride:r * stride + w] for r in range(h)]))
        report.setdefault('fall', {})['gore_images'] = len(gore)
    # v176: blocks of extra module planes drawn as ordinary objects (the Bell
    # Tower's tower-fall picture): each block image is a tile keyed by its header
    btkeys = set()
    for bm in CFG.get('block_tiles', []):
        v = lab[bm]; count = num(v[2]); blocks = lab[v[3]]; headers = lab[v[4]]; clut = ptab[v[5]]
        for i in range(count):
            x, y, z, flags, hi = (num(t) for t in blocks[i * 5:i * 5 + 5])
            key = tuple(num(t) for t in headers[hi * 5:hi * 5 + 5])
            anim.setdefault(key, clut[(flags >> 8) & 255]); btkeys.add(key)
    tiles = []
    gore_rows = {g['key']: g['rows'] for g in gore}
    for key in sorted(anim):
        pg, u, vv, w, h = key
        if key in gore_rows:
            rows = gore_rows[key]; pal = [1] * 64                      # indices of the caller's palette, kept exact
        else:
            pal = pals[anim[key]]; page = pages[pg]
            rows = [[page[(vv + yy) * 256 + u + xx] for xx in range(w)] for yy in range(h)]
        # v182: an index past the end of the palette (one pixel of the Subway's LITE6)
        # would show whatever follows the palette in memory; it is left clear
        rows = [[i if i < len(pal) else 0 for i in row] for row in rows]
        counts = collections.Counter(i for row in rows for i in row if i)
        if CFG.get('block_tiles15') and key in btkeys:
            # v216i (visual change, the user's call): the tower-fall picture's blocks keep 15 colours
            # each and are stored 4-bit (RT216_TILE4 draws them)
            if len(counts) > 15:
                keepc, near = reduce15(counts, pal)
                CAP15_LOG.append(dict(plane='tile', palette=anim[key], colors=len(counts), pixels=sum(counts.values()),
                                      changed=sum(n for c, n in counts.items() if near[c] != c),
                                      mean_shift=round(sum(n * rgb_dist(pal, c, near[c]) for c, n in counts.items()) / max(1, sum(n for c, n in counts.items() if near[c] != c)), 2),
                                      max_shift=round(max(rgb_dist(pal, c, near[c]) for c in counts), 2)))
                rows = [[near[i] if i else 0 for i in row] for row in rows]
                counts = collections.Counter(i for row in rows for i in row if i)
            order = sorted(counts, key=lambda i: (-counts[i], i)); mp = {c: j + 1 for j, c in enumerate(order)}
            coded = [[mp.get(i, 0) for i in row] for row in rows]
            blob = pack(coded, 4); dec, used = unpack_rows(blob, 0, w, h, 4); assert dec == coded
            tiles.append(dict(key=key, rep=[0] + order + [0] * (31 - len(order)), pixels=blob, lossy=True, bpp4=True))
            continue
        if len(counts) <= 15 and key in deferred:
            # v198: a fall or gore tile of 15 colours or fewer is stored 4-bit (the record's last word says so)
            order = sorted(counts, key=lambda i: (-counts[i], i)); mp = {c: j + 1 for j, c in enumerate(order)}
            coded = [[mp.get(i, 0) for i in row] for row in rows]
            blob = pack(coded, 4); dec, used = unpack_rows(blob, 0, w, h, 4); assert dec == coded
            tiles.append(dict(key=key, rep=[0] + order + [0] * (31 - len(order)), pixels=blob, lossy=False, bpp4=True))
            continue
        if len(counts) > 31 and key in deferred:
            # v198: exact: a tile with more colours is drawn as parts of 31 colours each, at the
            # same place (the first record says how many; the others follow it)
            order = sorted(counts, key=lambda i: (-counts[i], i)); parts = [order[k:k + 31] for k in range(0, len(order), 31)]
            for n, grp in enumerate(parts):
                rep = [0] + grp + [0] * (31 - len(grp)); mp = {c: j + 1 for j, c in enumerate(grp)}
                coded = [[mp.get(i, 0) for i in row] for row in rows]
                blob = pack6(coded); dec, used = unpack_rows(blob, 0, w, h, 6); assert dec == coded
                tiles.append(dict(key=key, rep=rep, pixels=blob, lossy=False, parts=len(parts) if n == 0 else 0))
            continue
        if CFG.get('pick') and len(counts) > 31:
            # v267: the select screen: reduce31's most used colours left out the small ones (the white of Shang Tsung's eye, Kano's red eye).
            # Chosen by perceived difference (tools/pick228.py), in the lit and the picked (dim) palette; the fighters' squares are four
            # strips, one under the other, each with 31 colours of its own (the first record says 4; rt/rt_stage68.inc sq267 draws them)
            from pick228 import pick
            ps = [pal] + [pals[p] for p in [anim[key][:-2] + 'D_P'] if p in pals]; nb = 4 if anim[key] in CFG['pick'] else 1
            for n in range(nb):
                y0, y1 = h * n // nb, h * (n + 1) // nb; part = rows[y0:y1]; cn = collections.Counter(i for row in part for i in row if i)
                order, near = pick(cn, list(range(256)), ps, 31); mp = {c: j + 1 for j, c in enumerate(order)}
                coded = [[mp[near[i]] if i else 0 for i in row] for row in part]
                blob = pack6(coded); dec, used = unpack_rows(blob, 0, w, y1 - y0, 6); assert dec == coded
                tiles.append(dict(key=(pg, u, vv + y0, w, y1 - y0), rep=[0] + order + [0] * (31 - len(order)), pixels=blob, lossy=len(cn) > 31, parts=nb if nb > 1 and n == 0 else 0))
            continue
        rep, mp = reduce31(counts, pal)
        coded = [[mp.get(i, 0) for i in row] for row in rows]
        blob = pack6(coded); dec, used = unpack_rows(blob, 0, w, h, 6); assert dec == coded
        tiles.append(dict(key=key, rep=rep, pixels=blob, lossy=len(counts) > 31))
    # floor: 960 x 55, at most 31 colours of BRGRD_P, unpacked 6-bit rows
    # v198: an arena with its floor in the planes (the Pit) gets an 8x1 placeholder floor the game never draws
    fl = bytes(FLOOR_W * FLOOR_H) if CFG['floor'] is None else (REF / CFG['floor']).read_bytes(); assert len(fl) == FLOOR_W * FLOOR_H
    fpal = pals[CFG['floor_pal']]; fcounts = collections.Counter(fl)
    FLOOR4 = bool(CFG.get('floor4')) or os.environ.get('MK3_FLOOR4') == '1'
    if FLOOR4:
        # v207 (visual change, build with RT164_FLOOR4): 15 colours, 4-bit rows, 8 texels a word, high nibble first
        keepc, near = reduce15(fcounts, fpal)
        order = sorted(keepc, key=lambda c: (-sum(fcounts[v] for v in fcounts if v and near[v] == c), c))
        fmp = {v: order.index(near[v]) + 1 for v in fcounts if v}
        frep = [0] + order + [0] * (31 - len(order))
        changed = sum(fcounts[v] for v in fcounts if v and near[v] != v)
        CAP15_LOG.append(dict(plane='floor', palette=CFG['floor_pal'], colors=len([v for v in fcounts if v]), pixels=sum(fcounts[v] for v in fcounts if v),
                              changed=changed, mean_shift=round(sum(fcounts[v] * rgb_dist(fpal, v, near[v]) for v in fcounts if v and near[v] != v) / max(1, changed), 2),
                              max_shift=round(max([rgb_dist(fpal, v, near[v]) for v in fcounts if v] or [0]), 2)))
    else:
        frep, fmp = reduce31(fcounts, fpal)
    bits = []
    for v in fl: bits.append(fmp.get(v, 0))
    fdata = bytearray()
    acc = nb = 0
    fb = 4 if FLOOR4 else 6
    for v in bits:
        acc = (acc << fb) | v; nb += fb
        while nb >= 8: nb -= 8; fdata.append((acc >> nb) & 255)
    assert nb == 0 and len(fdata) == FLOOR_W * FLOOR_H * fb // 8
    # ---- assemble
    npages = len(pages)
    prefix = struct.pack('>I', npages) + b''.join(struct.pack('>I', 4 + 4 * npages + 8 * i) for i in range(npages))
    prefix += b''.join(b'P6' + struct.pack('>H', i) + struct.pack('>I', npages) for i in range(npages))
    hb = 16 + 48 * len(tiles) + 40
    payload = bytearray(); trec = []
    fall = None
    if CFG.get('fall'):
        # v198 fall file: header, cell records, colour slots (filled at run time), then pixels:
        # the tiles and the cells seen from the camera's last position, then (from a 2 KB
        # boundary: the runtime frees it before the gore is loaded) the cells seen only on the way down.
        slots = {}
        for c in fall_cells: c['slot'] = slots.setdefault((c['palette'], bytes(c['rep'])), len(slots))
        head = 32 + 20 * len(fall_cells) + 104 * len(slots); fpay = bytearray(); toff = {}
        # the file is read in pieces of CH bytes (no single large block needs to be free): no
        # picture crosses a piece's end, and the header, records and slots fit in the first
        CH = CFG['fall']['chunk']; assert head < CH; toff = {}
        gkeys = {g['key'] for g in gore}
        # pictures go into the pieces first-fit, largest first: the tiles and the cells seen at the
        # bottom fill the first pieces (kept), the cells seen only on the way down the rest
        keepset = [('t', n, t['pixels']) for n, t in enumerate(tiles) if t['key'] in deferred and t['key'] not in gkeys]
        seen = set(); upper = []
        for c in fall_cells:
            k = bytes(c['pixels'])
            if c['bottom'] and k not in seen: seen.add(k); keepset.append(('c', k, c['pixels']))
        for c in fall_cells:
            k = bytes(c['pixels'])
            if not c['bottom'] and k not in seen: seen.add(k); upper.append(('c', k, c['pixels']))
        bins = [[head, []]]          # [used, items] per piece; piece 0 starts with the header
        def pack_into(items, first):
            for kind, key, px in sorted(items, key=lambda e: -len(e[2])):
                n = (len(px) + 3) & ~3; assert n <= CH
                for bn in bins[first:]:
                    if bn[0] + n <= CH: bn[1].append((kind, key, px, bn[0])); bn[0] += n; break
                else: bins.append([n, [(kind, key, px, 0)]])
        pack_into(keepset, 0); nkeep = len(bins); pack_into(upper, nkeep)
        keep = nkeep * CH
        fpay = bytearray(CH * len(bins) - head); shared = {}
        for bi, (used, items) in enumerate(bins):
            for kind, key, px, at in items:
                off = bi * CH + at; fpay[off - head:off - head + len(px)] = px
                if kind == 't': toff[key] = off
                else: shared[key] = off
        while fpay and not fpay[-1] and len(fpay) + head > (len(bins) - 1) * CH + bins[-1][0]: fpay.pop()
        for c in fall_cells:          # a blob seen at the bottom is kept even where a cell above uses it
            c['off'] = shared[bytes(c['pixels'])]
        # a cell: palette, slot, x, y, w, h, pixel offset, bpp | flip << 8 (20 bytes); a slot: its palette
        # (u16), 0, the 32 palette indices of its codes, the colours (64 bytes, built at run time), a version (u32)
        recs = b''.join(struct.pack('>HHhhHHII', c['palette'], c['slot'], c['x'], c['y'], c['w'], c['h'], c['off'],
                                    c['bpp'] | c.get('flip', 0) << 8) for c in fall_cells)
        srec = b''.join(struct.pack('>HH', pal, 0) + rep + bytes(68) for (pal, rep), n in sorted(slots.items(), key=lambda e: e[1]))
        total = head + len(fpay)
        fall = struct.pack('>4s7I', b'P198', total, len(fall_cells), 32, keep, len(slots), 32 + 20 * len(fall_cells), 0) + recs + srec + bytes(fpay)
        assert len(fall) == total
        report['fall'].update(bytes=total, keep=keep, slots=len(slots), tiles=len(toff))
        gorefile = None
        if gore:
            # gore file: 'G198', total, slot count, the offset of each pit65_fixups slot's (page, u, v)
            # record (a slot of an image not carried names the first record), the records, the tiles' pixels
            G = CFG['fall']['gore']; gsrc = (ROOT / G['asm']).read_text()
            gorder = re.findall(r'DCDU\t(pit65_image_\d+)', re.search(r'\npit65_fixups\n(.*?)\npit65_fixups_end', gsrc, re.S).group(1))
            slot_off = {'pit65_image_' + k: int(o) for nm, k, o in re.findall(r'\n(\w+)\npit65_image_(\d+)\n\tDCDU\t(\d+)', gsrc)}
            parts = []          # (image, rep, blob, 4-bit), an image's parts in a row
            for gi, g in enumerate(gore):
                rows = g['rows']; w, h = g['key'][3], g['key'][4]
                counts = collections.Counter(i for row in rows for i in row if i)
                order = sorted(counts, key=lambda i: (-counts[i], i))
                groups = [order] if len(order) <= 15 else [order[k:k + 31] for k in range(0, len(order), 31)]
                for grp in groups:
                    bpp = 4 if len(order) <= 15 else 6; mp = {c: j + 1 for j, c in enumerate(grp)}
                    coded = [[mp.get(i, 0) for i in row] for row in rows]
                    blob = pack(coded, 4) if bpp == 4 else pack6(coded)
                    dec, used = unpack_rows(blob, 0, w, h, bpp); assert dec == coded
                    parts.append((gi, [0] + grp + [0] * (31 - len(grp)), blob, bpp == 4, len(groups) if grp is groups[0] else 0))
            ghead = 12 + 4 * len(gorder); recs_at = ghead; scratch_at = recs_at + 48 * len(parts); pix_at = scratch_at + 68 * len(parts)
            gpay = bytearray(); grec = b''; firstpart = {}
            for pi_, (gi, rep, blob, b4, nparts) in enumerate(parts):
                g = gore[gi]; firstpart.setdefault(gi, pi_); off = pix_at + len(gpay)
                # u, v are only a key here, but rt168_tile steps them back by one for a flipped
                # object: keep both at 1 or more so a flipped piece keeps its full size
                grec += struct.pack('>BBHHHHHH', 9, nparts, gi + 1, 1, g['key'][3], g['key'][4], off >> 16, off & 0xffff) + bytes(rep) + struct.pack('>H', 4 if b4 else 0)
                gpay += blob
                while len(gpay) % 4: gpay.append(0)
            recoff = {g['off']: recs_at + 48 * firstpart[gi] for gi, g in enumerate(gore)}
            first = min(recoff.values())
            gtab = [recoff.get(slot_off[sl], first) for sl in gorder]
            gorefile = (struct.pack('>4sII', b'G198', pix_at + len(gpay), len(gorder)) + struct.pack('>%dI' % len(gtab), *gtab)
                        + grec + bytes(68 * len(parts)) + bytes(gpay))
            assert len(gorefile) == pix_at + len(gpay)
            report['fall'].update(gore_bytes=len(gorefile), gore_slots=len(gorder), gore_records=len(parts),
                                  gore_carried=sum(1 for sl in gorder if slot_off[sl] in recoff))
    for n, t in enumerate(tiles):
        pg, u, vv, w, h = t['key']; off = hb + len(payload)
        if t['key'] in deferred:
            off = toff[n] if toff[n] & 0x40000000 else 0x80000000 | toff[n]
            trec.append(struct.pack('>BBHHHHHH', pg, t.get('parts', 1), u, vv, w, h, off >> 16, off & 0xffff) + bytes(t['rep'])
                        + struct.pack('>H', 4 if t.get('bpp4') else 0))
            continue
        trec.append(struct.pack('>BBHHHHHH', pg, t.get('parts', 0) if CFG.get('pick') else 0, u, vv, w, h, off >> 16, off & 0xffff) + bytes(t['rep']) + struct.pack('>H', 4 if t.get('bpp4') else 0))
        payload += t['pixels']
        while len(payload) % 4: payload.append(0)
    foff = hb + len(payload)
    frec = struct.pack('>HHHH', FLOOR_W, FLOOR_H, foff >> 16, foff & 0xffff) + bytes(frep)
    payload += fdata
    t6 = b'T6P ' + struct.pack('>III', len(tiles), 1, hb) + b''.join(trec) + frec + bytes(payload)
    while len(t6) % 4: t6 += b'\0'
    group_offset = len(t6)
    ghead = 16 + 56 * len(cells); gpay = bytearray(); grec = []
    shared = {}   # v198: cells with identical pixels (a block image placed many times) share one copy
    tpays = [bytearray()]; TAIL = CFG.get('tail', {}).get('planes', ())
    bpay = bytearray()
    for c in cells:
        if c.get('band'):   # v220: the fall band: pixels in their own file (marker 0x7f in the offset's file bits)
            off = 0x80000000 | 0x7f << 24 | len(bpay)
            grec.append(struct.pack('>6H3I', c['plane'], c['palette'], c['x'], c['y'], c['w'], c['h'], off, c['bpp'], len(c['pixels'])) + bytes(c['rep']))
            bpay += c['pixels']
            while len(bpay) % 4: bpay.append(0)
            continue
        if c['plane'] in TAIL:
            # v198: the planes the fall leaves behind keep their pixels in files of their own (freed
            # in the fall, read again for the next round), each small enough to find room after a
            # fatality: the offset's top bit says so, bits 24..30 name the file
            if len(tpays[-1]) + len(c['pixels']) > CFG['tail']['chunk']: tpays.append(bytearray())
            tpay = tpays[-1]; off = 0x80000000 | (len(tpays) - 1) << 24 | len(tpay)
            grec.append(struct.pack('>6H3I', c['plane'], c['palette'], c['x'], c['y'], c['w'], c['h'], off, c['bpp'], len(c['pixels'])) + bytes(c['rep']))
            tpay += c['pixels']
            while len(tpay) % 4: tpay.append(0)
            continue
        if 'codes' in c:                       # v193: the mixed cell's codes just before its pixels
            gpay += struct.pack('>32H', *c['codes'])
        elif bytes(c['pixels']) in shared:
            off = shared[bytes(c['pixels'])]
            grec.append(struct.pack('>6H3I', c['plane'], c['palette'], c['x'], c['y'], c['w'], c['h'], off, c['bpp'] | c.get('flip', 0) << 8, len(c['pixels'])) + bytes(c['rep']))
            continue
        off = group_offset + ghead + len(gpay)
        if 'codes' not in c: shared[bytes(c['pixels'])] = off
        grec.append(struct.pack('>6H3I', c['plane'], c['palette'], c['x'], c['y'], c['w'], c['h'], off, c['bpp'] | c.get('flip', 0) << 8, len(c['pixels'])) + bytes(c['rep']))
        gpay += c['pixels']
        while len(gpay) % 4: gpay.append(0)
    g = struct.pack('>4sIII', b'G129', len(cells), len(palette_names), 56) + b''.join(grec) + bytes(gpay)
    r135_off = group_offset + len(g)
    descoff = r135_off + 32; paloff = descoff; dataoff = paloff + 128 * len(palette_names)
    colors = b''.join(struct.pack('>64H', *[rgb(pals[n][i]) if i < len(pals[n]) else 0 for i in range(64)]) for n in palette_names)
    r = struct.pack('>4s7I', b'R135', 1, 0, len(palette_names), descoff, paloff, dataoff, 0) + colors
    blob = t6 + g + r
    while len(blob) % 4: blob += b'\0'
    k168_off = len(blob); kh = struct.pack('>4sI', b'K168', len(crop_tables)); kt = b''; kd = bytearray()
    base = k168_off + 8 + sum(8 + 8 * len(qs) for T, S, HT, qs in crop_tables)
    for T, S, HT, qs in crop_tables:
        kt += struct.pack('>4H', T, S, HT, len(qs))
        for Q, wm in qs:
            kt += struct.pack('>HHI', Q, len(wm), base + len(kd)); kd += wm
            while len(kd) % 4: kd.append(0)
    blob += kh + kt + bytes(kd)
    bank = prefix + blob
    out = ROOT / 'grave_assets' / CFG['out']; out.write_bytes(bank)
    if bpay:
        (ROOT / 'grave_assets' / CFG['fall_band']['out']).write_bytes(bytes(bpay)); report['fall_band_bytes'] = len(bpay)
    if TAIL:
        for k, tpay in enumerate(tpays): (ROOT / 'grave_assets' / (CFG['tail']['out'] % k)).write_bytes(bytes(tpay))
        report['tail'] = dict(planes=list(TAIL), bytes=[len(t) for t in tpays])
    if fall:
        (ROOT / 'grave_assets' / CFG['fall']['out']).write_bytes(fall)
        CH = CFG['fall']['chunk']; nfall = (len(fall) + CH - 1) // CH
        for k in range(nfall): (ROOT / 'grave_assets' / (CFG['fall'].get('pieces', 'PITFL%d_198.BIN') % k)).write_bytes(fall[k * CH:(k + 1) * CH])
        if gorefile:
            (ROOT / 'grave_assets' / CFG['fall']['gore']['out']).write_bytes(gorefile)
            (ROOT / 'rt' / (CFG['tag'] + '_gore.h')).write_text('/* Generated by tools/make_stage168.py: the gore file %s */\n'
                '#define PIT198_GORE_BYTES %d\n#define PIT198_GORE_SLOTS %d\n#define PIT198_GORE_RECS %d\n#define PIT198_GORE_RECS_AT %d\n'
                '#define PIT198_GORE_SCRATCH_AT %d\n' % (CFG['fall']['gore']['out'], len(gorefile), report['fall']['gore_slots'],
                report['fall']['gore_records'], 12 + 4 * report['fall']['gore_slots'], 12 + 4 * report['fall']['gore_slots'] + 48 * report['fall']['gore_records']))
        # the colours of each stage palette the fall cells use (the runtime keeps only used colours current)
        masks = [[0, 0] for _ in palette_names]
        for c in fall_cells:
            for k in c['rep']:
                if k: masks[c['palette']][k >> 5] |= 1 << (k & 31)
        (ROOT / 'rt' / (CFG['tag'] + '_fall.h')).write_text('/* Generated by tools/make_stage168.py: the fall file %s */\n'
            '#define PIT198_FALL_BYTES %d\n#define PIT198_FALL_CELLS %d\n#define PIT198_FALL_KEEP %d\n#define PIT198_FALL_SLOTS %d\n'
            '#define PIT198_FALL_CHUNK %d\n#define PIT198_FALL_FILES %d\n'
            'static const u32 pit198_fall_masks[%d][2]={%s};\n'
            % (CFG['fall']['out'], len(fall), len(fall_cells), report['fall']['keep'], report['fall']['slots'], CH, nfall,
               len(palette_names), ','.join('{0x%08xu,0x%08xu}' % tuple(mk) for mk in masks)))
    # runtime header
    xs = [origins.get(p, (0, 0))[0] for p in range(1, 8)]; ys = [origins.get(p, (0, 0))[1] for p in range(1, 8)]
    hdr = ['/* Generated by tools/make_stage168.py %s */' % sys.argv[1:2],
           '#define GRAVE122_TILES %d' % len(tiles),
           '#define GRAVE123_FAR(k) 0',
           '#define GRAVE127_GROUPS %d' % len(cells),
           '#define GRAVE127_PALS %d' % len(palette_names),
           '#define GRAVE127_OFFSET %d' % group_offset,
           'static const short grave127_x[7]={%s};' % ','.join(map(str, xs)),
           'static const short grave127_y[7]={%s};' % ','.join(map(str, ys)),
           '#define GRAVE135_OFFSET %d' % r135_off,
           '#define GRAVE135_RGB_PLANES 0',
           '#define STAGE168_CROP_OFFSET %d' % k168_off,
           *(['#define STAGE168_MERGE_PLANE %d' % MERGE[1], '#define STAGE168_MERGE_X %d' % MERGE[2]] if MERGE else []),
           *(['#define STAGE168_MERGE_PLANE %d' % CFG['lock']['into'], '#define STAGE168_MERGE_X %d' % lock_worldx(sizes)] if CFG.get('lock') else []),
           '#define STAGE168_FLOOR_W %d' % FLOOR_W, '#define STAGE168_FLOOR_H %d' % FLOOR_H,
           *(['#define RT220_BAND_BYTES %d' % len(bpay)] if bpay else []),
           *(['#define STAGE198_TAIL_FILES %d' % len(tpays), 'static const long stage198_tail_bytes[%d]={%s};' % (len(tpays), ','.join(str(len(t)) for t in tpays))] if TAIL else [])]
    mp, mx = (MERGE[1], MERGE[2]) if MERGE else ((CFG['lock']['into'], lock_worldx(sizes)) if CFG.get('lock') else (0, 0))
    if not MERGE and not CFG.get('lock') and CFG.get('bake_plane'): mp, mx = CFG['bake_plane'], CFG.get('bake_x', 0)   # v202: a still plane for the runtime to bake (RT196_BGLOCK)
    desc = ['/* Generated by tools/make_stage168.py %s: runtime descriptor (v172) */' % sys.argv[1:2],
            'static const Stage172Desc %s_desc={%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,{%s},{%s}};' % (
                CFG['tag'], len(tiles), len(cells), len(palette_names), group_offset, r135_off, k168_off, FLOOR_W, FLOOR_H, mp, mx,
                ','.join(map(str, xs)), ','.join(map(str, ys)))]
    # v206: how many distinct colour sets the cells use (the bands of one cell share one); the
    # runtime keeps one colour table per set, not per cell (RT206_PALSHARE)
    _sets = set()
    for c in cells:
        _sets.add(('m', id(c)) if c['palette'] & 0x8000 else (c['palette'], tuple(c['rep'])))
    desc.append('#define %s_PALSETS %d' % (CFG['tag'].upper(), len(_sets)))
    (ROOT / 'rt' / (CFG['tag'] + '_desc.h')).write_text('\n'.join(desc) + '\n')
    (ROOT / 'rt' / (CFG['tag'] + '_bank.h')).write_text('\n'.join(hdr) + '\n')
    # the game registers these palettes (in this order) in bridge_calla
    ph = ['/* Generated by tools/make_stage168.py: scenery palette order of %s */' % CFG['out']]
    ph += ['extern unsigned short %s[];' % n for n in palette_names]
    ph.append('static unsigned short *%s_pal_sources[]={%s};' % (CFG['tag'], ','.join(palette_names)))
    (ROOT / 'rt' / (CFG['tag'] + '_palette.h')).write_text('\n'.join(ph) + '\n')
    report.update(bank_bytes=len(bank), palettes=palette_names, tiles=[dict(key=t['key'], bytes=len(t['pixels']), lossy=t['lossy']) for t in tiles],
                  floor=dict(colors=len(fcounts), kept=31, bytes=len(fdata)),
                  cells=[{k: v for k, v in c.items() if k != 'pixels'} | dict(bytes=len(c['pixels'])) for c in cells],
                  sha256=hashlib.sha256(bank).hexdigest())
    if CAP15_LOG: report['cap15'] = CAP15_LOG
    (ROOT / (CFG['tag'] + '_report.json')).write_text(json.dumps(report, indent=1))
    print('bank %d bytes: %d tiles, %d cells, %d palettes, floor %d colours (kept 31)' % (len(bank), len(tiles), len(cells), len(palette_names), len(fcounts)))
    for p in report['planes']: print('  plane', p)

if __name__ == '__main__':
    main()
