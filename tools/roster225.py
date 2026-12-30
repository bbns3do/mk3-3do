"""v225: the build's fighters. A build step (tools/build_windows.py) that compiles copies of a few game files
in which the table entries of fighters the disc doesn't have are emptied, so the linker (-remove) drops the
code only they reach. Adding a fighter to ROSTER brings his entries back; nothing in src/ changes.

What it edits (only entries that belong to an absent fighter, by table index or by the names below):
  moves.c     ochar_*[]                the fighter's button handlers (index = fighter)
  mkdrone.c   counter_*[], ochar_towards_counters[], ochar_cat_tables[]   the CPU's answers to a move
  mkreact.c   reaction_tables[]        being hit by a fighter's own move
  mkfx.c      fx_table[]               effects of a fighter's own move
  mkblood.c   blood_procs[]            blood of a fighter's own finisher
  mkani.c     calla_jumptbl[]          animation callbacks of a fighter's own animations
  mkfade.c    death_fade_excludes[]    the fighters' palettes
  mkscombo.s  a link area for each move list (it was one block, kept whole)
A build can also use it as a filter: roster225.py FILE OUT"""
import re, sys
from pathlib import Path

ALL = ('kano', 'sonya', 'jax', 'indian', 'subzero', 'swat', 'lia', 'robo1', 'robo2', 'lao', 'tusk', 'sheeva', 'shang', 'liukang', 'smoke', 'noob', 'motaro', 'shaokahn')
# the disc's fighters, as in launch/roster225.h (a program has only some of them: tools/build_windows.py --roster)
ROSTER = ('kano', 'subzero', 'lao', 'noob', 'sheeva')
FT = dict(kano=0, sonya=1, jax=2, indian=3, subzero=4, swat=5, lia=6, robo1=7, robo2=8, lao=9, tusk=10,
          sheeva=11, shang=12, liukang=13, smoke=14, motaro=15, shaokahn=16, noob=17)
STRIKES = dict(kano='kano_strikes', sonya='sonya_strikes', jax='jax_strikes', indian='indian_strikes', subzero='sz_strikes',
               swat='swat_strikes', lia='lia_strikes', robo1='robo_strikes', robo2='robo_strikes', lao='lao_strikes', tusk='tusk_strikes',
               sheeva='sg_strikes', shang='st_strikes', liukang='lk_strikes', smoke='robo_strikes', noob='kano_strikes', motaro='mot_strikes', shaokahn='sk_strikes')   # data/mkstk.s (tools/trimstk216.py)

