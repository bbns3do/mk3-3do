"""Build the MK3 diagnostic discs on Windows using the 3DO SDK and an existing asset disc."""
import argparse, concurrent.futures, hashlib, os, pathlib, shutil, struct, subprocess, sys

P = pathlib.Path
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=P, required=True)
parser.add_argument("--compiler", type=P, required=True)
parser.add_argument("--assets", type=P, required=True, help="Unpacked v39 native disc root")
parser.add_argument("--output", type=P, required=True)
parser.add_argument("variant", choices=['native', 'control', 'strict', 'test_native', 'test_control', 'profile_native', 'profile_control', 'bench_native', 'bench_control', 'fatal_native', 'fatal_control', 'lifecycle', 'missing', 'check_native', 'idle_native', 'idle_control', 'pan_native', 'pan_control', 'bench_fast', 'bench_full', 'bench_clip', 'bench_occ'])
parser.add_argument('--verify-gameplay',action='store_true')
parser.add_argument('--long-record',action='store_true')
parser.add_argument('--compat-submit',action='store_true')
parser.add_argument('--verify-submit',action='store_true')
parser.add_argument('--legacy-gameplay',action='store_true')
parser.add_argument('--resident-legacy',action='store_true')
parser.add_argument('--audio-budget-check',action='store_true')
parser.add_argument('--sound',action='store_true',help='(default) v167 sound effects')
parser.add_argument('--no-sound',action='store_true',help='build without v167 sound effects')
parser.add_argument('--ps1-music',action='store_true',help='v189 music: the PlayStation tracks, skipping their baked-in "Fight!" (default v190: the supplied soundtrack files without it)')
parser.add_argument('--wind-sfx',action='store_true',help='Street / Bridge: wind on a sound-effect voice as in v188 (default v189: mixed into the music)')
parser.add_argument('--stage',choices=['graveyard','bridge','soul','tower','bell','bank','roof','subway','street','temple','pit','portal','nowall','kahn'],default='graveyard',help='v168: arena to build')
parser.add_argument('--audio-probe',default=None,help='v167 audio probe: sfx_bytes,music_bytes,voices,retrigger')
parser.add_argument('--legacy-scratch',action='store_true')
parser.add_argument('--engine-opt',choices=['balanced','space','time'],default='space')
parser.add_argument('--original-bars',action='store_true')
parser.add_argument('--sport-base',action='store_true')
parser.add_argument('--temple-plain',action='store_true',help='Temple without the v197 defaults (--lock-back --bg-sport --pin-back)')
parser.add_argument('--pin-back',action='store_true',help='v197 (visual change): the locked back layer keeps its rest height when the camera rises (Temple, with --bg-sport)')
parser.add_argument('--bg-sport',action='store_true',help='v196: the locked back layer baked into VRAM and put into each frame by SPORT (Temple --lock-back/--lock-mid)')
parser.add_argument('--legacy-pools',action='store_true')
parser.add_argument('--verify-pools',action='store_true')
parser.add_argument('--cached',action='store_true')
parser.add_argument('--hud-profile',action='store_true')
parser.add_argument('--verify-hud',action='store_true')
parser.add_argument('--full-hud',action='store_true')
parser.add_argument('--verify-frames',action='store_true')
parser.add_argument('--retain-raw-ui',action='store_true')
parser.add_argument('--verify-coded',action='store_true')
parser.add_argument('--verify-ui-only',action='store_true')
parser.add_argument('--force-toasty',action='store_true')
parser.add_argument('--far-mode',choices=['split','shared','static'],default='split',help='Graveyard distant layers: split (v188, layer 7 fixed and layer 6 scrolling, as the arcade), shared (v139 merged picture scrolling with layer 6) or static (merged and locked)')
parser.add_argument('--legacy-fades',action='store_true')
parser.add_argument('--fade-bench',action='store_true')
parser.add_argument('--verify-mixed-only',action='store_true')
parser.add_argument('--hide-shadows',action='store_true')
parser.add_argument('--meter',choices=['full','small','off'],default='full')
parser.add_argument('--full-background',action='store_true')
parser.add_argument('--fast',action='store_true')
parser.add_argument('--fast-keys',action='store_true')
parser.add_argument('--hide-blood',action='store_true')
parser.add_argument('--hide-combo',action='store_true')
parser.add_argument('--steady-far',action='store_true')
parser.add_argument('--pad-seed',type=lambda x:int(x,0),default=0xACE1)
parser.add_argument('--hide-announce',action='store_true')
parser.add_argument('--text-timing',action='store_true')
parser.add_argument('--palette-fast',action='store_true')
parser.add_argument('--palette-probe',action='store_true')
parser.add_argument('--dedup-palette',action='store_true')
parser.add_argument('--normalize-fades',action='store_true')
parser.add_argument('--blood-fast',action='store_true')
parser.add_argument('--verify-palette',action='store_true')
parser.add_argument('--text-1bit',action='store_true',help='v164 1-bit white text (default: v187 2-bit with antialiased edges)')
parser.add_argument('--psel',action='store_true',help='v201: start on the character select screen (Sub-Zero or Kung Lao; the CPU is the other)')
parser.add_argument('--selprog',action='store_true',help='v201: build the select program (implies --psel): it hands the picks to the launcher and exits')
parser.add_argument('--pit4',action='store_true',help='v201 (visual change): the Pit\'s wall (plane 2) and far background (plane 4) at 15 colours, 4-bit: room for the fatality under the launcher')
parser.add_argument('--keep-screens225',action='store_true',help='v225: link the code this port never reaches (bosses, buy-ins, high scores, endings, kombat kodes, hidden game, absent fighters)')
parser.add_argument('--host-cap',type=int,default=22528,help='v201: bytes (rounded up to 2 KB) of the fight\'s sound bank the launcher holds (MK3FIGHT.HST); 0 for none')
parser.add_argument('--preroll',type=int,default=64,help='v205: silent ADPCM codes in front of every sample (tools/preroll205.py): 4DO/5DO feed a random word to a voice as it starts, which popped; 0 = off')
parser.add_argument('--fightprog',metavar='SELECT_PROGRAM',help='v201: build the fight program as MK3FIGHT, with the launcher as LaunchMe and this select program (a --selprog disc\'s LaunchMe) as MK3SEL')
parser.add_argument('--fighters',default='subzero-lao',help='a-b or a-mirror, names of tools/who228.py, or noob')
parser.add_argument('--boss',choices=('motaro','shaokahn'),help='v245: with --programs boss, a program per group with this boss (MK3FIG0 ...); v244: with --programs all, also a program per group with this boss (MK3BOS0 ...)')
parser.add_argument('--programs',choices=('all','noob','boss'),help='v228: with --fightprog, one fight program per pair of the groups in tools/groups228.py (MK3FIG0 ...); noob: per group, with Noob Saibot')
parser.add_argument('--exact',default='',help='v228: with --programs, also a program of its own for these pairs (a-b,c-d or a file with them): the pairs that need the most memory')
parser.add_argument('--roster',default=None,help='v228: the fighters this program can hold, comma separated names of tools/who228.py (default: the two of --fighters; with --fightprog, tools/roster225.py ROSTER)')
parser.add_argument('--row-end',choices=['legacy','short','omit'],default='omit')
parser.add_argument('--row-check',action='store_true')
parser.add_argument('--combat-bank',choices=['full','combat'],default='combat')
parser.add_argument('--defer-fixture',action='store_true')
parser.add_argument('--define',action='append',default=[],help='extra -D for A/B builds')
parser.add_argument('--crop213',action='store_true',help='v213: hidden-row crops for scenery cells (K213 tables appended to the arena banks, tools/k213_config.json); on by default for the Soul and the Bell Tower')
parser.add_argument('--no-asm216',action='store_true',help='v216: keep the C versions of the object walk front end and rt_same (rt/rt_walk215.s, rt/rt_asm216.s)')
parser.add_argument('--q216',action='store_true',help='v216 test: draw queue fast paths in assembly (rt/rt_q216.s): 0.03 ms a frame on the Street for 796 bytes')
parser.add_argument('--alsc215',action='store_true',help='v215 test: line super clipping (CCB_ALSC) on the shared CEL flags and the floor; A while paused on --fps-clock discs. Off: the FZ-1 showed no gain (CELBENCH v215)')
parser.add_argument('--sound-check218',action='store_true',help='v218 test: the FZ-1 sound check on the pause screen of --fps-clock discs (voice counts, probes, Up/Right/Left/high punch tests)')
parser.add_argument('--stereo-music216',action='store_true',help='v216: keep stereo music and 3 ADP4 voices (default for fights: mono music, 3 ADP4 + 1 SDX2 voices)')
parser.add_argument('--no-trimstk216',action='store_true',help='v216: keep every character\'s strike tables')
parser.add_argument('--no-finish216',action='store_true',help='v216: no "Finish him" or fatalities (as before)')
parser.add_argument('--no-pack216',action='store_true',help='v216: the fatality overlays as separate files (X.BIN, X.CEL, X.Cnn) instead of one packed X.BIN each (tools/pack216.py)')
parser.add_argument('--no-gtile4216',action='store_true',help='v216k: the Graveyard\'s stage tiles (the moon) 6-bit, as before')
parser.add_argument('--no-ptext216',action='store_true',help='v216: the combo digits, names and HUD labels as unpacked CELs (as before)')
parser.add_argument('--far-ext216',type=int,default=56,help='v216f: columns added to the Graveyard far hills at their right end (0: none)')
parser.add_argument('--no-far4216',action='store_true',help='v216: keep the Graveyard far layer\'s two 6-bit cells at 31 colours')
parser.add_argument('--no-farmirror215',action='store_true',help='v215: Graveyard far layer drawn left to right (as v214)')
parser.add_argument('--sel-adp4',action='store_true',help='v216: the select program keeps its ADP4 bank and 3 ADP4 voices (default: every select sound SDX2 on 4 SDX2 voices)')
parser.add_argument('--sel-sdx2',action='store_true',help='v215 test: the select screen\'s cursor sounds encoded SDX2 by 3DO\'s SquashSnd encoder (audio167_assets/SNDSEL215.BIN, tools/sdx2sound215.py); use it for every build of a disc')
parser.add_argument('--no-crop213',action='store_true',help='v213: build the Soul and the Bell Tower without the hidden-row crops')
parser.add_argument('--queue-v212',action='store_true',help='v214: keep v163/v212\'s single cel queue instead of one queue per ordering table')
parser.add_argument('--queue-v211',action='store_true',help='v212: the v211 queue walk (a scan for the used slots, then every slot in range)')
parser.add_argument('--blood-v209',action='store_true',help='v210: the v209 blood path (every drop through the general pool and palette references)')
parser.add_argument('--sound-ramp-always',action='store_true',help='v209: the v204-v208 sound starts (a gain ramp on every reused voice, two stops)')
parser.add_argument('--lock-back',action='store_true',help='Soul Chamber: lock the back columns and monks at the round-start position (one layer, occlusion strips)')
parser.add_argument('--rubble',choices=['full','half','light','none'],default=None,help='knock-through rubble from the hole in the upper floor (Bank, Subway, Soul; full = the original 26 pieces; half 14; light 8, the default; none)')
parser.add_argument('--unlock-far',action='store_true',help='Rooftop: keep the far city as its own scrolling layer (since v181 it is merged into the static backdrop by default)')
parser.add_argument('--lock-mid',action='store_true',help='v177 Bell Tower: lock the mid wall, back wall and moon at the round-start camera (visual change)')
parser.add_argument('--lock-front',action='store_true',help='v178 Bell Tower: lock the fore wall, mid ropes and mid wall at the round-start camera (visual change)')
parser.add_argument('--knock-through',action='store_true',help='Soul Chamber: keep the uppercut into the Balcony (needs the Balcony stage, not ported yet)')
parser.add_argument('--papers',type=int,default=None,help='Bridge / Street: blowing papers and leaves (the original 14; default 4)')
parser.add_argument('--arena-extra',type=int,default=0)
parser.add_argument('--verify-stage',action='store_true')
parser.add_argument('--memory-sample',type=int,default=1,help='sample free memory every N presentations (1 = every frame, as v163)')
parser.add_argument('--shadow-solid',action='store_true',help='v207 option (visual change): fighter shadows drawn as one solid dark colour instead of see-through (as MK2 and SF2 do)')
parser.add_argument('--hud-opaque',action='store_true',help='v207 option (visual change): the half-transparent HUD pieces (health-bar backing) drawn solid')
parser.add_argument('--vclip',action='store_true',help='(default, except the Graveyard) v208: draw scenery cells from their first visible row (lossless)')
parser.add_argument('--no-vclip',action='store_true',help='v208: draw scenery cells whole (as v207)')
parser.add_argument('--shadow-blend',action='store_true',help='v208: see-through fighter shadows (as v207; the default is now solid)')
parser.add_argument('--hud-blend',action='store_true',help='v208: half-transparent health-bar backing (as v207; the default is now solid)')
parser.add_argument('--floor-rows',action='store_true',help='the floor as runs of unsheared rows only (as v207)')
parser.add_argument('--one-button',action='store_true',help='v249: test discs: the one-button finishers, with their line in the pause menu (they came with --fps-clock before)')
parser.add_argument('--fps-clock',action='store_true',help='v206: debug: the round clock shows frames drawn per second (hardware tests; tiny, fits release builds)')
parser.add_argument('--release-meter',action='store_true',help='v206: a release build that keeps the small FPS meter (frames and game updates per second), for hardware tests')
parser.add_argument('--release',action='store_true',help='playable build: no FPS meter or phase timing (RT_FPS off), memory sampled every 32 frames')
parser.add_argument('--floor-shear',action='store_true',help='the floor as sheared bands only (as v208 to v236)')
parser.add_argument('--floor-6bit',action='store_true',help='v207: keep the Graveyard floor at 6 bits (the default is now 4-bit)')
parser.add_argument('--floor-4bit',action='store_true',help='test: Graveyard floor as 4-bit rows (ARTGRAV164)')
parser.add_argument('--cull-force-patch',action='store_true',help='test: draw every v165 patch CEL (the trimmed cells plus patches must match --no-cull)')
parser.add_argument('--no-pal166',action='store_true',help='v165 scenery palettes: rebuild every entry and every background chain on each fade step')
parser.add_argument('--pal166-check',action='store_true',help='test: compare every v166 palette entry with the generic computation')
parser.add_argument('--no-floor-cache',action='store_true',help='rebuild the floor row CELs every frame (v165 behaviour)')
parser.add_argument('--no-hud166',action='store_true',help='rebuild the whole cached HUD chain when a bar length changes (v165 behaviour)')
parser.add_argument('--zas',default='1',help='struct alignment for the game code (armcc -zas); 1 as before')
parser.add_argument('--allow-unaligned',action='store_true',help='v205 and earlier: let the compiler use unaligned LDR (crashes a real 3DO; for comparisons only)')
parser.add_argument('--no-vdl-fade',action='store_true',help='fade every palette in software (v165 behaviour) instead of through the display colour table')
parser.add_argument('--no-cull',action='store_true',help='draw the full scenery cells (v164 banks) instead of the v165 culled ones')
parser.add_argument('--text-4bit',action='store_true',help='v163 4-bit announcement/combo/name CELs instead of 1-bit text')
args=parser.parse_args()
if args.stage=='temple' and not args.temple_plain and not args.lock_mid:args.lock_back=args.bg_sport=args.pin_back=True   # v197: the accepted Temple
args.sound=not args.no_sound and not args.audio_probe
if not (args.cached and args.fast_keys):parser.error('This Graveyard prototype requires --cached --fast-keys')
tag=args.variant+('_cached' if args.cached else '_base')+'_'+args.meter
if args.full_background:tag+='_fullbg'
if args.fast:tag+='_fast'
if args.fast_keys:tag+='_keys'
if args.hide_blood:tag+='_noblood'
if args.hide_combo:tag+='_nocombo'
if args.steady_far:tag+='_steady'
if args.pad_seed!=0xACE1:tag+='_seed%04x'%args.pad_seed
if args.hide_announce:tag+='_notext'
if args.text_timing:tag+='_timing'
if args.palette_fast:tag+='_palf'
if args.palette_probe:tag+='_palprobe'
if args.dedup_palette:tag+='_dedup'
if args.normalize_fades:tag+='_normal'
if args.blood_fast:tag+='_blood'
if args.verify_palette:tag+='_verify'
tag+='_'+args.fighters+'_'+args.row_end
if args.row_check:tag+='_oracle'
tag+='_'+args.combat_bank
if args.defer_fixture:tag+='_defercheck'
if args.defer_fixture and args.combat_bank!='combat':parser.error('--defer-fixture requires combat banks')
if args.arena_extra:tag+='_reserve'+str(args.arena_extra)
tag+='_far'+args.far_mode
if args.verify_coded:tag+='_codecheck'
if args.hud_profile:tag+='_hudprof'
if args.verify_hud:tag+='_hudcheck'
if args.verify_frames:tag+='_fc'
if args.full_hud:tag+='_fullhud'
if args.retain_raw_ui:tag+='_rawui'
if args.force_toasty:tag+='_toasty'
if args.verify_stage:tag+='_verifybg'
if args.verify_mixed_only:tag+='_mixedonly'
if args.verify_ui_only:tag+='_uionly'
if args.fade_bench:tag+='_fadebench'
if args.legacy_fades:tag+='_legacyfade'
if args.hide_shadows:tag+='_noshadow'
if args.original_bars:tag+='_oldbars'
if args.sport_base:tag+='_sportbase'
if args.legacy_pools:tag+='_oldpools'
if args.verify_pools:tag+='_poolcheck'
if args.resident_legacy:tag+='_residentlegacy'
if args.verify_gameplay:tag+='_gpcheck'
if args.long_record:tag+='_lr'
if args.legacy_gameplay:tag+='_og'
if args.compat_submit:tag+='_compat163'
if args.verify_submit:tag+='_q'
if args.audio_budget_check:tag+='_audiobudget'
if args.audio_probe:tag+='_audio167'
if args.sound:tag+='_snd167'
if args.wind_sfx:tag+='_windsfx'
if args.ps1_music:tag+='_ps1music'
if args.legacy_scratch:tag+='_oldscratch'
if args.engine_opt!='balanced':tag+='_opt'+args.engine_opt
if args.text_4bit:tag+='_text4'
if args.text_1bit:tag+='_text1'
if args.stage=='graveyard' and not args.floor_6bit:args.floor_4bit=True   # v207: the Graveyard's 4-bit floor (memory; the user's call)
if args.floor_4bit:tag+='_floor4'
if args.no_cull:tag+='_nocull'
if args.stage=='bridge':tag+='_bridge'
if args.stage=='tower':tag+='_tower'
if args.stage=='nowall':tag+='_nowall'
# v181 defaults: the Rooftop's far city merged into the backdrop, light knock-through rubble
if args.stage in ('bank','roof'):
    if args.unlock_far and args.lock_back:parser.error("--unlock-far and --lock-back together")
    if (args.stage=='roof' or args.knock_through) and not args.unlock_far:args.lock_back=True
    if args.rubble is None:args.rubble='light' if (args.stage in ('bank','soul') and args.knock_through) else 'full'
