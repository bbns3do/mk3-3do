"""v228: one table of the game's fighters for the build tools (sounds, banks, finishers, roster checks).

  ft      character number (src/mkgame.h FT_*)
  dir     folder on the disc;  base: its finisher files' stem (<base>F, F1, B, S, A)
  art     the two letters of his body in other fighters' finisher files;  cut: in the hat slice
  scar    his palette in ochar_scared_pals
  code    his sound files' letters (S<code>.BIN, F<code>216.BIN ...);  bank: his Win95 sound bank
  voice   his voice group;  sdx2: special-move sounds for the SDX2 voice
  text    the opponent line on the select screen;  suits: his palettes (character_palettes_1, 2)"""
from collections import namedtuple
W = namedtuple('W', 'ft dir base art cut scar code bank voice sdx2 text suits')
WHO = dict(
    kano=W(0, 'KANO', 'KANO', 'KN', 'KN', 'KNSCAR_P', 'KANO', 'kano', 'EB', ('ST_KANO_SKNIFE', 'ST_KANO_BALL', 'ST_KANO_AX'), 'KANO', ('KANORED_P', 'KANOBLU_P')),
    sonya=W(1, 'SONYA', 'SONYA', 'SN', 'SB', 'SBSCAR_P', 'SB', 'sonya', 'GI', ('ST_SONYA_RINGS', 'ST_SONYA_BIKE', 'ST_SONYA_FLY'), 'SONYA', ('SBGREEN_P', 'SBLTBLU_P')),
    jax=W(2, 'JAX', 'JAX', 'JX', 'JX', 'JXSCAR_P', 'JX', 'jax', 'EB', ('ST_JAX_CANNON', 'ST_JAX_BLURR', 'ST_JAX_GROUND'), 'JAX', ('JAXPRP_P', 'JZXGRN_P')),
    indian=W(3, 'INDIAN', 'IND', 'IN', 'IN', 'INSCAR_P', 'IN', 'indian', 'DF', ('ST_IND_ARROW_FIRE', 'ST_IND_AXE_UP', 'ST_IND_SHADOW_SHLD'), 'NIGHTWOLF', ('INBLU_P', 'INYEL_P')),
    subzero=W(4, 'SUBZERO', 'SUBZERO', 'SZ', 'SZ', 'SZSCAR_P', 'SZ', 'subzero', 'JH', (), 'SUB-ZERO', ('SZBLU_P', 'SZBLUGR_P')),
    swat=W(5, 'SWAT', 'SWAT', 'SW', 'OB', 'OBSCAR_P', 'SW', 'swat', 'VP', ('ST_SWAT_BOMB_THROW', 'ST_SWAT_ZOOM', 'ST_SWAT_STICK'), 'STRYKER', ('OLTBLU_P', 'OBRED_P')),
    lia=W(6, 'LIA', 'LIA', 'LI', 'LI', 'LIASCAR_P', 'LI', 'lia', 'GI', ('ST_LIA_FIREBALL', 'ST_LIA_FLY_UP', 'ST_LIA_FLY_ACROSS'), 'SINDEL', ('LPRP_P', 'LBLU_P')),
    robo1=W(7, 'ROBO1', 'ROBO1', 'RB', 'RB', 'SMSCAR_P', 'R1', 'robo1', 'RO', ('ST_ROBO_FAST_ROCKET', 'ST_ROBO_CRUISE_ROCKET', 'ST_ROBO_DROP'), 'SEKTOR', ('R1PAL1_P', 'R1PAL2_P')),
    robo2=W(8, 'ROBO2', 'ROBO2', 'RB', 'RB', 'CYSCAR_P', 'R2', 'robo2', 'RO', ('ST_ROBO_NET', 'ST_ROBO_EXPLODE', 'ST_ROBO_IMPLODE'), 'CYRAX', ('R2PAL1_P', 'R2PAL2_P')),
    lao=W(9, 'LAO', 'LAO', 'KL', 'KL', 'KLSCAR_P', 'LAO', 'kunglao', 'JH', (), 'KUNG LAO', ('KUNG_P', 'KUNGBLU_P')),
    tusk=W(10, 'TUSK', 'TUSK', 'TS', 'TR', 'TRSCAR1_P', 'TR', 'tusk', 'VP', ('ST_TUSK_ZAP', 'ST_TUSK_BLURR', 'ST_TUSK_SAW'), 'KABAL', ('TSKTAN_P', 'TSBLU_P')),
    sheeva=W(11, 'SHEEVA', 'SHEEVA', 'SG', 'SH', 'SHSCAR_P', 'SG', 'sheeva', 'SG', ('ST_SG_ZAP', 'ST_SG_ZAP_START', 'ST_SG_POUNCE'), 'SHEEVA', ('FGRED_P', 'FGBLUE_P')),
    shang=W(12, 'SHANG', 'SHANG', 'ST', 'TS', 'TSSCAR_P', 'ST', 'shang', 'EB', ('ST_ST_CANNON', 'ST_ST_SUMMON', 'ST_ST_MORPH'), 'SHANG TSUNG', ('TSYEL_P', 'TSRED_P')),
    liukang=W(13, 'LKANG', 'LKANG', 'LK', 'LU', 'TSSCAR_P', 'LK', 'liukang', 'KA', ('ST_LK_FIRE', 'ST_LK_SUPER_KICK'), 'LIU KANG', ('LKRED_P', 'LKYELO_P')),
    smoke=W(14, 'ROBO3', 'ROBO3', 'RB', 'SM', 'SMSCAR_P', 'R3', 'smoke', 'RO', ('ST_ROBO_SPEAR', 'ST_ROBO_DROP'), 'SMOKE', ('SMOKE1_P', 'SMOKE2_P')),
)
BY_FT = {w.ft: k for k, w in WHO.items()}
VOICES = ('JH', 'EB', 'SG', 'GI', 'DF', 'VP', 'RO', 'KA')   # rt_snd167.c s225_group's order