# names in the tables that aren't indexed by fighter: the fighters whose move, animation or palette it is
OWNER = {}
for who, names in {
    'sonya': 'prop_sonya_bike_kick prop_do_sonya_square_wave stat_do_leg_throw do_proj_sonya_zap sonya_animal_fx c_sonya_zap c_square c_leg_grab c_bike_s c_sbike c_sbike_sd c_leg_sd r_square r_sonya_zap sonya_proj_globs sonya_crush_explode sonya_zap_pal SBGREEN_P SBLTBLU_P',
    'jax': 'prop_jax_dash_punch stat_do_noogy do_proj_jax_zap1 do_proj_jax_zap2 c_jax_zap1 c_jax_zap2 c_jax_dash c_noogy r_jax_zap r_jax_dash jax_zap_puff jax_stomp_explode JAXPRP_P JZXGRN_P',
    'indian': 'prop_ind_charge stat_do_axe_up stat_do_fast_axe_up stat_do_reflect do_proj_ind_zap c_ind_zap c_axe_up c_ind_charge r_ind_zap r_ind_charge r_axe_horz r_axe_up INBLU_P INYEL_P',
    'swat': 'prop_do_swat_zoom prop_do_stick_sweep do_proj_sw_zap do_proj_swat_bomb_hi do_proj_swat_bomb_lo c_swat_bomb_hi c_swat_bomb_lo c_zoom c_swat_stick c_zoom_sd c_stsw_sd r_sw_zap r_swat_bomb r_zoom r_stick_sweep OBRED_P OLTBLU_P',
    'lia': 'prop_do_lia_fly prop_do_lia_stay_afloat stat_do_lia_scream do_proj_lia_anglez do_proj_lia_forward_zap lia_spin_fx c_lia_anglez c_lia_forward c_lia_scream c_screamed r_scream r_lia_zap scream_shaker LPRP_P LBLU_P',
    'robo1': 'do_proj_robo_zap do_proj_robo_zap2 robo_crunch_limbs c_robo_zap c_robo_zap2 r_rocket R1PAL1_P R1PAL2_P',
    'robo2': 'prop_do_tele_explode do_proj_robo_net do_proj_robo_bomb do_proj_robo_bomb_mid cyrax_fatal_explode cyrax_cutup_blood c_robo_net c_robo_bomb c_tele_explode c_caught_net r_net r_robo_bomb robo_bomb_explode cyrax_copter_guts R2PAL1_P R2PAL2_P',
    'robo1 robo2 smoke': 'prop_do_robo_tele c_robo_tele c_robo_tele_sd r_robo_tele rocket_puff robo_dizzy_bolts robo_tele_explode robo_tele_implode robo_laugh_sound beep_sound',
    'smoke': 'stat_do_inviso do_proj_smoke_spear c_spear r_spear smoke_smoke SMOKE1_P SMOKE2_P',
    'tusk': 'prop_do_tusk_blur do_proj_tusk_zap do_proj_tusk_floor inflate_boom c_tusk_zap c_floor_blade c_tusk_blur c_tusk_blur_sd r_tusk_zap r_tusk_blur r_tusk_saw saw_blood TSKTAN_P TSBLU_P',
    'sheeva': 'prop_do_sg_pounce prop_do_sg_quake do_proj_sg_zap c_sg_zap c_sg_pounce r_sg_zap r_pounce FGRED_P FGBLUE_P',
    'jax sheeva': 'stat_do_quake c_quake',
    # v234: used by somebody else too (tools/check_shared234.py finds these): Sindel's elbow has Kabal's reaction (without it her
    # victim shook it off and hit back), and Smoke's bomb Stryker's blast. The poof (fx_inviso_poof) is every babality's: nobody's
    'tusk lia': 'r_tusk_elbow',
    'swat smoke': 'swat_bomb_explode',
    'shang': 'do_proj_summon do_proj_st_zap1 do_proj_st_zap2 do_proj_st_zap3 c_floor_zap c_st_zap1 c_st_zap2 c_st_zap3 r_summon r_skull TSYEL_P TSRED_P',
    'liukang': 'prop_do_lk_bike prop_do_super_kang do_proj_lk_zap_hi do_proj_lk_zap_lo c_lk_zaphi c_lk_zap_lo c_superkang c_bike c_superk_sd c_lk_bike_sd r_lk_zap r_superkang r_bike_kicked air_dragon lower_dragon LKRED_P LKYELO_P',
    'robo2 smoke': 'prop_do_robo_air_grab',
    'kano noob': 'prop_kano_cannon_ball stat_do_shake stat_do_kano_swipe do_proj_kano_zap',
    'subzero': 'prop_do_sz_decoy prop_do_slide do_proj_sky_ice_on do_proj_sky_ice_behind do_proj_sky_ice_front do_proj_sz_zap',
    'lao': 'prop_do_lao_tele prop_do_lao_angle stat_do_lao_spin do_proj_lao_zap',
    'motaro': 'do_proj_motaro_zap motaro_leg_stance r_motaro_kick',
    'shaokahn': 'do_proj_sk_zap sk_ray1 sk_ray2 sk_ray3 BGPAL1_P r_sk_punch r_sk_hammer r_sk_charge r_sk_air_charge',
}.items():
    for n in names.split(): OWNER[n] = who.split()


U = 'rt114_unavailable'
BY_INDEX = dict(mkanimal=[('ochar_animalities', U)], mkfatal=[('ochar_fatalities1', U), ('ochar_fatalities2', U), ('ochar_scared_pals', 'NULL')],
                mkfriend=[('ochar_friends', U)], mkguys=[('character_palettes_1', 'NULL'), ('character_palettes_2', 'NULL'), ('ochar_froze_pals', 'NULL')],
                mkslam=[('air_slam_jumps', U), ('body_slam_jumps', U)])
BY_NAME = dict(mkprop=['propell_table'], mkstat=['stat_jumps'], mkzap=['projectile_jumps'])


def absent(name, roster=ROSTER):
    return name in OWNER and not set(OWNER[name]) & set(roster)


def table(text, name, fn):
    """fn(index, value) -> new value or None, for each entry of the C table `name` (every #if side counts its own entries)"""
    m = re.search(r'\b%s\s*\[[^\]]*\]\s*=\s*\{' % name, text)
    if not m: raise SystemExit('roster225: no table %s' % name)
    e = text.index('};', m.end()); L = text[m.end():e].split('\n'); k = 0; stack = []; n = 0; com = False
    for i, l in enumerate(L):
        s = l.strip()
        if s.startswith('#if'): stack.append(k); continue
        if s.startswith('#else'): k = stack[-1]; continue
        if s.startswith('#endif'): stack.pop(); continue
        if s.startswith('/*') and '*/' not in s: com = True; continue
        if com:
            if '*/' in s: com = False
            continue
        code = re.sub(r'/\*.*?\*/', '', l).split('//')[0]
        vals = [v.strip() for v in code.split(',') if v.strip()]
        if not vals: continue
        if set(vals) == {'NULL'}: k += len(vals); continue
        assert len(vals) == 1, ('roster225: one entry a line expected', name, l)
        new = fn(k, vals[0])
        if new is not None and new != vals[0]: L[i] = l.replace(vals[0], new, 1); n += 1
        k += 1
    return text[:m.end()] + '\n'.join(L) + text[e:], n