elif args.unlock_far:parser.error("--unlock-far is a Rooftop option")
# v182: the Subway knock-through throws light rubble (its Street bank holds only the small and medium rocks)
if args.stage=='street' and args.papers is None:args.papers=4   # v183: 4 blowing papers on the Street (your call, as on the Bridge)
if args.stage=='subway' and args.knock_through:
    if args.papers is None:args.papers=4   # v182: the Street rounds after the knock-through only fit with 4 papers (14: out of memory)
    if args.rubble is None:args.rubble='light'
    if args.rubble not in ('light','none'):parser.error('--stage subway --knock-through: --rubble light or none')
if args.rubble is None:args.rubble='light' if (args.stage=='soul' and args.knock_through) else 'full'   # v188: the Soul -> Balcony hole too
if args.stage in ('bank','roof'):tag+='_'+args.stage+('_knock' if args.knock_through else '')+('_lockfar' if args.lock_back else '')+('' if args.rubble=='full' else '_rubble'+args.rubble)
if args.stage in ('subway','street'):tag+='_'+args.stage+('_knock' if args.knock_through else '')+('' if args.rubble in ('full','light') else '_rubble'+args.rubble)+('_papers%d'%args.papers if args.papers not in (None,14) else '')
if args.stage=='pit':tag+='_pit'
if args.stage=='portal':tag+='_portal'
if args.stage=='kahn':tag+='_kahn'
if args.stage=='temple':tag+='_temple'+('_lockmid' if args.lock_mid else '_lock' if args.lock_back else '')
if args.stage=='bell':tag+='_bell'+('_lockfront' if args.lock_front else '_lockmid' if args.lock_mid else '_lock' if args.lock_back else '')
if args.stage=='soul':tag+='_soul'+('_lock' if args.lock_back else '')+('_knock' if args.knock_through else '')+('_rubble'+args.rubble if args.knock_through and args.rubble!='light' else '')
if args.floor_shear:tag+='_shear'
if args.release and args.memory_sample==1:args.memory_sample=32   # release: no meter, sparse memory sampling
if args.memory_sample!=1:tag+='_mem%d'%args.memory_sample
if args.release:tag+='_release'
if args.verify_submit:tag=tag.replace('_cached','_c').replace('_fast_keys','_fk')
sdk,compiler,assets,out=map(P.resolve,(args.sdk,args.compiler,args.assets,args.output))
root=P(__file__).resolve().parents[1]
os.chdir(root)
out.mkdir(exist_ok=True,parents=True)
obj=out/"objects"/tag
obj.mkdir(exist_ok=True,parents=True)
logs=obj/"logs"; logs.mkdir(exist_ok=True)
tool=sdk/"bin/tools/win"
def run(name, command):
    proc=subprocess.run([str(a) for a in command],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    (logs/(name+".log")).write_bytes(proc.stdout)
    if proc.returncode:
        msg=proc.stdout.decode(errors="replace")
        errors=[s for s in msg.splitlines() if "error" in s.lower() or "undefined" in s.lower()]
        raise RuntimeError(name+" failed ("+str(proc.returncode)+")\n"+"\n".join(errors[:20] or msg.splitlines()[-10:]))
    return proc.stdout
defs=["-DRT_FPS","-DRT_KANO_NOOB","-DRT44_NATIVE_EFFECTS","-DRT45_NATIVE_HUD","-DRT46_NATIVE_SPRITES","-DRT47_PERSISTENT_HUD","-DRT48_NATIVE_COMBO"]
defs+=["-DRT52_STATIC_ANNOUNCE","-DRT53_FIXED_TEXT","-DRT54_NATIVE_BLOOD","-DRT55_TWO_BIT","-DRT56_FIXED_FLOOR","-DRT56_SHEAR"]
defs+=["-DRT59_NATIVE"]
defs += ["-DRT60_NATIVE"]
if not args.text_4bit:defs += ["-DRT164_MONO_TEXT"]
if not args.text_4bit and not args.text_1bit:defs += ["-DRT187_AA_TEXT"]   # v187: the arcade's antialiased edges, 2-bit (rt/native_text187_data.h)
if not args.no_ptext216 and not args.text_4bit and not args.text_1bit:defs += ['-DRT216_PTEXT']   # v216: the combo digits, names and labels as packed CELs
if args.floor_4bit:defs += ["-DRT164_FLOOR4"]
gtile4=args.stage=='graveyard' and args.floor_4bit and args.far_mode=='shared' and not args.no_cull and not args.no_gtile4216
if gtile4:defs += ['-DRT216_GTILE4','-DRT216_TILE4']   # v216k (the user's call): the Graveyard's moon and other stage tiles 4-bit
args.finish216=not args.no_finish216 and not args.selprog
if args.finish216:defs += ['-DRT216_FINISH','-DRT216_DEFERRED']   # v216: "Finish him" and the fatalities (finish216_assets)
defs += ['-DRT216_STAGES','-DRT216_STAGE_'+args.stage.upper()]   # v216: code for one arena's stage fatality only (src/mkreact.c)
if args.stage=="bridge" and not args.floor_4bit:defs += ["-DRT164_FLOOR4"]   # v215: the Bridge bank (grave_assets/ARTBRIG168.BIN) carries a 4-bit floor (make_stage168.py with MK3_FLOOR4=1; 4-bit floors are the user's call, approved)
if args.stage=="subway" and args.knock_through and not args.floor_4bit:defs += ["-DRT164_FLOOR4"]
if args.stage=="soul" and args.knock_through and not args.floor_4bit:defs += ["-DRT164_FLOOR4"]
if args.stage in ("bell","temple") and not args.floor_4bit:defs += ["-DRT164_FLOOR4"]   # v216i: the Bell Tower and Temple banks carry 4-bit floors (the user's call)
if args.stage=="tower" and not args.floor_4bit:defs += ["-DRT164_FLOOR4"]   # v216e: ARTBALC172 carries a 4-bit floor (shared with the Soul knock-through)   # v216: the Soul knock-through bank carries a 4-bit floor (the user's call)   # v207: the knock-through banks carry 4-bit floors (visual change, the user's call)
if not args.no_cull and args.stage=='graveyard':defs += ["-DRT165_CULL"]
if not args.no_pal166:defs += ["-DRT166_PALETTES"]
else:tag+="_nopal166"
if not args.no_floor_cache:defs += ["-DRT166_FLOOR_CACHE"]
else:tag+="_nofloorcache"
if not args.no_hud166:defs += ["-DRT166_HUD","-DRT166_BLOOD"]
else:tag+="_nohud166"
if not args.no_vdl_fade:defs += ["-DRT166_VDL"]
else:tag+="_novdl"
if args.pal166_check:defs += ["-DRT166_CHECK"];tag+="_palcheck"
if args.cull_force_patch:defs += ["-DRT165_FORCE_PATCH"];tag+="_patch"
if args.floor_rows and not args.floor_shear:defs.remove("-DRT56_SHEAR");defs+=["-DRT164_FAST_ROWS"]   # v208: sheared floor bands are the default (one CEL for up to 75 rows: the FZ-1 pays about 24 us a CEL)
elif not args.floor_shear and not args.selprog:defs+=['-DRT164_FAST_ROWS','-DRT237_FLOOR']   # v237: both ways in the program; the game times them once and keeps the faster (rt/rt_floor56.inc); --floor-rows, --floor-shear: one way only
if args.memory_sample!=1:defs+=["-DRT164_MEMORY_SAMPLE=%d"%args.memory_sample]
if args.release and not args.release_meter:defs.remove("-DRT_FPS");defs+=["-DRT74_OFF"]
if args.one_button:defs+=["-DRT249_ONEBUTTON"]
if args.fps_clock:defs+=["-DRT206_FPSCLOCK"]
if not args.sound_ramp_always:defs+=["-DRT209_QUIET"]
if not args.blood_v209:defs+=["-DRT210_BLOOD"]
defs+=["-DRT211_SNDCLOCK"]
if not args.queue_v211:defs+=["-DRT212_QFAST"]
if not args.queue_v211 and not args.queue_v212:defs+=["-DRT214_QTAB"]
if args.stage in ('soul',) and not args.no_crop213:args.crop213=True   # v216i: not the Bell Tower any more (its tables took 20 KB; the user's call)   # v213: the arenas whose crops pay (tools/k213_config.json; v215: on the Bridge they cost 1 FPS: 54.45 -> 53.41)
if args.crop213:defs+=["-DRT213_CROP"]
# v216 (the user's call): the select program plays every sound SDX2 (its bank, audio167_assets/sdx2_216/SNDSEL.BIN, is
# all SDX2) on 4 SDX2 voices, no ADP4 decoder, stereo music; --sel-adp4 keeps the old bank and 3 ADP4 voices
if args.selprog and not args.sel_adp4:defs+=["-DRT215_SDX2","-DS216_ADPV=0","-DS216_SDXV=4"]
elif args.sel_sdx2 and args.selprog:defs+=["-DRT215_SDX2"]   # v215 test: the select program plays SDX2 sounds on an extra voice
if args.stage=="graveyard" and args.far_mode=="shared" and not args.no_farmirror215:defs+=["-DRT215_FARMIRROR"]   # v215: mirrored far cells (the bank step below)
if not args.no_asm216:defs+=['-DRT216_ASM','-DRT216_WALK']   # v216: assembly routines
if args.q216:defs+=['-DRT216_QASM']
# v216 (the user's call): fight programs play mono music, which frees a voice for SDX2 sounds and 16 KiB of ring
mono216=not args.stereo_music216 and not args.selprog and not args.ps1_music and not args.wind_sfx
if mono216:defs+=['-DRT215_SDX2','-DS216_ADPV=3','-DS216_SDXV=1','-DS216_MONO','-DRT218_SDXFIRST']   # v218: the SDX2 voice loads first (an FZ-1 garbled the third ADP4 voice otherwise)
roster225=mono216 or args.selprog   # v225: more than two fighters; the fight loads its two fighters' sounds (tools/fighter_snd225.py)
if roster225:defs+=['-DRT225_ROSTER']
if roster225 and not args.keep_screens225:defs+=['-DRT225_LEAN']   # v225: no bosses, buy-ins, high scores, endings, kombat kodes or hidden game: nothing in this port reaches them
if args.sound_check218:defs+=['-DRT218_SOUNDCHECK']
if args.stage=='graveyard' and args.far_mode=='shared' and args.far_ext216>0:defs+=['-DGRAVE139_CELLS=4']
if args.alsc215:defs+=["-DRT215_ALSC"]   # v215: line super clipping (CCB_ALSC) on the shared CEL flags; A while paused on --fps-clock discs
if (args.vclip or args.stage!="graveyard") and not args.no_vclip:defs+=["-DRT208_VCLIP"]   # v208: the Graveyard's patch CELs disagree in 3 frames; it gains nothing
if (args.shadow_solid or not args.shadow_blend):defs+=["-DRT207_SHADOW_SOLID"]   # v208: the default (the user's call)
if (args.hud_opaque or not args.hud_blend):defs+=["-DRT207_HUD_OPAQUE"]   # v208: the default (the user's call)
if not args.compat_submit:defs += ["-DRT163_NATIVE_SUBMIT"]
if args.verify_submit:defs += ["-DRT43_QUEUE_CHECK"]
if not args.legacy_gameplay:defs += ["-DRT161_GAMEPLAY"]
if args.long_record:defs += ["-DRT_REC_CAPACITY=16384"]
if args.verify_gameplay:defs += ["-DRT161_CHECK"]
if not args.legacy_scratch:defs += ['-DRT157_SCRATCH']
if args.audio_budget_check:defs += ['-DRT160_AUDIO_BUDGET']
if args.sound:defs += ['-DRT167_SOUND']
if args.wind_sfx:defs += ['-DRT189_WIND_SFX']
if args.ps1_music:defs += ['-DRT190_PS1_MUSIC']
if args.audio_probe:
  _ap=[int(x) for x in args.audio_probe.split(',')[:4]]
  defs += ['-DRT167_AUDIO_PROBE','-DRT167_SFX_BYTES=%d'%_ap[0],'-DRT167_MUSIC_BYTES=%d'%_ap[1],'-DRT167_VOICES=%d'%_ap[2],'-DRT167_RETRIGGER=%d'%_ap[3]]
  _ap0=args.audio_probe.split(',')
  if len(_ap0)>4:defs+=['-DRT167_VOICE_SEL=%d'%int(_ap0[4])]
  if len(_ap0)>5:defs+=['-DRT167_MUSIC_SEL=%d'%int(_ap0[5])]
  if len(_ap0)>7:defs+=['-DRT167_VOICE2_SEL=%d'%int(_ap0[6]),'-DRT167_VOICE1_N=%d'%int(_ap0[7])]
if not args.legacy_pools:defs += ["-DRT156_POOLS"]
if args.verify_pools:defs += ["-DRT156_CHECK"]
if not args.original_bars:defs += ["-DRT151_TINY_BARS"]
if args.sport_base:defs += ["-DRT151_SPORT_BASE","-DRT_DOUBLE"]
if args.bg_sport:defs += ["-DRT196_BGLOCK"]
if args.pin_back:defs += ["-DRT196_PINY"];tag+='_pinback'
if args.bg_sport:tag+='_bgsport'
defs += ["-DRT61_CODED_METER"]
defs += ["-DRT63_FIGHTERS4"]
defs += ["-DRT122_GRAVE"]
if args.stage=="bridge":defs += ["-DRT168_BRIDGE","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=bridge_anims","-DRT168_ANIMS_END=bridge_module"]
if args.stage=="soul" and not args.knock_through:defs += ["-DRT170_NO_THRU"]
if args.stage=="soul" and args.knock_through:
    if args.lock_back:parser.error("--knock-through with --lock-back is not supported yet")
    # v172: the Balcony bank replaces the Soul's at the uppercut; both stages' anims draw from stage tiles
    defs += ["-DRT172_KNOCK","-DRT168_ANIMS2=tower_anims"]
if args.stage in ("soul","bell","temple") and args.lock_back:defs += ["-DRT171_LOCK"]
# v179: --lock-back on the Rooftop (alone or after the Bank knock-through) bakes the far city into the static backdrop
if args.stage in ("bank","roof") and args.lock_back:
    if args.stage=="bank" and not args.knock_through:parser.error("--lock-back applies to the Rooftop (--stage roof, or --stage bank --knock-through)")
    defs += ["-DRT179_LOCK"]
if args.rubble!='full':
    if not (args.stage in ("bank","subway","soul") and args.knock_through):parser.error("--rubble is a knock-through option (Bank, Subway, Soul)")
    defs += ["-DRT179_RUBBLE=%d"%{'half':2,'light':1,'none':0}[args.rubble]]
if args.lock_front:
    if args.stage!="bell":parser.error("--lock-front is a Bell Tower option")
    defs += ["-DRT171_LOCK","-DRT177_LOCKF"]
if args.lock_mid:
    if args.stage not in ("bell","temple"):parser.error("--lock-mid is a Bell Tower / Temple option")
    defs += ["-DRT171_LOCK","-DRT177_LOCK3"]
if args.stage=="nowall":defs += ["-DRT200_NOWALL"]
if args.stage in ("tower","nowall"):defs += ["-DRT172_TOWER","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=tower_anims","-DRT168_ANIMS_END=soul_module"]
# v179: the Bank and the Rooftop (one texture level, LVL_CITY); the knock-through is off on its own builds
if args.stage=="bank" and args.knock_through:
    # v179: the Rooftop bank replaces the Bank's at the uppercut (as the Soul Chamber -> Balcony)
    defs += ["-DRT179_KNOCK","-DRT172_KNOCK","-DRT179_BANK","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=bank_anims","-DRT168_ANIMS_END=roof_module","-DRT168_ANIMS2=city_anims"]
elif args.stage=="bank":defs += ["-DRT179_BANK","-DRT179_NO_THRU","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=bank_anims","-DRT168_ANIMS_END=city_anims"]
# v182: the Subway and the Street (one level, LVL_SUBWAY_STREET; one anim table)
if args.stage=="subway" and args.knock_through:
    # v182: the Street bank replaces the Subway's at the uppercut (as the Bank -> Rooftop)
    defs += ["-DRT182_KNOCK","-DRT172_KNOCK","-DRT182_SUBWAY","-DRT182_OBJPLANES","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=street_anims","-DRT168_ANIMS_END=subway_module"]
if args.stage=="subway" and not args.knock_through:defs += ["-DRT182_SUBWAY","-DRT182_OBJPLANES","-DRT182_NO_THRU","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=street_anims","-DRT168_ANIMS_END=subway_module"]
if args.stage=="street":defs += ["-DRT182_STREET","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=street_anims","-DRT168_ANIMS_END=subway_module"]
if args.stage=="roof":defs += ["-DRT179_ROOF","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=city_anims","-DRT168_ANIMS_END=roof_module"]
if args.stage=="pit":defs += ["-DRT198_PIT","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=pit_anims","-DRT168_ANIMS_END=pit_module"]
if args.pit4:
    if args.stage!="pit":parser.error("--pit4 is a Pit option")
    defs+=["-DRT201_PIT4"];tag+="_pit4"
if args.stage=="portal":defs += ["-DRT199_PORTAL","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=portal_anims","-DRT168_ANIMS_END=portal_module"]
if args.stage=="kahn":defs += ["-DRT245_KAHN","-DRT168_VHINT"]   # v245: no animations: no stage tiles
if args.stage=="temple":defs += ["-DRT193_TEMPLE","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=temple_anims","-DRT168_ANIMS_END=temple_module"]
if args.stage=="bell":defs += ["-DRT216_TILE4"]   # v216i: the tower picture's tiles are 4-bit
if args.stage=="bell":defs += ["-DRT176_BELL","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=bell_anims","-DRT168_ANIMS_END=bell_module"]
if args.stage=="soul":defs += ["-DRT170_SOUL","-DRT168_VHINT","-DRT168_TILES","-DRT168_ANIMS=soul_anims","-DRT168_ANIMS_END=soul_module"]
if not args.retain_raw_ui:defs += ["-DRT140_NATIVE_FILES"]
if args.hud_profile:defs += ["-DRT147_TIMING"]
if args.verify_hud:defs += ["-DRT47_CHECK"]
defs += ['-D'+d for d in args.define]
if args.stage=='bridge' and args.papers is None:args.papers=4
if args.stage=='bridge' and args.papers!=14 and not any(d.startswith('RT168_PAPERS') for d in args.define):defs += ['-DRT168_PAPERS=%d'%args.papers]
# v182: the Street's papers (and the Street rounds of the Subway knock-through)
if args.stage in ('street','subway') and args.papers is not None and args.papers!=14:defs += ['-DRT182_PAPERS=%d'%args.papers]
if args.verify_frames:defs += ["-DRT41_COMPARE","-DRT147_SNAPSHOT"]
if args.full_hud:defs += ["-DRT147_FULLHUD"]
if args.verify_coded:defs += ["-DRT143_CHECK"]
if args.verify_ui_only:defs += ["-DRT143_UI_ONLY"]
if args.force_toasty:defs += ["-DRT60_FORCE_TOASTY"]
if args.far_mode=="static":defs += ["-DRT139_STATIC"]
if not args.legacy_fades:defs += ["-DRT138_FAST_FADES"]
if args.fade_bench:defs += ["-DRT138_FADE_BENCH"]
if args.verify_mixed_only:defs += ["-DRT138_MIXED_ONLY"]
if not args.hide_shadows:defs += ["-DRT138_SHADOWS"]

defs += ["-DRT66_CULL"]
if args.verify_stage:defs += ["-DRT67_CACHE"]
if args.variant.endswith("_clip"):defs += ["-DRT68_LINECLIP"]
defs += ["-DRT68_KEY"]
if args.variant.endswith("_occ"):defs += ["-DRT68_OCCLUDE"]
defs += ["-DRT68_NATIVE_BG"]

if args.variant.endswith("double_control"):defs += ["-DRT67_FRAME"]

if args.variant=="check_layer":defs += ["-DRT_REC","-DRT41_COMPARE","-DRT67_VERIFY"]
if args.variant=="check_native":defs += ["-DRT_REC","-DRT41_COMPARE","-DRT67_VERIFY"]
if args.variant.startswith("idle_"):defs += ["-DRT_REC","-DRT63_BENCH","-DRT_P2_IDLE","-DRT67_IDLE"]
if args.variant.startswith("pan_"):defs += ["-DRT_REC","-DRT41_COMPARE","-DRT67_PAN"]
if args.variant=="pan_native":defs += ["-DRT67_VERIFY"]
if args.variant.startswith("fatal_"):defs += ["-DRT_REC","-DRT41_COMPARE","-DRT65_FORCE_FATAL","-DRT61_MEMORY"]
if args.variant=="lifecycle":defs += ["-DRT_REC","-DRT41_COMPARE","-DRT65_LIFECYCLE","-DRT61_MEMORY"]
if args.variant=="missing":defs += ["-DRT_REC","-DRT41_COMPARE","-DRT65_FORCE_FATAL","-DRT61_MEMORY"]
if args.variant.startswith("bench_"):defs += ["-DRT_REC","-DRT63_BENCH"]
if args.variant=="strict":defs += ["-DRT57_AUDIT","-DRT57_STRICT","-DRT45_NO_METER","-DRT66_CHECK"]
if args.variant.startswith("test_"):defs += ["-DRT_REC","-DRT41_COMPARE"]
if args.variant.startswith("profile_"):defs += ["-DRT61_MEMORY"]

if args.cached:defs += ['-DRT72_STAGE']
if args.cached and args.variant in ('check_native','pan_native'):defs += ['-DRT72_VERIFY']
if args.meter=='small':defs += ['-DRT74_SMALL']
if args.meter=='off':defs += ['-DRT74_OFF']
if args.fast:defs += ['-DRT75_FAST']
if args.fast_keys:defs += ['-DRT75_KEYS']
if args.hide_blood:defs+=['-DRT49_HIDE_BLOOD']
if args.hide_combo:defs+=['-DRT48_HIDE_COMBO']
if args.steady_far:defs+=['-DRT85_STEADY_FAR']
if args.pad_seed!=0xACE1:defs+=['-DRT86_PAD_SEED='+str(args.pad_seed)]
if args.hide_announce:defs+=['-DRT50_HIDE_ANNOUNCE']
if args.text_timing:defs+=['-DRT52_TIMING','-DRT48_TIMING']
if args.palette_fast:defs+=['-DRT87_FADE_MEMO','-DRT87_ZERO']
if args.palette_probe:defs+=['-DRT87_PROBE']
if args.dedup_palette:defs+=['-DRT87_DEDUP']
if args.normalize_fades:defs+=['-DRT89_NORMAL']
if args.blood_fast:defs+=['-DRT90_BLOOD']
if args.verify_palette:defs+=['-DRT89_CHECK']
if args.variant=='check_native':defs+=['-DRT89_CHECK','-DRT54_CHECK','-DRT48_CHECK','-DRT52_CHECK']
sys.path.insert(0,str(P(__file__).resolve().parent))
import roster225 as r225,who228
_a,_b=args.fighters.split('-');_b=_a if _b=='mirror' else _b
p1,p2=r225.FT[_a],r225.FT[_b]
import groups228
programs228=groups228.programs(args.programs=='noob',args.boss if args.programs=='boss' else None) if args.programs else []
names228=['MK3FIG%d'%k for k in range(len(programs228))]
if args.boss and args.programs=='all':   # v244
    b244=groups228.programs(boss=args.boss);programs228+=b244;names228+=['MK3BOS%d'%k for k in range(len(b244))]
if programs228 and args.exact:
    for q in (open(args.exact).read().split() if os.path.exists(args.exact) else args.exact.split(',')):
        a,b=sorted(q.split('-'),key=lambda f:who228.WHO[f].ft);programs228.append((a,b));names228.append('MK3X%x%x'%(who228.WHO[a].ft,who228.WHO[b].ft))
roster228=tuple(args.roster.split(',')) if args.roster else programs228[0] if programs228 else () if args.selprog else r225.ROSTER if args.fightprog else tuple(dict.fromkeys((_a,_b)))
defs+=['-DS228_LATER=%d'%dict(street=64512,subway=55296,bank=54272,roof=55296,tower=54272,bridge=64512,soul=49152,bell=49152,temple=69632,pit=55296,portal=53248,kahn=53248,graveyard=90112,nowall=64512)[args.stage]]   # v228: measured, work/direct228.py
defs+=['-DRT228_HAS_'+f.upper() for f in (r225.ALL[:15] if programs228 else roster228) if f in r225.ALL] if args.variant.startswith('bench') else []   # the forced-move test
assert all(f in r225.ALL for f in roster228),roster228
defs+=['-DRT109_P1='+str(p1),'-DRT109_P2='+str(p2),'-DRT61_MEMORY']
if args.selprog:args.psel=True;defs+=['-DRT201_SELPROG','-DRT196_BGLOCK','-DBG196_ROWS=240']   # v202: the still select picture baked into VRAM, put in each frame by SPORT
if args.fightprog:
    if args.psel:parser.error('--fightprog: the fight program has no select screen (it is MK3SEL)')
    defs+=['-DRT201_FIGHT']
if args.psel:
    defs+=['-DRT201_PSEL']
    if '-DRT164_LEGACY_TEXT_BODY' not in defs:defs+=['-DRT164_LEGACY_TEXT_BODY']   # the select screen's text (font 15, arena name)
    # v201: the select screen's bank and the arena's switch at runtime, so the arena's bank constants
    # come from its descriptor (rt/<stage>_desc.h), as in the knock-through builds (rt_gpu.c)
    if not any(d in defs for d in ('-DRT172_KNOCK',)):
        D=lambda x:('-D'+x) in defs
        chain=[('RT182_SUBWAY','subw182'),('RT182_STREET','strt182'),('RT179_BANK','bank179'),
               ('RT179_ROOF RT179_LOCK','roof179l'),('RT179_ROOF','roof179'),('RT199_PORTAL','port199'),('RT198_PIT',None),
               ('RT193_TEMPLE RT177_LOCK3','temp195l3'),('RT193_TEMPLE RT171_LOCK','temp194l'),('RT193_TEMPLE','temp193'),
               ('RT176_BELL RT177_LOCKF','bell177f'),('RT176_BELL RT177_LOCK3','bell177l3'),('RT176_BELL RT171_LOCK','bell177l'),('RT176_BELL','bell176'),
               ('RT200_NOWALL','nowl200'),('RT172_TOWER','balc172'),('RT170_SOUL RT171_LOCK','soul171l'),('RT170_SOUL','soul170'),
               ('RT168_BRIDGE','bridge168'),('',None)]
        bank=next(b for c,b in chain if all(D(x) for x in c.split()))
        if not bank or not (root/'rt'/(bank+'_desc.h')).exists():
            parser.error('--psel: the %s build has no runtime bank descriptor yet (the Graveyard and the Pit carry extra bank data)'%args.stage)
        import re as _re
        dv=[int(x) for x in _re.search(r'=\{(\d+),(\d+),(\d+),',(root/'rt'/(bank+'_desc.h')).read_text()).groups()]
        pv=[int(x) for x in _re.search(r'=\{(\d+),(\d+),(\d+),',(root/'rt/psel201_desc.h').read_text()).groups()]
        defs+=['-DSTAGE201_DESC='+bank+'_desc','-DSTAGE201_DESC_H="%s_desc.h"'%bank,
               '-DSTAGE201_TILES_CAP=%d'%max(dv[0],pv[0]),'-DSTAGE201_GROUPS_CAP=%d'%max(dv[1],pv[1]),'-DSTAGE201_PALS_CAP=%d'%max(dv[2],pv[2])]
        _m=[_re.search(r'_PALSETS (\d+)',(root/'rt'/(x+'_desc.h')).read_text()) for x in (bank,'psel201')]
        if all(_m):defs+=['-DSTAGE201_PALSETS_CAP=%d'%max(int(x.group(1)) for x in _m)]   # v206
# v206: the knock-through builds' scenery capacities come from their two banks' descriptors (the
# banded banks of v206 have several times the cells of v205's), not from fixed numbers
if '-DRT172_KNOCK' in defs:
    import re as _re
    _pair=('subw182k','strt182k') if '-DRT182_KNOCK' in defs else ('bank179k','roof179l' if '-DRT179_LOCK' in defs else 'roof179') if '-DRT179_KNOCK' in defs else ('soul172k','balc172')
    _dv=[[int(x) for x in _re.search(r'=\{(\d+),(\d+),(\d+),',(root/'rt'/(b+'_desc.h')).read_text()).groups()] for b in _pair]
    _ps=[int(_re.search(r'_PALSETS (\d+)',(root/'rt'/(b+'_desc.h')).read_text()).group(1)) for b in _pair]
    defs+=['-DKNOCK_GROUPS_CAP=%d'%max(d[1] for d in _dv),'-DKNOCK_PALS_CAP=%d'%max(d[2] for d in _dv),'-DKNOCK_PALSETS_CAP=%d'%max(_ps)]
if args.row_check:defs+=['-DRT110_CHECK']
if args.combat_bank=='combat':defs+=['-DRT112_COMBAT']
if args.defer_fixture:defs+=['-DRT112_FIXTURE']
if args.arena_extra:defs+=['-DRT120_RESERVE='+str(args.arena_extra)]
if args.verify_stage:defs+=['-DRT67_VERIFY','-DRT72_VERIFY','-DRT56_CHECK','-DRT131_ORACLE']
# v206: -za1 (as in the devkit Makefile): no unaligned LDR. A real 3DO kills the program on one; emulators rotate.
flags=(("-zo -bigend -zi4" if args.allow_unaligned else "-zo -bigend -za1 -zi4")+" -zc -fpu none -arch 3 -apcs 3/32/nofp/swst/wide/softfp -O2 -zpno_check_stack -Wa -ecfpz").split()
if args.engine_opt!='balanced':flags+=['-O'+args.engine_opt]
skip=set("wessapi psxcdabs flicplay sonyrle psxsnd mkopt wessarc mkinit_orig".split())
cold160_overrides={};cold160_files=None
if not args.resident_legacy:
    sys.path.insert(0,str(root/'tools'))
    from make_cold160 import generate
    cold160_overrides,cold160_files,cold160_sizes=generate(root,obj)
    defs+=['-DRT160_COLD']
if roster225:   # v226: no fighter shows up as somebody else in a finisher (tools/check_roster226.py)
    sys.path.insert(0,str(root/'tools'));import check_roster226
    bad=[b for r in (programs228 or [roster228 or r225.ROSTER]) for b in check_roster226.problems(r,root=root)]
    if bad:raise SystemExit('roster check:'+chr(10)+chr(10).join(bad))
    subprocess.run([sys.executable,str(root/'tools'/'check_shared234.py'),'--quiet'],check=True)   # v234: every strike keeps its victim's reaction
tasks=[]
rosterdir=None
if roster225 and not args.keep_screens225:   # v225: absent fighters' table entries emptied (tools/roster225.py)
    import fix228
    rosterdir=obj/'roster225';rosterdir.mkdir(parents=True,exist_ok=True)
def program228(d,roster):   # v228: the headers that depend on a program's fighters: palette fixups, name and "wins" texts
    (d/'rt_fix_prog.h').write_text(fix228.text(roster))
    T=dict(indian='nightwolf',swat='stryker',lia='sindel',robo1='sektor',robo2='cyrax',tusk='kabal',shang='shangtsung')
    run('text187_'+d.name[-12:],[sys.executable,'tools/make_text187.py','--fighters',','.join(T.get(f,f) for f in (roster or ('subzero',))),'--out',d/'text187_prog.h'])
    run('text216_'+d.name[-12:],[sys.executable,'-I','tools/pack_text216.py',d/'text187_prog.h',d/'text216_prog.h'])
def compile_source(f,d=None,roster=None):   # d, roster: another program of this build (v228)
    o=d or obj;roster=roster or roster228
    if rosterdir and f.parent.name=='src' and f.stem in r225.FILES:
        t,k=r225.transform(f.stem,f.read_text(errors='surrogateescape'),roster);g=(d or rosterdir)/f.name;g.write_text(t,errors='surrogateescape');f=g
    sdk_headers=sdk/"include/3do"
    options=[*(["-I",d] if d else []),"-I",obj,"-I","rt","-I",sdk_headers,"-J",sdk_headers]
    if f.stem not in ("rt_gpu","rt_cels"):
        options=["-I","compat","-I","src"]+options+["-zas"+args.zas]
    return [compiler/"armcc.exe",*options,*flags,*defs,"-c",f,"-o",o/(f.stem+".o")]
if rosterdir:program228(obj,roster228)
for folder in ("src","rt"):
    for f in sorted(P(folder).glob("*.c")):
        if f.stem not in skip: tasks.append((f.stem,compile_source(f)))
for f in [*sorted(P("data").glob("*.s")),*sorted(P("rt").glob("*.s"))]:
    if f.stem.startswith("tex_"): continue
    if f.stem in ('rt_walk215','rt_asm216') and args.no_asm216: continue   # v216
    if f.stem=='rt_q216' and not args.q216: continue
    STAGE_DATA={'graveyard':'mkgrave122','bridge':'mkbrig','soul':'mksoul','tower':'mksoul','bell':'mkbell','bank':'mkcity','roof':'mkcity','subway':'mksbst','street':'mksbst','temple':'mktemp','pit':'mkpit','portal':'mkportal','nowall':'mksoul','kahn':'mkmock'}
    ALWAYS_DATA=set()   # v179 linked mkcity in every build; v182 dropped it for the Subway/Street, v184 for every arena but the Bank/Rooftop (program size)
    if f.stem=='mkpit' and args.stage!='pit':continue
    if f.stem=='mkportal' and args.stage!='portal':continue   # v199
    if f.stem=='mkpsel' and not args.psel:continue   # v201: the character select screen's data
    if f.stem in STAGE_DATA.values() and f.stem!=STAGE_DATA[args.stage] and f.stem not in ALWAYS_DATA:continue
    if f.stem=='placeholders':
        text=f.read_text();exports=set(__import__('re').findall(r'^\s*EXPORT\s+(\w+)',P('data/'+STAGE_DATA[args.stage]+'.s').read_text(),__import__('re').M))
        if args.psel:exports|=set(__import__('re').findall(r'^\s*EXPORT\s+(\w+)',P('data/mkpsel.s').read_text(),__import__('re').M))
        filtered=[];skip_label=False
        for line in text.splitlines(keepends=True):
            fields=line.split()
            if fields and fields[0]=='EXPORT' and fields[1] in exports:continue
            if line and not line[0].isspace():skip_label=line.split()[0] in exports
            if not skip_label:filtered.append(line)
        text=''.join(filtered);existing=set(__import__('re').findall(r'^\s*EXPORT\s+(\w+)',text,__import__('re').M))|exports
        oldexports=set()
        for old in ['data/mkpit.s']+['data/'+v+'.s' for k,v in STAGE_DATA.items() if v!=STAGE_DATA[args.stage] and v not in ALWAYS_DATA]:oldexports.update(__import__('re').findall(r'^\s*EXPORT\s+(\w+)',P(old).read_text(),__import__('re').M))
        extra=''.join('\tEXPORT\t'+n+'\n'+n+'\n\tDCD\t0\n' for n in sorted(oldexports-existing))
        generated=obj/'placeholders122.s';generated.write_text(text.replace('\tEND',extra+'\tEND'));f=generated
    name="data_mkpit" if f.stem=="mkpit64" else ("data_" if f.parent.name=="data" else "")+f.stem
    if f.stem in cold160_overrides:f=cold160_overrides[f.stem]
    if f.stem=='mknames':
        # v164: the 18 PSX name images (about 4 KiB) were linked only because they
        # shared an AREA with the combo/TOASTY headers. A separate AREA lets
        # armlink -remove drop them when only the native HUD is built.
        text=f.read_text();marker='\nname_anim_imgs\n'
        assert text.count(marker)==1
        text=text.replace(marker,'\n\tAREA\t|mknames_img164|, DATA, ALIGN=2\n\tALIGN\t4\nname_anim_imgs\n',1)
        generated=obj/'mknames164.s';generated.write_text(text);f=generated
    if f.stem=="mkscombo" and rosterdir:
        t,k=r225.split_moves(f.read_text());f=rosterdir/f.name;f.write_text(t)
    if f.stem=="mkstk" and not args.no_trimstk216:
        # v216: only Sub-Zero's and Kung Lao's strike tables (tools/trimstk216.py; about 4 KB for the finishers' code)
        trimmed=obj/"mkstk.s"
        run("trim_stk",[sys.executable,"-I","tools/trimstk216.py",f,trimmed,','.join(roster228 or ('subzero',))]);mkstk228=f
        f=trimmed
    if f.stem=="mksoul":
        trimmed=obj/"mksoul.s"; shutil.copyfile(f,trimmed)
        run("strip_floor",[sys.executable,"tools/stripdata.py",trimmed,"balcflrfin_FLR"])
        f=trimmed
    tasks.append((name,[compiler/"armasm.exe","-bigend","-apcs","3/32/nofp/swst",f,"-o",obj/(name+".o")]))
with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
    jobs=[pool.submit(run,name,cmd) for name,cmd in tasks]
    errors=[]
    for job in jobs:
        try: job.result()
        except RuntimeError as e: errors.append(str(e))
    if errors: sys.exit("\n".join(errors))
libraries="graphics input filesystem lib3do exampleslib operamath intmath string swi".split()
if args.audio_probe or args.sound:libraries.insert(0,"audio")
lib=sdk/"lib"
objects=sorted(obj/(name+".o") for name,_ in tasks)
print(f"compiled {len(objects)} objects",flush=True)
def link228(out,objs,tag=''):
    run("link"+tag,[compiler/"armlink.exe","-o",out/"LaunchMe","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals,unused","-symbols",out/"symbols.txt",lib/"3do/cstartup.o",*objs,*[lib/"3do"/(l+".lib") for l in libraries],lib/"community/libc.lib",lib/"3do/cpluslib.lib"])
link228(obj,objects)
def aif228(f):
    b=open(f,"rb").read();return sum(int.from_bytes(b[k:k+4],'big') for k in (0x14,0x18,0x20))
if programs228:   # v228: the other programs: only what depends on the fighters is compiled again
    names=[*[P('src')/(n+'.c') for n in r225.FILES if (P('src')/(n+'.c')).exists()],P('rt/rt_sys.c'),P('rt/rt_gpu.c')]
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        jobs=[]
        for k,ro in enumerate(programs228[1:],1):
            d=obj/('p%d'%k);d.mkdir(exist_ok=True);program228(d,ro)
            jobs+=[pool.submit(run,'%s_p%d'%(f.stem,k),compile_source(f,d,ro)) for f in names]
            run('trim_stk_p%d'%k,[sys.executable,'-I','tools/trimstk216.py',mkstk228,d/'mkstk.s',','.join(ro)])
            jobs.append(pool.submit(run,'mkstk_p%d'%k,[compiler/'armasm.exe','-bigend','-apcs','3/32/nofp/swst',d/'mkstk.s','-o',d/'data_mkstk.o']))
        errors=[]
        for job in jobs:
            try: job.result()
            except RuntimeError as e: errors.append(str(e))
        if errors: sys.exit('\n'.join(errors))
    for k,ro in enumerate(programs228[1:],1):
        d=obj/('p%d'%k);link228(d,[d/o.name if (d/o.name).exists() else o for o in objects],'_p%d'%k)
if programs228 and not args.variant.startswith('bench'):   # v244: rt/rt_gpu.c heap244_alloc: where that saves a program a page of memory
    # v252: and rt/rt_proc252.c: the process records (24 KB) too: whichever leaves the most memory free
    PAGE=32768;HEAP=10680;PROC=24320-140;pages=lambda z:(z+PAGE-1)//PAGE
    run('rt_proc252_heap',(lambda c:[c[0],'-DRT252_PROCHEAP',*c[1:-1],obj/'rt_proc252h.o'])(compile_source(P('rt/rt_proc252.c'))))
    made=set()
    def heap244(k):
        d=obj/('p%d'%k) if k else obj;z=aif228(d/'LaunchMe');plain=[d/o.name if (d/o.name).exists() else o for o in objects]
        cost=lambda t,p:pages(z-HEAP*t-PROC*p)*PAGE+HEAP*t+PROC*p
        best=sorted(((cost(t,p),t+p,t,p) for t in (0,1) for p in (0,1)));best=[x for x in best if x[0]<cost(0,0)-600]
        for _,_,t,p in best:
            objs=plain
            if t:
                h=obj/('h%d'%k);h.mkdir(exist_ok=True)
                if h not in made:
                    cmd=compile_source(P('rt/rt_gpu.c'),d if k else None,programs228[k]);cmd=[*cmd[:-1],h/'rt_gpu.o'];cmd.insert(1,'-DRT244_HEAP');run('rt_gpu_h%d'%k,cmd);made.add(h)
                objs=[h/o.name if o.name=='rt_gpu.o' else o for o in objs]
            if p:objs=[obj/'rt_proc252h.o' if o.name=='rt_proc252.o' else o for o in objs]
            link228(d,objs,'_h%d'%k);n=aif228(d/'LaunchMe')
            if pages(n)*PAGE+HEAP*t+PROC*p<cost(0,0)-600:return '%d%s'%(k,'cp'[p] if t+p<2 else 'cp')
            print('v245: program %d: %d -> %d bytes, no page saved'%(k,z,n),flush=True)
        if best:link228(d,plain,'_p%d'%k if k else '')
        return None
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:moved=[k for k in pool.map(heap244,range(len(programs228))) if k is not None]
    print('v244: on the heap (c text caches, p process records) in programs %s'%' '.join(map(str,moved)),flush=True)
disc=obj/"disc"
for f in [*disc.glob("MK3FIG*"),*disc.glob("MK3BOS*"),*disc.glob("MK3X*")]:f.unlink()   # (a build into the same place with other programs)
shutil.copytree(assets,disc,dirs_exist_ok=True)
if cold160_files:shutil.copytree(cold160_files,disc/"COLD",dirs_exist_ok=True)
if args.sound:
    if args.psel or args.fightprog:   # v201: the character select screen's bank (the game's LVL_SELECT file) and tune
        (disc/'ATTRACT').mkdir(exist_ok=True);shutil.copyfile(root/'grave_assets/ARTPSEL201.BIN',disc/'ATTRACT/ARTPSEL.BIN')
        (disc/'SOUND').mkdir(exist_ok=True);shutil.copyfile(root/'audio167_assets/MUSSEL.BIN',disc/'SOUND/MUSSEL.BIN')
        shutil.copyfile(root/('audio167_assets/SNDSEL.BIN' if args.sel_adp4 else 'audio167_assets/sdx2_216/SNDSEL.BIN'),disc/'SOUND/SNDSEL.BIN')   # v216: all SDX2 (--sel-adp4: the old bank)   # v202: the select screen's sounds (v215 test: cursor sounds SDX2)
        (disc/'SELECT').mkdir(exist_ok=True)   # v202: the fighters' select animations (tools/make_drones202.py)
        import make_selpak238;make_selpak238.make(root/'drone202_assets',disc/'SELECT/PSEL.PAK')   # v238: one file, the victory poses with it
    st={'graveyard':'GRAVE','bridge':'BRIG','soul':'SOUL','tower':'SOUL','bell':'BELL','bank':'BANK','roof':'ROOF','subway':'SUBW','street':'STRT','temple':'TEMP','pit':'PIT','portal':'PORT','nowall':'SOUL','kahn':'KAHN'}[args.stage];(disc/'SOUND').mkdir(exist_ok=True)
    def w188(f):
        # v190 tunes from tools/make_music190.py; --ps1-music: the v189 PlayStation files (audio167_assets/ps1_189);
        # --wind-sfx: the wind-free versions (*NW for v190 tunes, *188 for the PlayStation ones and the sound banks)
        tunes=('MUSGRAVE','MUSBANK','MUSROOF','MUSBELL','MUSBRIG','MUSPIT','MUSSOUL','MUSSTRT','MUSSUBW','MUSTEMP')
        if f in tunes and args.ps1_music:
            if args.wind_sfx and f in ('MUSSTRT','MUSBRIG'):return root/('audio167_assets/%s188.BIN'%f)
            return root/('audio167_assets/ps1_189/%s.BIN'%f)
        if args.wind_sfx and f in ('MUSSTRT','MUSBRIG','MUSTHRS'):return root/('audio167_assets/%sNW.BIN'%f)   # MUSTHRS: v192 gusts after the Subway uppercut
        if args.wind_sfx and f in ('SNDSTRT','SNDBRIG'):return root/('audio167_assets/%s188.BIN'%f)
        if mono216 and f.startswith('SND') and (root/('audio167_assets/sdx2_216/%s.BIN'%f)).exists():
            return root/('audio167_assets/sdx2_216/%s.BIN'%f)   # v216: the worst-popping sounds SDX2 (tools/sdx2_216.json, tools/sdx2bank216.py)
        if mono216 and f.startswith('MUS'):   # v216: mono tunes (tools/make_music190.py --mono, work/mono216_reenc.py)
            m=root/('audio167_assets/mono216/%s.BIN'%f)
            if not m.exists():raise SystemExit('v216: no mono version of %s (audio167_assets/mono216)'%f)
            return m
        return root/('audio167_assets/%s.BIN'%f)
    for f in ('SND','EV') if st=='KAHN' else ('SND','EV','MUS'):shutil.copyfile(w188(f+st),disc/('SOUND/%s%s.BIN'%(f,st)))
    snd225=[]
    if mono216:   # v225
        for f in ('SND','EV'):shutil.copyfile(root/('audio225_assets/%s%s.BIN'%(f,st)),disc/('SOUND/%s%s.BIN'%(f,st)))
        sys.path.insert(0,str(root/'tools'));import end_tune242   # v242: the arena's closing music
        _p=disc/('SOUND/SND%s.BIN'%st);_b0=_p.read_bytes();_b1,_w=end_tune242.fix(_b0,args.stage);_p.write_bytes(_b1)
        print('v242 closing music: %s %s, %d -> %d bytes'%(_p.name,' '.join(map(str,_w)),len(_b0),len(_b1)),flush=True)
        for f in sorted((root/'audio225_assets').glob('*.BIN')):
            if not f.name.startswith(('SND','EV')):shutil.copyfile(f,disc/'SOUND'/f.name);snd225.append(f.name)
    if args.finish216:   # v216: the fighters' fatality sound banks (tools/fat_snd216.py); the fight program loads the winner's at a fatality
        fat228=['F%s216.BIN'%w.code for w in who228.WHO.values()]
        for f in fat228:shutil.copyfile(root/'audio216_assets'/f,disc/'SOUND'/f)
        if mono216:   # v220: SDX2 copies of the finisher sounds (tools/fat_snd220.py), for the SDX2 voice once the match is over
            for f in ['F%s220S.BIN'%w.code for w in who228.WHO.values()]+['FSTNG220.BIN']:shutil.copyfile(root/'audio216_assets'/f,disc/'SOUND'/f)
            # v224: the babality and animality banks and the finishers' end tone (tools/fin_snd224.py), the babality's music
            for f in ['F%s%s224'%(x,w.code) for w in who228.WHO.values() for x in 'BA']+['FCOM224']:
                for x in ('.BIN','S.BIN'):shutil.copyfile(root/'audio216_assets'/(f+x),disc/'SOUND'/(f+x))
            for f in ('MUSBABY.BIN','MUSFRND.BIN','MUSANIM.BIN','MUSSKFR.BIN'):shutil.copyfile(root/'audio167_assets/mono216'/f,disc/'SOUND'/f)
    if args.preroll:   # v205: see tools/preroll205.py (before the hosted split below)
        sys.path.insert(0,str(root/'tools'));import preroll205
        # v257: the files that came after v205 and never got it: the finishers' SDX2 copies, the animality and babality banks, the end tone
        late257=['F%s220S.BIN'%w.code for w in who228.WHO.values()]+['F%s%s224%s.BIN'%(x,w.code,y) for w in who228.WHO.values() for x in 'BA' for y in ('','S')]+['FSTNG220.BIN','FCOM224.BIN','FCOM224S.BIN']
        late257=sorted(set(f for f in late257 if (disc/'SOUND'/f).exists()))
        for sn,en in [('SND%s.BIN'%st,'EV%s.BIN'%st)]+([('SNDSEL.BIN',None)] if (disc/'SOUND/SNDSEL.BIN').exists() else [])+[(f,None) for f in ['F%s216.BIN'%w.code for w in who228.WHO.values()]+snd225+late257 if (disc/'SOUND'/f).exists()]:
            sb=(disc/'SOUND'/sn).read_bytes();eb=(disc/'SOUND'/en).read_bytes() if en else b''
            s2,e2=preroll205.convert(sb,eb,args.preroll);(disc/'SOUND'/sn).write_bytes(s2)
            if en:(disc/'SOUND'/en).write_bytes(e2)
            print('v205 pre-roll: %s %d -> %d bytes'%(sn,len(sb),len(s2)),flush=True)
        print('v259 ADPCM: %d of %d sounds had codes that turn over in the console and were made again'%tuple(preroll205.turned),flush=True)
    if '-DRT209_NORAMP' in defs:   # v209 experiment: mark the sounds that end near silence (tools/quiet209.py)
        sys.path.insert(0,str(root/'tools'));import quiet209
        for sn,en in [('SND%s.BIN'%st,'EV%s.BIN'%st)]+([('SNDSEL.BIN',None)] if (disc/'SOUND/SNDSEL.BIN').exists() else []):
            sb=(disc/'SOUND'/sn).read_bytes();eb=(disc/'SOUND'/en).read_bytes() if en else b''
            s2,mk,tot=quiet209.mark(sb,eb);(disc/'SOUND'/sn).write_bytes(s2)
            print('v209 quiet ends: %s %d of %d'%(sn,mk,tot),flush=True)
    for _f in sorted((disc/'SOUND').glob('SND*.BIN')):   # v215: an event line must fit the player's slot (S167_SLOT in rt/rt_snd167.c)
        _b=_f.read_bytes()
        if _b[:4]==b'S167':
            _n=struct.unpack('>I',_b[4:8])[0];_big=max([struct.unpack('>I',_b[16+16*k+12:16+16*k+16])[0] for k in range(_n) if _b[16+16*k+3]&1 and (args.stage=='nowall' or _b[16+16*k:18+16*k]!=bytes((1,129)))]+[0])   # v226: 385 is played in the Dorfen only
            _slot=22528 if args.stage=='nowall' else 18688
            if _big>_slot:raise SystemExit('v215: %s has an event line of %d bytes; S167_SLOT is %d'%(_f.name,_big,_slot))
    if args.stage in ('tower','kahn'):shutil.copyfile(w188('MUSPIT'),disc/'SOUND/MUSPIT.BIN')
    if args.stage=='nowall':shutil.copyfile(w188('MUSPORT'),disc/'SOUND/MUSPORT.BIN')   # v200: TRK_HIDDEN   # v188: the Balcony's own tune (TRK_PIT)
    if args.stage=='subway' and args.knock_through:
        for f in ('MUSTHRS','MUSSTRT'):shutil.copyfile(w188(f),disc/('SOUND/%s.BIN'%f))
    if args.stage=='bank' and args.knock_through:
        for f in ('MUSTHRU','MUSROOF'):shutil.copyfile(w188(f),disc/('SOUND/%s.BIN'%f))
    if args.stage=='soul' and args.knock_through:
        for f in ('MUSTHRU','MUSPIT'):shutil.copyfile(w188(f),disc/('SOUND/%s.BIN'%f))
if args.verify_stage:
 shutil.copyfile(root/'oracle131_assets/GREF131.BIN',disc/'GREF131.BIN')
 shutil.copyfile(root/'oracle131_assets/SHDW138.BIN',disc/'SHDW138.BIN')
if args.row_check:shutil.copytree(root/"oracle110_assets",disc/"ROWCHECK",dirs_exist_ok=True)
if True:
    for bank in (root/"fighter4_assets" if args.row_end=="legacy" else root/"row110_assets"/args.row_end).iterdir():
        target=disc/bank.name
        target.mkdir(parents=True,exist_ok=True)
        for old_chunk in target.glob("*.C[0-9][0-9]"):old_chunk.unlink()
        for file in bank.iterdir():shutil.copyfile(file,target/file.name)
if args.combat_bank=='combat':
    for bank in (root/'combat112_assets').iterdir():
        target=disc/bank.name;target.mkdir(parents=True,exist_ok=True)
        for stale in target.glob('*.C[0-9][0-9]'):stale.unlink()
        for file in bank.iterdir():shutil.copyfile(file,target/file.name)
if args.finish216:
    # v216: the fatality overlays (tools/fat216 pipeline: masm2arm, mkcel, convert_fighters63, mkovl216)
    # v216: the FATALITY banner packed into its .BIN (tools/pack216.py: code, frame records and pixel chunks in
    # one disc file, 2 file accesses instead of 11): a stage fatality reads it mid-animation. The fighters' files
    # stay separate: they load in the fatality's pause, and one block of 107 KB is not free once the fight's
    # frames are released (memory in pieces). --no-pack216: the banner separate too
    sys.path.insert(0,str(root/'tools'));import pack216
    for bank in (root/'finish216_assets').iterdir():
        target=disc/bank.name;target.mkdir(parents=True,exist_ok=True)
        packed=set()
        if not args.no_pack216 and bank.name=='FXDATA':
            for file in bank.glob('*.BIN'):
                b=pack216.pack(file)
                if b:(target/file.name).write_bytes(b);packed.add(file.stem)
        for file in bank.iterdir():
            if file.stem in packed:continue
            shutil.copyfile(file,target/file.name)
if args.finish216:
    # v228: the 4-bit banks' records without the 16 colours they don't use: 24 bytes a frame instead of 40 (magic CEL5), about 9 KB a fight
    n=0
    for file in disc.glob('*/*.CEL'):
        b=file.read_bytes()
        if b[:4]!=b'CEL4' or file.parent.name in ('SELECT','ATTRACT'):continue
        R=[b[16+40*k:56+40*k] for k in range(int.from_bytes(b[4:8],'big'))]
        if any(any(r[24:]) for r in R):continue
        file.write_bytes(b'CEL5'+b[4:16]+b''.join(r[:24] for r in R)+bytes(16));n+=1
    print('v228: short records in %d banks'%n,flush=True)
if args.stage=='bridge':
    shutil.copyfile(root/'grave_assets/ARTBRIG168.BIN',disc/'BKGDS/ARTBRIG.BIN')
    stage=(disc/'BKGDS/ARTBRIG.BIN').read_bytes()
elif args.stage in ('subway','street'):
    # v182: the Subway and the Street share the texture level LVL_SUBWAY_STREET -> ARTSBST.BIN
    if args.stage=='subway' and args.knock_through:
        # the level file starts as the Subway bank (with the ceiling pieces); the Street's is read at the knock-through
        shutil.copyfile(root/'grave_assets/ARTSUBW182K.BIN',disc/'BKGDS/ARTSBST.BIN')
        shutil.copyfile(root/'grave_assets/ARTSTRT182K.BIN',disc/'BKGDS/ARTSTRT.BIN')
    else:
        shutil.copyfile(root/('grave_assets/ART%s182.BIN'%{'subway':'SUBW','street':'STRT'}[args.stage]),disc/'BKGDS/ARTSBST.BIN')
    stage=(disc/'BKGDS/ARTSBST.BIN').read_bytes()
elif args.stage in ('bank','roof'):
    # the Bank and the Rooftop share the texture level LVL_CITY -> ARTCITY.BIN
    if args.stage=='bank' and args.knock_through:
        # the level file starts as the Bank bank (rows above kept for the rush); the Rooftop's is read at the knock-through
        shutil.copyfile(root/'grave_assets/ARTBANK179K.BIN',disc/'BKGDS/ARTCITY.BIN')
        shutil.copyfile(root/('grave_assets/ARTROOF179L.BIN' if args.lock_back else 'grave_assets/ARTROOF179.BIN'),disc/'BKGDS/ARTROOF.BIN')
    else:
        shutil.copyfile(root/('grave_assets/ARTROOF179L.BIN' if args.stage=='roof' and args.lock_back else 'grave_assets/ART%s179.BIN'%args.stage.upper()),disc/'BKGDS/ARTCITY.BIN')
    stage=(disc/'BKGDS/ARTCITY.BIN').read_bytes()
elif args.stage=='portal':
    shutil.copyfile(root/'grave_assets/ARTPORT199.BIN',disc/'BKGDS/ARTPORTA.BIN')   # v199
    stage=(disc/'BKGDS/ARTPORTA.BIN').read_bytes()
elif args.stage=='kahn':
    shutil.copyfile(root/'grave_assets/ARTMOCK245.BIN',disc/'BKGDS/ARTMOCK.BIN')   # v245
    shutil.copyfile(root/'skend245_assets/SKEND.BIN',disc/'BKGDS/SKEND.BIN');shutil.copyfile(root/'skend245_assets/MUSYWIN.BIN',disc/'SOUND/MUSYWIN.BIN')
    stage=(disc/'BKGDS/ARTMOCK.BIN').read_bytes()
elif args.stage=='pit':
    pv='201' if args.pit4 else '198'   # v201 --pit4: the wall and far background 4-bit
    shutil.copyfile(root/('grave_assets/ARTPIT'+pv+'.BIN'),disc/'BKGDS/ARTPIT.BIN')   # v198
    for k in range(8):   # v198: planes 1 and 2, in pieces
        if (root/(('grave_assets/ARTPIT%d_'+pv+'.BIN')%k)).exists():shutil.copyfile(root/(('grave_assets/ARTPIT%d_'+pv+'.BIN')%k),disc/('BKGDS/ARTPIT%d.BIN'%(k+2)))
    for k in range(16):   # v198: the fatality's fall, in pieces
        if (root/(('grave_assets/PITFL%d_'+pv+'.BIN')%k)).exists():shutil.copyfile(root/(('grave_assets/PITFL%d_'+pv+'.BIN')%k),disc/('BKGDS/PITFL%d.BIN'%k))
    shutil.copyfile(root/('grave_assets/PITGORE'+pv+'.BIN'),disc/'BKGDS/PITGORE.BIN')   # v198: its body parts
    if (root/('grave_assets/ARTPITB_'+pv+'.BIN')).exists():shutil.copyfile(root/('grave_assets/ARTPITB_'+pv+'.BIN'),disc/'BKGDS/ARTPITB.BIN')   # v220: the fall band
    stage=(disc/'BKGDS/ARTPIT.BIN').read_bytes()
elif args.stage=='temple':
    shutil.copyfile(root/('grave_assets/ARTTEMP195L3.BIN' if args.lock_mid else 'grave_assets/ARTTEMP194L.BIN' if args.lock_back else 'grave_assets/ARTTEMP193.BIN'),disc/'BKGDS/ARTTEMP.BIN')   # v193; v194 --lock-back: back wall baked into the arches
    stage=(disc/'BKGDS/ARTTEMP.BIN').read_bytes()
elif args.stage=='bell':
    shutil.copyfile(root/('grave_assets/ARTBELL177F.BIN' if args.lock_front else
                          'grave_assets/ARTBELL177L3.BIN' if args.lock_mid else
                          'grave_assets/ARTBELL177L.BIN' if args.lock_back else 'grave_assets/ARTBELL176.BIN'),disc/'BKGDS/ARTBELL.BIN')
    stage=(disc/'BKGDS/ARTBELL.BIN').read_bytes()
elif args.stage=='nowall':
    shutil.copyfile(root/'grave_assets/ARTNOWL200.BIN',disc/'BKGDS/ARTSOUL.BIN')   # v200: the same level file as the Balcony (LVL_SOUL)
    stage=(disc/'BKGDS/ARTSOUL.BIN').read_bytes()
elif args.stage=='tower':
    # the Balcony shares the Soul's texture level (LVL_SOUL -> ARTSOUL.BIN)
    shutil.copyfile(root/'grave_assets/ARTBALC172.BIN',disc/'BKGDS/ARTSOUL.BIN')
    stage=(disc/'BKGDS/ARTSOUL.BIN').read_bytes()
elif args.stage=='soul':
    if args.knock_through:
        # the level file starts as the full-height Soul bank; the Balcony bank is read at the knock-through
        shutil.copyfile(root/'grave_assets/ARTSOUL172K.BIN',disc/'BKGDS/ARTSOUL.BIN')
        shutil.copyfile(root/'grave_assets/ARTBALC172.BIN',disc/'BKGDS/ARTBALC.BIN')
    else:
        shutil.copyfile(root/('grave_assets/ARTSOUL171L.BIN' if args.lock_back else 'grave_assets/ARTSOUL170.BIN'),disc/'BKGDS/ARTSOUL.BIN')
    stage=(disc/'BKGDS/ARTSOUL.BIN').read_bytes()
else:
    bank_tag=('165F4' if args.floor_4bit else '165') if not args.no_cull else ('164' if args.floor_4bit else '')
    if gtile4:bank_tag='216T'   # v216k: ARTGRAV165F4_shared with the stage tiles 4-bit (tools/tiles4_216.py)
    shutil.copyfile(root/('grave_assets/ARTGRAV'+bank_tag+'_'+args.far_mode+'.BIN'),disc/'BKGDS/ARTGRAV.BIN')
    stage=(disc/'BKGDS/ARTGRAV.BIN').read_bytes()
    if args.far_mode=='shared' and not args.no_far4216:
        # v216 (visual change, the user's call): the far layer's two 6-bit cells at 15 colours, 4-bit
        sys.path.insert(0,str(root/'tools'));import far4_216
        _h=(root/'rt'/('grave216t_bank.h' if gtile4 else 'grave164_bank.h' if args.floor_4bit else 'grave122_bank.h')).read_text()
        _blob=stage[4+12*int.from_bytes(stage[:4],'big'):]
        _g135=[int(m) for m in __import__('re').findall(r'#define GRAVE135_OFFSET (\d+)',_h) if _blob[int(m):int(m)+4]==b'R135']
        stage,_rep=far4_216.far4(stage,int(__import__('re').search(r'#define GRAVE139_OFFSET (\d+)',_h).group(1)),_g135[0],[0,1])
        (disc/'BKGDS/ARTGRAV.BIN').write_bytes(stage)
        print('v216 far 4-bit:',_rep)
    if args.far_mode=='shared' and args.far_ext216>0:
        # v216f (the user's request): the far hills carry on to the right, behind the mausoleum
        sys.path.insert(0,str(root/'tools'));import farext216
        _h=(root/'rt'/('grave216t_bank.h' if gtile4 else 'grave164_bank.h' if args.floor_4bit else 'grave122_bank.h')).read_text()
        _blob=stage[4+12*int.from_bytes(stage[:4],'big'):]
        _g135=[int(m) for m in __import__('re').findall(r'#define GRAVE135_OFFSET (\d+)',_h) if _blob[int(m):int(m)+4]==b'R135']
        stage,_rep=farext216.extend(stage,int(__import__('re').search(r'#define GRAVE139_OFFSET (\d+)',_h).group(1)),args.far_ext216,_g135[0])
        (disc/'BKGDS/ARTGRAV.BIN').write_bytes(stage)
        print('v216f far hills extended:',_rep)
    if args.far_mode=='shared' and not args.no_farmirror215:
        # v215: the two layer-7 cells (they start off the left of the screen) stored mirrored, drawn right to left
        sys.path.insert(0,str(root/'tools'));import farmirror215
        _h=(root/'rt'/('grave216t_bank.h' if gtile4 else 'grave164_bank.h' if args.floor_4bit else 'grave122_bank.h')).read_text()
        stage,_rep=farmirror215.mirror(stage,int(__import__('re').search(r'#define GRAVE139_OFFSET (\d+)',_h).group(1)),[1,2])
        (disc/'BKGDS/ARTGRAV.BIN').write_bytes(stage)
        print('v215 far mirror:',_rep)
if args.crop213:
    # v213: the banks this build copied get their K213 section (cached per bank and setting)
    import hashlib,json as _json,subprocess as _sp
    _cfg=_json.loads((root/'tools/k213_config.json').read_text())
    for _f in sorted((disc/'BKGDS').glob('ART*.BIN')):
        _b=_f.read_bytes()
        for _name,_c in _cfg.items():
            _src=root/'grave_assets'/_name
            if not _src.exists() or _src.stat().st_size!=len(_b) or _src.read_bytes()!=_b:continue
            _key=hashlib.sha1(_b+_json.dumps(_c,sort_keys=True).encode()+(root/'tools/make_k213.py').read_bytes()).hexdigest()[:10]
            _out=root/'grave_assets/k213'/(_name[:-4]+'_'+_key+'.BIN');_out.parent.mkdir(exist_ok=True)
            if not _out.exists():
                _rj=_out.with_suffix('.ranges.json');_rj.write_text(_json.dumps(_c['ranges']))
                _sp.run([sys.executable,'-I',str(root/'tools/make_k213.py'),str(_src),str(root/'rt'/_c['header']),str(_rj),str(_out),
                         '--targets',','.join(map(str,_c['targets'])),'--order',','.join(map(str,_c['order'])),
                         '--margin',str(_c.get('margin',16)),'--tol',str(_c.get('tol',40)),'--maxpairs',str(_c.get('maxpairs',8)),'--far',str(_c.get('far',0))],check=True)
            shutil.copyfile(_out,_f);print('v213 crop tables:',_f.name,'<-',_out.name)
            break
    stage=(disc/'BKGDS'/{'bridge':'ARTBRIG.BIN','subway':'ARTSBST.BIN','street':'ARTSBST.BIN','bank':'ARTCITY.BIN','roof':'ARTCITY.BIN','portal':'ARTPORTA.BIN','kahn':'ARTMOCK.BIN','pit':'ARTPIT.BIN','temple':'ARTTEMP.BIN','bell':'ARTBELL.BIN','nowall':'ARTSOUL.BIN','tower':'ARTSOUL.BIN','soul':'ARTSOUL.BIN'}.get(args.stage,'ARTGRAV.BIN')).read_bytes()
stage_tag=4+12*int.from_bytes(stage[:4],'big')
assert stage[stage_tag:stage_tag+4]==b'T6P ', 'Wrong Graveyard encoding'
if args.fightprog:
    # v201: LaunchMe is the launcher (launch/launch201.c); it runs MK3SEL, then MK3FIGHT <p1> <p2>, in turn
    run("header",[tool/"modbin.exe","--name=mk3fight","--stack=32768",obj/"LaunchMe",disc/(names228[0] if programs228 else "MK3FIGHT")])
    if programs228:(obj/'programs228.txt').write_text(''.join('%d %s %s\n'%(k,names228[k],' '.join(ro)) for k,ro in enumerate(programs228)))
    for k,ro in enumerate(programs228):
        d=obj/('p%d'%k) if k else obj
        if k:run("header_p%d"%k,[tool/"modbin.exe","--name=mk3fight","--stack=32768",d/"LaunchMe",disc/names228[k]])
        z=aif228(d/"LaunchMe");print('v228 program %d %s: %s: %d bytes in memory, %d under the cap'%(k,names228[k],' '.join(ro),z,622464-z),flush=True)
        if z>=622464 and not args.variant.startswith('bench'):sys.exit('program %d over the cap'%k)
    shutil.copyfile(args.fightprog,disc/"MK3SEL")
    run("compile_launch",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,*[d for d in defs if d.startswith("-DL201_")],"-c",root/"launch/launch201.c","-o",obj/"launch201.o"])
    run("link_launch",[compiler/"armlink.exe","-o",obj/"Launch201","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"launch_symbols.txt",lib/"3do/cstartup.o",obj/"launch201.o",*[lib/"3do"/(l+".lib") for l in ((("graphics","exampleslib","input") if "-DL201_DIAG" in defs else ("graphics",))+("filesystem","lib3do","clib"))],lib/"community/libc.lib"])
    # v241: MK3LAD, the ladder of the one-player game (launch/ladder241.c), and its files (tools/make_ladder241.py)
    run("compile_ladder",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/ladder241.c","-o",obj/"ladder241.o"])
    run("link_ladder",[compiler/"armlink.exe","-o",obj/"Ladder241","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"ladder_symbols.txt",lib/"3do/cstartup.o",obj/"ladder241.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
    run("header_ladder",[tool/"modbin.exe","--name=mk3ladder","--stack=8192",obj/"Ladder241",disc/"MK3LAD"])
    # v252: MK3VS, the two-player VS screen (launch/versus252.c), and its files (tools/make_vs252.py)
    run("compile_versus",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/versus252.c","-o",obj/"versus252.o"])
    run("link_versus",[compiler/"armlink.exe","-o",obj/"Versus252","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"versus_symbols.txt",lib/"3do/cstartup.o",obj/"versus252.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
    run("header_versus",[tool/"modbin.exe","--name=mk3vs","--stack=8192",obj/"Versus252",disc/"MK3VS"])
    (disc/'VS').mkdir(exist_ok=True)
    for f in ['VS.BIN','LOAD.BIN']+['P%02d.BIN'%k for k in range(15)]:shutil.copyfile(root/'vs252_assets'/f,disc/'VS'/f)
    # v252: MK3HID, the hidden game (launch/hidden252.c), and its files (tools/make_hidden252.py)
    run("compile_hidden",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/hidden252.c","-o",obj/"hidden252.o"])
    run("link_hidden",[compiler/"armlink.exe","-o",obj/"Hidden252","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"hidden_symbols.txt",lib/"3do/cstartup.o",obj/"hidden252.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
    run("header_hidden",[tool/"modbin.exe","--name=mk3hid","--stack=8192",obj/"Hidden252",disc/"MK3HID"])
    (disc/'HID').mkdir(exist_ok=True)
    for f in ('HID.BIN','MUSHID.BIN','MUSPAGE.BIN'):shutil.copyfile(root/'hidden252_assets'/f,disc/'HID'/f)
    # v247: MK3TIT, the title page and the attract pages (launch/title247.c), and the boot picture (tools/make_title247.py)
    run("compile_title",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/title247.c","-o",obj/"title247.o"])
    run("link_title",[compiler/"armlink.exe","-o",obj/"Title247","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"title_symbols.txt",lib/"3do/cstartup.o",obj/"title247.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
    run("header_title",[tool/"modbin.exe","--name=mk3title","--stack=8192",obj/"Title247",disc/"MK3TIT"])
    # v248: MK3PAUSE, the pause menu (launch/pause248.c): a subroutine that the fight loads while it is paused, so it has its own small startup
    run("compile_pause",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/pause248.c","-o",obj/"pause248.o"])
    run("link_pause",[compiler/"armlink.exe","-o",obj/"Pause248","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"pause_symbols.txt",lib/"3do/subroutinestartup.o",obj/"pause248.o",lib/"3do/filesystem.lib",lib/"3do/lib3do.lib",lib/"3do/clib.lib",lib/"community/libc.lib"])
    run("header_pause",[tool/"modbin.exe","--name=mk3pause","--stack=4096",obj/"Pause248",disc/"MK3PAUSE"])
    (disc/'TITLE').mkdir(exist_ok=True)
    for f in ('PAGES.BIN','TITLE.BIN','MUSATTR.BIN','MUSOPT.BIN'):shutil.copyfile(root/'title247_assets'/f,disc/'TITLE'/f)
    shutil.copyfile(root/'title247_assets/BannerScreen',disc/'BannerScreen')
    # v246: MK3END, the ending (launch/end246.c), and its files (tools/make_end246.py)
    run("compile_end",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"launch/end246.c","-o",obj/"end246.o"])
    run("link_end",[compiler/"armlink.exe","-o",obj/"End246","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"end_symbols.txt",lib/"3do/cstartup.o",obj/"end246.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
    run("header_end",[tool/"modbin.exe","--name=mk3end","--stack=8192",obj/"End246",disc/"MK3END"])
    (disc/'END').mkdir(exist_ok=True)
    for f in ['END.BIN','PAGES.BIN']+['STORY%02d.BIN'%k for k in range(15)]:shutil.copyfile(root/'end246_assets'/f,disc/'END'/f)
    (disc/'LADDER').mkdir(exist_ok=True)
    (disc/'CONT').mkdir(exist_ok=True)   # v243: the continue screen (tools/make_cont243.py)
    for f in ('CONT.BIN','OVER.BIN','BUYIN.BIN','OVERT.BIN','KODE.BIN'):shutil.copyfile(root/'cont243_assets'/f,disc/'CONT'/f)
    for f in ('LADDER.BIN','MUSLAD.BIN'):shutil.copyfile(root/'ladder241_assets'/f,disc/'LADDER'/f)
    # v201: whole samples of the fight's sound bank, up to --host-cap bytes, are moved to the end of the
    # bank and copied to MK3FIGHT.HST; the launcher holds that copy in the free part of its memory page
    # and the fight reads only the rest of the bank (rt_snd167.c)
    banks=sorted(b for b in (disc/'SOUND').glob('SND*.BIN') if b.name!='SNDSEL.BIN') if (disc/'SOUND').exists() else []   # (SNDSEL: the select program's)
    if len(banks)==1 and args.host_cap>0:
        b=banks[0].read_bytes();n,base=int.from_bytes(b[4:8],'big'),int.from_bytes(b[8:12],'big')
        E=[bytearray(b[16+16*i:32+16*i]) for i in range(n)]
        off=lambda e:int.from_bytes(e[8:12],'big');ln=lambda e:int.from_bytes(e[12:16],'big')
        data=sorted({(off(e),ln(e)) for e in E if not (e[3]&1) and ln(e)})
        assert all(a+l<=c for (a,l),(c,_) in zip(data,data[1:])), 'overlapping samples'
        room=args.host_cap//2048*2048
        pick=set();tot=0
        for a,l in sorted(data,key=lambda x:-x[1]):
            if tot+((l+3)&~3)<=room:pick.add((a,l));tot+=(l+3)&~3
        packed=bytearray();where={}
        for part in ([x for x in data if x not in pick],[x for x in data if x in pick]):
            for a,l in part:
                where[a]=len(packed);packed+=b[base+a:base+a+l];packed+=bytes((-len(packed))%4)
        for e in E:
            if not (e[3]&1) and ln(e):e[8:12]=where[off(e)].to_bytes(4,'big')
        nb=bytes(b[:16])+b''.join(bytes(e) for e in E)+b[16+16*n:base]+bytes(packed)
        split=base+len(packed)-tot
        # the fight reads the first part in whole 2 KB blocks: what it reads past the split is wasted but harmless
        banks[0].write_bytes(nb);(disc/'MK3FIGHT.HST').write_bytes(nb[split:])
        print('v201 hosted sound: %s, %d of %d samples, %d bytes from %d (bank %d -> %d bytes)'%(banks[0].name,len(pick),len(data),len(nb)-split,split,len(b),len(nb)),flush=True)
    elif len(banks)!=1:print('v201: no hosted sound (%d sound banks on the disc)'%len(banks),flush=True)
    run("header_launch",[tool/"modbin.exe","--name=mk3launch","--stack=4096",obj/"Launch201",disc/"LaunchMe"])
    if "-DL201_BENCH" in defs:   # v206: the drawing benchmark the launcher runs first (bench/celbench.c)
        run("compile_bench",[compiler/"armcc.exe","-I",sdk/"include/3do","-J",sdk/"include/3do",*flags,"-c",root/"bench/celbench.c","-o",obj/"celbench.o"])
        run("link_bench",[compiler/"armlink.exe","-o",obj/"CelBench","-match","0x1","-nodebug","-noscanlib","-nozeropad","-remove","-aif","-reloc","-dupok","-ro-base","0","-map","-info","sizes,totals","-symbols",obj/"bench_symbols.txt",lib/"3do/cstartup.o",obj/"celbench.o",*[lib/"3do"/(l+".lib") for l in ("audio","graphics","exampleslib","input","filesystem","lib3do","clib")],lib/"community/libc.lib"])
        run("header_bench",[tool/"modbin.exe","--name=celbench","--stack=8192",obj/"CelBench",disc/"CELBENCH"])
else:
    run("header",[tool/"modbin.exe","--name=mk3port","--stack=32768",obj/"LaunchMe",disc/"LaunchMe"])
label={"bridge":"mk3_bridge168_","soul":"mk3_soul170_","tower":"mk3_balcony172_","bell":"mk3_bell176_","bank":"mk3_bank179_","roof":"mk3_roof179_","subway":"mk3_subway182_","street":"mk3_street182_"}.get(args.stage,"mk3_grave165_")+tag
iso=out/(label+".iso")
run("pack",[tool/"3dt.exe","pack",disc,"-o",iso])
run("verify",[tool/"3dt.exe","verify",iso])
print(f"{iso.name}: {iso.stat().st_size} bytes, SHA256 {hashlib.sha256(iso.read_bytes()).hexdigest()}")