def transform(stem, text, roster=ROSTER):
    if not roster and stem == 'mkguys': return text, 0   # the select program: it shows everybody
    have = {FT[f] for f in roster}; tot = 0; crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    def do(name, fn):
        nonlocal text, tot
        text, n = table(text, name, fn); tot += n
    if stem == 'moves':
        for name in re.findall(r'^JUMPTBL (ochar_\w+)\s*\[\]\s*=', text, re.M): do(name, lambda i, v: None if i in have or i > 14 else 'NULL')
    elif stem == 'mkdrone':
        do('ochar_towards_counters', lambda i, v: None if i in have else 'NULL')
        do('ochar_cat_tables', lambda i, v: 'NULL' if i in (15, 16) and i not in have else None)
        for name in ('counter_zap', 'counter_attack_table', 'counter_propell', 'counter_sitting_duck'):
            do(name, lambda i, v: 'NULL' if absent(v, roster) else None)
    elif stem == 'mkreact': do('reaction_tables', lambda i, v: 'rt114_unavailable' if absent(v, roster) else None)
    elif stem == 'mkfx': do('fx_table', lambda i, v: 'rt114_unused_fx' if absent(v, roster) else None)
    elif stem == 'mkblood': do('blood_procs', lambda i, v: 'rt114_unused_fx' if absent(v, roster) else None)
    elif stem == 'mkani': do('calla_jumptbl', lambda i, v: '0' if absent(v, roster) else None)
    elif stem in BY_INDEX:                      # v228: tables with one entry a fighter
        for name, empty in BY_INDEX[stem]: do(name, lambda i, v: empty if (i if i < 18 else 4) not in have and v not in ('NULL', 'wait_forever') else None)
        for name in BY_NAME.get(stem, ()): do(name, lambda i, v: 'rt114_unavailable' if absent(v, roster) else None)
    elif stem in BY_NAME:
        for name in BY_NAME[stem]: do(name, lambda i, v: 'rt114_unavailable' if absent(v, roster) else None)
    elif stem == 'mkfade': do('death_fade_excludes', lambda i, v: 'bpal_flash1_P' if absent(v, roster) else None)
    if stem == 'mkfatal': text = ''.join('#ifndef RT228_HAS_%s\n#define RT228_HAS_%s\n#endif\n' % (f.upper(), f.upper()) for f in ('jax', 'smoke', 'robo2') if f in roster) + '#line 1 "mkfatal.c"\n' + text   # cutup_correct_pal
    if stem in ('mkdrone', 'mkreact') and 'motaro' in roster: text = '#define RT244_MOTARO\n#line 1 "%s.c"\n' % stem + text   # v244
    if stem in ('mkdrone', 'mkreact') and 'shaokahn' in roster: text = '#define RT245_SK\n#line 1 "%s.c"\n' % stem + text   # v245
    if stem in ('mkreact', 'mkblood'): text = 'void rt114_unavailable(void);void rt114_unused_fx(void);\n#line 1 "%s.c"\n' % stem + text
    return (text.replace('\n', '\r\n') if crlf else text), tot


FILES = ('moves', 'mkdrone', 'mkreact', 'mkfx', 'mkblood', 'mkani', 'mkfade', 'mkanimal', 'mkfatal', 'mkfriend', 'mkguys', 'mkslam', 'mkprop', 'mkstat', 'mkzap')


def split_moves(text):
    """data/mkscombo.s: an area for each exported move list."""
    L = text.split('\n'); exp = set(re.findall(r'^\s*EXPORT\s+(\w+)', text, re.M)); out = []; n = 0; last = None
    for i, l in enumerate(L):
        if l.strip() in exp and l and not l[0].isspace():
            if last == '0':     # (a list that doesn't end by itself keeps the next one with it)
                out += ['\tAREA\t|sm225_%s|, DATA, ALIGN=2' % l.strip()]; n += 1
        t = l.split()
        if t and t[0] in ('DCDU', 'DCWU', 'DCB', 'DCD'): last = t[1].strip('()') if len(t) == 2 else '?'
        out.append(l)
    return '\n'.join(out), n


if __name__ == '__main__':
    src, dst = map(Path, sys.argv[1:3]); t = src.read_text(errors='replace')
    r, n = split_moves(t) if src.stem == 'mkscombo' else transform(src.stem, t)
    dst.write_text(r); print('roster225: %s, %d changes' % (src.name, n))
