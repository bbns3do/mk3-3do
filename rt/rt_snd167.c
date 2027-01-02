/* v167 sound effects: the match's resident ADP4 bank played on three DSP
   voices through mixer8x2. Replaces the sound stubs in rt_sys.c when
   RT167_SOUND is defined.

   Bank: SOUND/SNDGRAVE.BIN, built by tools/make_audio167.py.
   Voices: a new sound reuses a voice already playing the same sound, then a
   free voice, then steals the lowest-priority voice (oldest first) unless
   every voice is playing something more important. */
#ifdef RT167_SOUND
/* v189: the Street and Bridge tunes carry the wind (tools/make_music167.py
   --ambient-*), stored at 256/scale of full level; --wind-sfx keeps v188's
   wind on an effect voice and the unmixed tunes. */
#ifdef RT189_WIND_SFX
#define S189_STRT_SCALE 256
#define S189_BRIG_SCALE 256
#else
#define S189_STRT_SCALE 520
#define S189_BRIG_SCALE 496
#endif
/* v190: the stage tunes come from the user's soundtrack files, which have no
   "Fight!" (tools/make_music190.py): played from the first note, looping at
   their own seamless point, at the gain scale the builder recorded.
   --ps1-music (RT190_PS1_MUSIC) keeps the PlayStation tracks with the skip. */
#include "music190.h"
#ifdef RT189_WIND_SFX
#define M190_STRTX_SCALE M190_STRTNW_SCALE
#define M190_STRTX_LOOP M190_STRTNW_LOOP
#define M190_BRIGX_SCALE M190_BRIGNW_SCALE
#define M190_BRIGX_LOOP M190_BRIGNW_LOOP
#else
#define M190_STRTX_SCALE M190_STRT_SCALE
#define M190_STRTX_LOOP M190_STRT_LOOP
#define M190_BRIGX_SCALE M190_BRIG_SCALE
#define M190_BRIGX_LOOP M190_BRIG_LOOP
#endif
#ifdef RT190_PS1_MUSIC
#define M190_F2(X,ps1scale) 1,ps1scale,0
#else
#ifdef S216_MONO
#define M190_F2(X,ps1scale) 0,M190_##X##_SCALE,(M190_##X##_LOOP/2)   /* v216: mono files (audio167_assets/mono216) hold the same frames at 1 byte each */
#else
#define M190_F2(X,ps1scale) 0,M190_##X##_SCALE,M190_##X##_LOOP
#endif
#endif
#define M190_F(X,ps1scale) M190_F2(X,ps1scale)   /* skip, scale, loop bytes */
#if defined(RT182_SUBWAY)
#define S167_TUNE SUBW
#elif defined(RT182_STREET)
#define S167_TUNE STRTX
#define S167_PS1_SCALE S189_STRT_SCALE
#elif defined(RT179_BANK)
#define S167_TUNE BANK
#elif defined(RT198_PIT) || defined(RT245_KAHN)
#define S167_TUNE PIT
#elif defined(RT199_PORTAL)
#define S167_TUNE PORT
#elif defined(RT193_TEMPLE)
#define S167_TUNE TEMP
#elif defined(RT179_ROOF) || defined(RT176_BELL)
#define S167_TUNE ROOF
#elif defined(RT172_TOWER)
#define S167_TUNE PIT
#elif defined(RT170_SOUL)
#define S167_TUNE SOUL
#elif defined(RT168_BRIDGE)
#define S167_TUNE BRIGX
#define S167_PS1_SCALE S189_BRIG_SCALE
#else
#define S167_TUNE GRAVE
#endif
#ifndef S167_PS1_SCALE
#define S167_PS1_SCALE 256
#endif
/* v168: the stage's sound files (the Bridge or the Graveyard). */
extern void rt228_path(const char *dosname,char *path);   /* rt_gpu.c */
#if defined(RT182_SUBWAY)
#define S167_BANK_FILE "SOUND\\SNDSUBW.BIN"
#define S167_EVENT_FILE "SOUND/EVSUBW.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSSUBW.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSSUBW.BIN"   /* PlayStation track 25 (TRAIN.RAW); "Fight!" skipped */
#elif defined(RT182_STREET)
#define S167_BANK_FILE "SOUND\\SNDSTRT.BIN"
#define S167_EVENT_FILE "SOUND/EVSTRT.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSSTRT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSSTRT.BIN"   /* PlayStation track 23 (STREET.RAW); "Fight!" skipped */
#elif defined(RT179_BANK)
#define S167_BANK_FILE "SOUND\\SNDBANK.BIN"
#define S167_EVENT_FILE "SOUND/EVBANK.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSBANK.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSBANK.BIN"   /* PlayStation track 17, opens with "Fight!" (skipped) */
#elif defined(RT179_ROOF)
#define S167_BANK_FILE "SOUND\\SNDROOF.BIN"
#define S167_EVENT_FILE "SOUND/EVROOF.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSROOF.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSROOF.BIN"
/* PlayStation track 21 (as the Bell Tower): "Fight!" skipped (v182) */
#elif defined(RT199_PORTAL)   /* v199: the Hidden Portal (stage sounds skhid) */
#define S167_BANK_FILE "SOUND\\SNDPORT.BIN"
#define S167_EVENT_FILE "SOUND/EVPORT.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSPORT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSPORT.BIN"   /* TRK_HIDDEN: the user's tune */
#elif defined(RT245_KAHN)   /* v245: Shao Kahn: his speeches (stage sounds skspcial), the Pit's tune */
#define S167_BANK_FILE "SOUND\\SNDKAHN.BIN"
#define S167_EVENT_FILE "SOUND/EVKAHN.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSPIT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSPIT.BIN"
#elif defined(RT198_PIT)   /* v198: the Pit 3 (stage sounds skpit) */
#define S167_BANK_FILE "SOUND\\SNDPIT.BIN"
#define S167_EVENT_FILE "SOUND/EVPIT.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSPIT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSPIT.BIN"   /* TRK_PIT: the user's "The Pit" */
#elif defined(RT193_TEMPLE)   /* v193: the Temple (stage sounds skchurch) */
#define S167_BANK_FILE "SOUND\\SNDTEMP.BIN"
#define S167_EVENT_FILE "SOUND/EVTEMP.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSTEMP.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSTEMP.BIN"   /* the user's "In Church" (PlayStation track 22 without \"Fight!\") */
#elif defined(RT176_BELL)
#define S167_BANK_FILE "SOUND\\SNDBELL.BIN"
#define S167_EVENT_FILE "SOUND/EVBELL.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSBELL.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSBELL.BIN"
/* v182: PlayStation track 21 does have a baked-in "Fight!" (heard on the 3DO); skipped as on the other arenas */
#elif defined(RT200_NOWALL)   /* v200: Noob's Dorfen: the Soul's sound (LVL_SOUL) and, as the game plays past the Pit, TRK_HIDDEN */
#define S167_BANK_FILE "SOUND\\SNDSOUL.BIN"
#define S167_EVENT_FILE "SOUND/EVSOUL.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSPORT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSPORT.BIN"
#elif defined(RT172_TOWER)   /* v188: the Balcony on its own: the Soul's sound (one texture and sound level, LVL_SOUL) and its own tune */
#define S167_BANK_FILE "SOUND\\SNDSOUL.BIN"
#define S167_EVENT_FILE "SOUND/EVSOUL.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSPIT.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSPIT.BIN"    /* PlayStation track 19 (THEPIT.RAW); "Fight!" skipped */
#elif defined(RT170_SOUL)
#define S167_BANK_FILE "SOUND\\SNDSOUL.BIN"
#define S167_EVENT_FILE "SOUND/EVSOUL.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSSOUL.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSSOUL.BIN"
#elif defined(RT168_BRIDGE)
#define S167_BANK_FILE "SOUND\\SNDBRIG.BIN"
#define S167_EVENT_FILE "SOUND/EVBRIG.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSBRIG.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSBRIG.BIN"
#else
#define S167_BANK_FILE "SOUND\\SNDGRAVE.BIN"
#define S167_EVENT_FILE "SOUND/EVGRAVE.BIN"
#define S167_MUSIC_FILE "SOUND\\MUSGRAVE.BIN"
#define S167_MUSIC_BLOCK "SOUND/MUSGRAVE.BIN"
#endif
#ifdef RT201_SELPROG
/* v202: the select program's sound bank is the select screen's own (cursor, pick, the announcer's names) */
#undef S167_BANK_FILE
#undef S167_EVENT_FILE
#define S167_BANK_FILE "SOUND\\SNDSEL.BIN"
#define S167_EVENT_FILE "SOUND/EVSEL.BIN"
#endif
#include "types.h"
#include "mem.h"
#include "audio.h"
#include "string.h"
#include "stdio.h"
#include "rt.h"
#include "rt_s255.h"
#include "blockfile.h"
#include "io.h"
#ifdef RT255_ALOG
#define ALOG_FILE 100
#include "rt_alog.h"
#endif

extern long rt_read_disc_file(const char *dosname, void *dest, long max);
extern long rt_disc_file_size(const char *dosname);

/* [0] magic [1] state: 1 folio+instruments, 2 bank loaded, 0x80000000 off
   [2] triggers [3] started [4] dropped (all voices more important)
   [5] stolen [6] unknown id [7] event sounds requested [8] stops
   [9] errors [10] last error [11] bank bytes [12] entries [13] same-sound restarts
   [14] free-voice starts [15] stopall [16] last id [17] sfx volume
   [18] max voices busy at once [19] event id last [20..22] per-voice starts */
volatile u32 rt167s[24]={0x53313637,0};

#define S167_VOICES 3
int s248_music=256,s248_sound=256;   /* v248: the settings' levels, out of 256 (rt/rt_set248.inc) */
#define S167_GAIN (0x5000*s248_sound>>8)

typedef struct { u16 id; u8 prio, flags; u16 rate, pad; u32 off, bytes; } BankEnt;
typedef struct { Item sample; u32 dur; Item alt; u32 altdur; } EntRt;   /* v220 alt: an SDX2 copy (0: none), played on the SDX2 voice when it is free */
typedef struct { Item ins, att, lg, rg; int ent; Item cur; u32 end, start; u8 prio, rel, cut, wait; int l, r; } Voice;   /* v257: cut: stopped in the middle of an ADP4 sound; wait: the reset plays, its sound comes next */
/* v204 click-free voices. A stopped DSP instrument keeps putting out its last value. Stopping a
   voice in the middle of a waveform (to reuse it) left that value as a DC step, and the music
   stopped at a program's exit held its last value until the instruments were deleted. The DSP
   has room for one envelope instrument at most, so instead a voice's mixer gains step down to 0
   in a tight loop (a fraction of a millisecond, instead of one sample) before it stops; its held
   value is then silent. Gains go back up only after the next StartInstrument. The music voice
   is treated the same way, and its gains stay at 0 while it is stopped (filling, paused). */
volatile u32 rt204s[8]={0x53323034,0};
volatile u32 rt209q[4]={0x51323039,0};   /* v209: [1] releases without a ramp [2] voices reused with their sample */   /* [1] voice ramps (cut while playing) [2] music ramps [3] voice stops at rest [4] quiet */
#ifndef S204_STEPS
#define S204_STEPS 8   /* a TweakKnob costs ~30 us of CPU: 16 steps on every voice cost 0.5 FPS */
#endif
static void s204_ramp(Item a,Item b,int ga,int gb)   /* gains ga/gb down to 0 */
{
  int k;
  for(k=S204_STEPS-1;k>=0;k--){TweakKnob(a,ga*k/S204_STEPS);if(b>=0)TweakKnob(b,gb*k/S204_STEPS);}
}
static void s204_glide(Item a,Item b,int from,int to)   /* one gain on both knobs, from -> to */
{
  int k;
  for(k=1;k<=16;k++){int g=from+(to-from)*k/16;TweakKnob(a,g);TweakKnob(b,g);}
}

/* v215 test: bank flags bit 2 marks a sound encoded SDX2 (tools/sdx2sound215.py, 3DO's own
   SquashSnd encoder); it plays on the third voice (dcsqxdvarmono.dsp, mixer input 2) */
#ifdef RT215_SDX2
/* (the DSP has no room for a fourth voice beside the music: one of the three becomes the SDX2 voice) */
#undef S167_VOICES
#ifndef S216_ADPV
#define S216_ADPV 2      /* v216: voices for ADP4 sounds (adpcmvarmono) */
#endif
#ifndef S216_SDXV
#define S216_SDXV 1      /* v216: voices for SDX2 sounds (dcsqxdvarmono) */
#endif
#define S167_VOICES S216_ADPV
#define S167_NV (S167_VOICES+S216_SDXV)
#else
#define S167_NV S167_VOICES
#endif
static Voice s167_v[S167_NV];
volatile u32 rt220a[4]={0x41323230,0};   /* v220: [1] SDX2 copies played [2] copies added [3] files or copies refused */
/* v218: the FZ-1 sound check (pause screen), built only with --sound-check218; not in the Subway (its program is at the size cap) */
#if defined(RT218_SOUNDCHECK) && defined(RT206_FPSCLOCK) && !defined(RT182_SUBWAY)
#define RT218_SNDCHK
#endif
/* v218: a sound's length is kept in 1/1024 s (EntRt.dur) and turned into audio-clock ticks when it
   starts. s167_tick: GetAudioRate()'s whole hertz, as before. Test discs: rt218_fix (up while paused)
   uses the audio clock as measured against the video fields instead (an FZ-1 played the effects one
   at a time; the pause screen shows the numbers, rt218_text) */
static u32 s167_tick=240;
#ifdef RT218_SNDCHK
static Item s218_pr[S167_NV];
static s32 s218_last[S167_NV];
static u32 s218_busy[S167_NV],s218_live[S167_NV],s218_go[S167_NV],s218_max,s218_frames;
static s32 s218_peak[S167_NV];
static u32 s218_loud[S167_NV];
static u32 s218_c0[4];   /* v218d: rt167s stop-all, stop-by-id, steals, drops at the last unpause */   /* v218c: frames whose output was 1000 or more (about -30 dB of full scale) */
int rt218_knob;                      /* v218f: left while paused: every start sets the voice's mixer gains, and again two ticks later */
static u8 s218_pend[S167_NV];
static int s218_lv=-1;static s32 s218_pp;static u32 s218_pl;   /* v218f: the last up-press test: its voice, peak, audible frames */
static int s218_tid[3],s218_tstep=-1;static u32 s218_tms;   /* v218b: right while paused, the three-voice test */
volatile u32 rt218d[4]={0x44323138,0};   /* [1] measured clock [2] GetAudioCyclesUsed [3] probes made */
#endif
static u32 s218_dur(u32 q)
{
  u32 t=s167_tick;
  return q*t/1024+2;
}
static Item s167_mix=-1, s167_dec=-1;
static u8 *s167_bank;
#ifdef RT201_FIGHT
/* v201: the bank's last samples (its last rt201_host_len bytes, MK3FIGHT.HST) sit in the
   launcher's own memory page, which it otherwise leaves empty; its command line gives where.
   The samples are only read (by the audio DMA), so they need not be ours. */
const u8 *rt201_host;long rt201_host_len;
static long s243_room;   /* v243: the bank's size here */
static long s201_split;
volatile u32 rt201h[4]={0x48323031};   /* [1] hosted bytes in use, [2] bank bytes read here, [3] refusals */
#endif
static BankEnt *s167_ent;
static EntRt *s167_rt;
static s16 *s167_map;
static int s167_n, s167_maxid=-1, s167_vol=127, s167_ok;

/* event sounds (end of round, finisher lines): one block-aligned slot, read
   asynchronously from SOUND/EVGRAVE.BIN when the game asks for a line.
   rt167e: [0] magic [1] requests [2] reads started [3] reads done [4] played
   [5] played from slot without a read [6] stale/dropped [7] read errors
   [8] last request id [9] ms from request to start (last) [10] max */
volatile u32 rt167e[14]={0x45313637,0};   /* v182: [12] events dropped for a more important one, [13] its id */
#ifdef RT200_NOWALL
#define S167_SLOT 22528   /* v226: "It's official. You suck." (385) is 21,480 bytes; only Noob's Dorfen plays it */
#else
#define S167_SLOT 18688   /* v215: the largest event line on any bank is 18,668 bytes (SNDPIT 434, with its pre-roll); tools/build_windows.py stops a build whose banks need more */
#endif
static u8 *s167_slot;
#ifdef RT201_FIGHT
static int s256_lent;extern int rt248_up;void rt256_slot(int lend);   /* v256: lent to the pause menu */
#endif
/* v216: the slot is read in whole disc blocks ((bytes+2047)&~2047), so it is allocated in whole
   blocks too; at 18,688 bytes an event line over 18,432 bytes overran it by up to 1,792 bytes
   (found at the Temple fatality: it zeroed the next allocation, a fighter's frame record) */
#define S167_SLOT_ALLOC ((S167_SLOT+2047)&~2047)
static BlockFile s167_evf;
static Item s167_evreq=-1;
static int s167_ev_in=-1, s167_ev_loading=-1, s167_ev_pending=-1, s167_ev_pan=64;
static int s216_ev_wait;   /* v216: the pending line waits for the line playing to end (a finisher name after "<fighter> wins") */
static u32 s167_ev_asked;
extern u32 rt167_vbl(void);
#ifdef RT63_BENCH
volatile u32 rt167q[32];static int s167_qn;
#endif
#ifdef RT63_BENCH
static void s167_q(u32 v){rt167q[s167_qn&31]=v|((u32)rt167_vbl()<<20&0x0ff00000u);s167_qn++;}
#else
#define s167_q(v) ((void)0)
#endif
static u32 m_elapsed_t0;static int m_elapsed_on;
static void m_open(void);static void m_alloc(void);
#ifdef RT205_DIAG
extern void rt_debug(const char *fmt, ...);
#define D205 rt_debug
int rt205_nosnd;   /* v205 diagnostic: the launcher's "no sound" choice */
static void s167_err(Err e){rt167s[9]++;rt167s[10]=(u32)e;if(rt167s[9]<=4)rt_debug("sound error %x",(int)e);}
#else
static void s167_err(Err e){rt167s[9]++;rt167s[10]=(u32)e;}
#define D205 (void)
#endif
volatile u32 rt167m[8]={0x4d313637,0};
static u32 s167_free(void)
{
  MemInfo d,v;AvailMem(&d,MEMTYPE_DRAM);AvailMem(&v,MEMTYPE_VRAM);
  return (u32)d.minfo_SysFree+d.minfo_TaskFree+v.minfo_SysFree+v.minfo_TaskFree;
}

static void s167_open(void)
{
  int i;char name[12];
  if(s167_ok)return;
#ifdef RT205_DIAG
  if(rt205_nosnd){D205("sound off (launcher)");return;}
#endif
  S255(rt167m[1]=s167_free());
  D205("snd: open audio folio");
  if(OpenAudioFolio()<0){s167_err(-1);rt167s[1]=0x80000000;return;}
  D205("snd: load mixer, decoder");
  S255(rt167m[2]=s167_free());
  s167_mix=LoadInstrument("mixer8x2.dsp",0,100);
#if defined(RT215_SDX2) && S216_ADPV==0
  s167_dec=0;   /* v216: no ADP4 voice, no ADP4 decoder (its DSP room goes to SDX2 voices) */
#else
  s167_dec=LoadInstrument("decodeadpcm.dsp",0,100);
#endif
  if(s167_mix<0){s167_err(s167_mix);rt167s[1]=0x80000000;return;}
  if(s167_dec<0){s167_err(s167_dec);rt167s[1]=0x80000000;return;}
  D205("snd: load voices");
  for(i=0;i<S167_NV;i++){
#ifdef RT218_SDXFIRST
    /* v218: the SDX2 voices load before the ADP4 voices (same mixer inputs). On an FZ-1 the third ADP4
       voice loaded straight after the first two played a quiet garble (the Up test on the v218 sound-check
       discs; Opera plays it clean); loaded after the SDX2 voice, all three play */
    Voice *v=&s167_v[(i+S216_SDXV)%S167_NV];int vi=(int)(v-s167_v);
#define i vi
#else
    Voice *v=&s167_v[i];
#endif
    v->ins=LoadInstrument(i<S167_VOICES?"adpcmvarmono.dsp":"dcsqxdvarmono.dsp",0,100);v->att=-1;v->cur=-1;v->ent=-1;v->end=0;
    if(v->ins<0){s167_err(v->ins);rt167s[1]=0x80000000;return;}
    v->rel=1;v->l=v->r=0;
    strcpy(name,"Input0");name[5]=(char)('0'+i);
    if(ConnectInstruments(v->ins,"Output",s167_mix,name)<0)s167_err(-2);
    strcpy(name,"LeftGain0");name[8]=(char)('0'+i);v->lg=GrabKnob(s167_mix,name);
    strcpy(name,"RightGain0");name[9]=(char)('0'+i);v->rg=GrabKnob(s167_mix,name);
    if(v->lg<0 || v->rg<0)s167_err(-3);
#ifdef RT209_QUIET
    else{TweakKnob(v->lg,0);TweakKnob(v->rg,0);}   /* v209: the gains match v->l/v->r (0) from the start: starts set only changed gains */
#endif
#ifdef RT218_SDXFIRST
#undef i
#endif
  }
#ifdef RT218_SNDCHK
  for(i=0;i<S167_NV;i++){s218_pr[i]=CreateProbe(s167_v[i].ins,"Output",NULL);if(s218_pr[i]>=0)rt218d[3]++;}
#endif
  D205("snd: start mixer");
  if(StartInstrument(s167_mix,NULL)<0)s167_err(-4);
  D205("snd: mixer running; music voice");
  S255(rt167m[3]=s167_free());
  s167_ok=1;rt167s[1]=1;
  m_open();
  D205("snd: open done");
}

#if defined(RT225_ROSTER) && !defined(RT201_SELPROG)
/* v225: the arena's bank holds only the common sounds; the match's two fighters bring their own
   (tools/fighter_snd225.py): a voice group's file once, the yell while shaken for the opponent of a
   fighter who shakes, each fighter's special moves. Death screams come with the finishers (s225_death).
   s225r: [1] files [2] sounds added [3] bytes [4] refused */
typedef struct {signed char ch,group;char code[6];} Fighter225;   /* v228: code: the letters in his files' names (tools/who228.py) */
static const Fighter225 s225_f[]={
  {0,1,"KANO"},  {1,3,"SB"},  {2,1,"JX"},  {3,4,"IN"},  {4,0,"SZ"},  {5,5,"SW"},  {6,3,"LI"},  {7,6,"R1"},  {8,6,"R2"},  {9,0,"LAO"},  {10,5,"TR"},  {11,2,"SG"},  {12,1,"ST"},  {13,7,"LK"},  {14,6,"R3"},
#ifdef RT245_KAHN
  {16,8,"SK"},     /* v245: Shao Kahn */
#endif
  {15,-1,"MO"},   /* v244: Motaro: no voice group (mksound.c ochar_voice_groups), his own sounds; no finishers */
  {17,0,""},   /* v226: Noob Saibot: the voices of Sub-Zero and Kung Lao (noob.lcd); no special moves, no finishers */
};
static const char s225_voice[]="JHEBSGGIDFVPROKAHN";   /* the voice groups' letters, two each */
/* a sound file's name: S SSZ.BIN, F FSZ216.BIN, G FSZ220S.BIN, B FBSZ224.BIN, A FASZ224.BIN (sdx2: ...S.BIN); a voice group:
   V its voices, X its yell while shaken, D its death scream. One buffer: use it before the next call */
static const char *s228_name(int kind,const Fighter225 *f,int sdx2)
{
  static char n[24];char v[3];
  v[0]=s225_voice[2*f->group];v[1]=s225_voice[2*f->group+1];v[2]=0;
  if(kind=='V' || kind=='X' || kind=='D')sprintf(n,"SOUND\\%c%s.BIN",kind,v);
  else if(kind=='S' || kind=='L')sprintf(n,"SOUND\\%c%s.BIN",kind,f->code);
  else if(kind=='F')sprintf(n,"SOUND\\F%s%s.BIN",f->code,sdx2?"220S":"216");
  else sprintf(n,"SOUND\\F%c%s224%s.BIN",kind,f->code,sdx2?"S":"");
  return n;
}
static const Fighter225 *s225_get(int ch)
{
  int i;for(i=0;i<(int)(sizeof(s225_f)/sizeof(s225_f[0]));i++)if(s225_f[i].ch==ch)return &s225_f[i];
  return 0;
}
volatile u32 s225r[5]={0x53323235,0};
#define S225_ROOM 48   /* table room for the fighters' sounds */
static int s225_n;     /* entries the tables were allocated for */
static void s225_add(const char *f)
{
  long size,room;u8 *b;u32 *h;BankEnt *fe;int i,j,n;
  size=rt_disc_file_size(f);room=(size+2047)&~2047L;
  if(size<16 || !(b=(u8*)AllocMem(room,MEMTYPE_AUDIO))){s225r[4]++;s167_err(-30);rt_fatal("fighter sounds");return;}
  if(rt_read_disc_file(f,b,room)<size || ((u32*)b)[0]!=0x53313637u){s225r[4]++;s167_err(-31);rt_fatal("fighter sounds read");return;}
  h=(u32*)b;n=(int)h[1];fe=(BankEnt*)(b+16);s225r[1]++;s225r[3]+=(u32)room;
  for(i=0;i<n && s167_n<s225_n;i++){
    BankEnt *e=&fe[i];int x=(e->flags&4)!=0,k=s167_n;
    if(e->id>s167_maxid || s167_map[e->id]>=0 || !e->bytes)continue;
    s167_ent[k]=*e;s167_rt[k].sample=-1;
    for(j=0;j<i;j++)if(fe[j].off==e->off && fe[j].rate==e->rate && s167_map[fe[j].id]>=0){s167_rt[k].sample=s167_rt[s167_map[fe[j].id]].sample;break;}
    if(s167_rt[k].sample<0)s167_rt[k].sample=CreateSampleVA(AF_TAG_ADDRESS,b+h[2]+e->off,AF_TAG_NUMBYTES,e->bytes,
      AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,x?e->bytes:e->bytes*2,
      AF_TAG_COMPRESSIONTYPE,x?ID_SDX2:ID_ADP4,AF_TAG_COMPRESSIONRATIO,x?2:4,TAG_END);
    if(s167_rt[k].sample<0){s167_err(s167_rt[k].sample);continue;}
    s167_rt[k].dur=(e->bytes*(x?1:2)*1024u)/e->rate;
    s167_map[e->id]=(s16)k;s167_n++;s225r[2]++;
  }
}
/* v228: the two fighters with the largest pictures in the arenas with the largest programs leave little memory: then
   their special moves' sounds come in ADPCM, half the size (tools/fighter_snd225.py L files). [0] what would be free */
#ifndef S228_LATER
#define S228_LATER 90112   /* what is allocated after this (the music's buffer, the explosion's pictures, the arena's own...) besides the fighters' pictures: by arena, tools/build_windows.py */
#endif
#define S228_LOW 45056
volatile long s228_free[2];
static int s228_tight(const Fighter225 *a,const Fighter225 *b)
{
  extern long rt228_need(int);extern unsigned long rt216_free_now(void);
  long f=(long)rt216_free_now()-rt228_need(a->ch)-(b==a?0:rt228_need(b->ch));
  if(a->code[0])f-=rt_disc_file_size(s228_name('S',a,0));
  if(b!=a && b->code[0])f-=rt_disc_file_size(s228_name('S',b,0));
  s228_free[0]=f;return f<S228_LATER+S228_LOW;
}
static void s225_match(void)
{
  extern unsigned short p1_char;extern int rt_opponent(void);
  const Fighter225 *a=s225_get(p1_char),*b=s225_get(rt_opponent());BankEnt *ne;EntRt *nr;
  if(!a || !b){rt_fatal("fighter without sounds");return;}
  s225_n=s167_n+S225_ROOM;
  ne=(BankEnt*)AllocMem(s225_n*sizeof(BankEnt),MEMTYPE_ANY);nr=(EntRt*)AllocMem(s225_n*sizeof(EntRt),MEMTYPE_ANY|MEMTYPE_FILL);
  if(!ne || !nr){rt_fatal("fighter sound tables");return;}
  memcpy(ne,s167_ent,s167_n*sizeof(BankEnt));memcpy(nr,s167_rt,s167_n*sizeof(EntRt));
  FreeMem(s167_rt,s167_n*sizeof(EntRt));s167_ent=ne;s167_rt=nr;
  if(a->group>=0)s225_add(s228_name('V',a,0));if(b->group!=a->group && b->group>=0)s225_add(s228_name('V',b,0));
#define SHAKES(f) ((f)->ch==0 || (f)->ch==8)   /* Kano shakes the other; Cyrax's net (r_net) */
  if(SHAKES(a) && b->group>=0)s225_add(s228_name('X',b,0));
  if(SHAKES(b) && (!SHAKES(a) || b->group!=a->group))s225_add(s228_name('X',a,0));
#ifdef RT245_KAHN
  if(b->ch==16 && a->group>=0)s225_add(s228_name('D',a,0));   /* v245: Shao Kahn's hammer makes them scream (mkreact.c r_sk_hammer) */
#endif
  {int k=s228_tight(a,b)?'L':'S';s228_free[1]=k;if(a->code[0])s225_add(s228_name(k,a,0));if(b!=a && b->code[0])s225_add(s228_name(k,b,0));}
}
#endif
static void s167_load(void)
{
  long size;u32 *h;int i;u32 base,tick;
  if(s167_bank || !s167_ok)return;
  S255(rt167m[4]=s167_free());
  size=rt_disc_file_size(S167_BANK_FILE);
  if(size<16){s167_err(-5);return;}
  {long room=(size+2047)&~2047L,got,need=size;
#ifdef RT201_FIGHT
   if(rt201_host && rt201_host_len>0 && rt201_host_len<size-16){s201_split=size-rt201_host_len;need=s201_split;room=(need+2047)&~2047L;}else rt201_host=0;
   rt201h[2]=(u32)room;
#endif
   D205("snd: bank %d bytes",(int)room);
   s167_bank=(u8*)AllocMem(room,MEMTYPE_AUDIO);
#ifdef RT201_FIGHT
   s243_room=room;
#endif
   if(!s167_bank){s167_err(-6);rt_fatal("sound bank does not fit");}
#ifdef RT201_FIGHT
   if(rt201_host){
     /* v201: only the first part; the rest is the launcher's (LoadFileHere wants the whole file) */
     BlockFile bf;Item rq;char path[48];got=-1;memset(&bf,0,sizeof(bf));
     rt228_path(S167_BANK_FILE,path);
     D205("snd: block read %s",path);
     if(OpenBlockFile(path,&bf)>=0){
       if((rq=CreateBlockFileIOReq(bf.fDevice,0))>=0){if(AsynchReadBlockFile(&bf,rq,s167_bank,room,0)>=0 && WaitIO(rq)>=0)got=room;DeleteItem(rq);}
       CloseBlockFile(&bf);}
     D205("snd: block read got %d",(int)got);
   } else
#endif
   got=rt_read_disc_file(S167_BANK_FILE,s167_bank,room);
   if(got<need){s167_err(got);rt_fatal("sound bank read");}}
  h=(u32*)s167_bank;
  if(h[0]!=0x53313637u){s167_err(-8);rt_fatal("sound bank magic");}
  s167_n=(int)h[1];base=h[2];
  s167_ent=(BankEnt*)(s167_bank+16);
#ifdef RT201_FIGHT
  /* the split must fall between samples, after the table; otherwise read the rest here after all */
  if(rt201_host){int bad=16+s167_n*(int)sizeof(BankEnt)>s201_split;
    for(i=0;i<s167_n && !bad;i++){u32 a=base+s167_ent[i].off,b=a+s167_ent[i].bytes;if(!(s167_ent[i].flags&1) && s167_ent[i].bytes && a<(u32)s201_split && b>(u32)s201_split)bad=1;}   /* event lines live in the event file */
    if(bad){rt201h[3]++;rt201_host=0;rt_fatal("v201 hosted sound split");}
    rt201h[1]=(u32)rt201_host_len;}
#endif
  for(i=0;i<s167_n;i++)if(s167_ent[i].id>s167_maxid)s167_maxid=s167_ent[i].id;
  D205("snd: event file");
  memset(&s167_evf,0,sizeof(s167_evf));
  s167_slot=(u8*)AllocMem(S167_SLOT_ALLOC,MEMTYPE_AUDIO);
  {char path[48];rt228_path(S167_EVENT_FILE,path);if(s167_slot && OpenBlockFile(path,&s167_evf)<0){FreeMem(s167_slot,S167_SLOT_ALLOC);s167_slot=0;}}
  if(s167_slot){
    s167_evreq=CreateBlockFileIOReq(s167_evf.fDevice,0);
    if(s167_evreq<0){s167_err(s167_evreq);CloseBlockFile(&s167_evf);}
  } else s167_err(-11);
  if(s167_evreq<0 && s167_slot){FreeMem(s167_slot,S167_SLOT_ALLOC);s167_slot=0;}
  s167_map=(s16*)AllocMem((s167_maxid+1)*sizeof(s16),MEMTYPE_ANY);
  s167_rt=(EntRt*)AllocMem(s167_n*sizeof(EntRt),MEMTYPE_ANY|MEMTYPE_FILL);
  if(!s167_map || !s167_rt){s167_err(-9);rt_fatal("sound tables");}
  memset(s167_map,0xff,(s167_maxid+1)*sizeof(s16));
  tick=(u32)(GetAudioRate()>>16);if(!tick)tick=240;s167_tick=tick;
  D205("snd: %d samples",(int)s167_n);
  for(i=0;i<s167_n;i++){
    BankEnt *e=&s167_ent[i];int j;
    s167_map[e->id]=(s16)i;s167_rt[i].sample=-1;
    if(e->flags&1){
      if(s167_slot && e->bytes && e->bytes<=S167_SLOT){
        /* v228: its sample is made as it plays (s228_line): fifteen fighters' lines are some seventy items, and
           the system took another 32 KB of memory to hold them all */
        s167_rt[i].dur=(e->bytes*2*1024u)/e->rate;
      }
      continue;
    }
    if(!e->bytes)continue;
    for(j=0;j<i;j++)if(s167_ent[j].bytes && s167_ent[j].off==e->off && s167_ent[j].rate==e->rate){s167_rt[i].sample=s167_rt[j].sample;break;}
    if(s167_rt[i].sample<0){
#ifdef RT201_FIGHT
      if(rt201_host && base+e->off>=(u32)s201_split)
#ifdef RT215_SDX2
      {int x=(e->flags&4)!=0;   /* v216g: an SDX2 sound can sit in the launcher's part of the bank too */
        s167_rt[i].sample=CreateSampleVA(AF_TAG_ADDRESS,rt201_host+(base+e->off-s201_split),AF_TAG_NUMBYTES,e->bytes,
          AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,x?e->bytes:e->bytes*2,
          AF_TAG_COMPRESSIONTYPE,x?ID_SDX2:ID_ADP4,AF_TAG_COMPRESSIONRATIO,x?2:4,TAG_END);}
#else
        s167_rt[i].sample=CreateSampleVA(AF_TAG_ADDRESS,rt201_host+(base+e->off-s201_split),AF_TAG_NUMBYTES,e->bytes,
          AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
          AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
#endif
      else
#endif
#ifdef RT215_SDX2
      if(e->flags&4)
      s167_rt[i].sample=CreateSampleVA(AF_TAG_ADDRESS,s167_bank+base+e->off,AF_TAG_NUMBYTES,e->bytes,
        AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes,
        AF_TAG_COMPRESSIONTYPE,ID_SDX2,AF_TAG_COMPRESSIONRATIO,2,TAG_END);
      else
#endif
      s167_rt[i].sample=CreateSampleVA(AF_TAG_ADDRESS,s167_bank+base+e->off,AF_TAG_NUMBYTES,e->bytes,
        AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
        AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
      if(s167_rt[i].sample<0){s167_err(s167_rt[i].sample);continue;}
    }
    s167_rt[i].dur=(e->bytes*((e->flags&4)?1:2)*1024u)/e->rate;
  }
#if defined(RT225_ROSTER) && !defined(RT201_SELPROG)
  s225_match();
#endif
  D205("snd: music ring");
  m_alloc();
#ifdef RT205_DIAG
  {extern int rt205_alive(void);D205("snd: loaded (alive %d)",rt205_alive());}
#endif
  S255(rt167m[5]=s167_free());
  rt167s[1]=2;rt167s[11]=(u32)size;rt167s[12]=(u32)s167_n;
}

static void s167_voice(int i,int pan);
static void s204_go(Voice *v,int best,int i,int pan);
/* Called by s167_play for an event sound. Returns 1 if it is in the slot and
   may play now; otherwise queues it for rt167_sound_tick. */
/* v182: event lines share one slot, and loading a new one halts the one
   playing. Rank 3: "<fighter> wins" (above every other sound); 2: the other
   announcer calls (Fight!, Finish him, Fatality, Flawless, mercy...); 1: the
   crowd and Shao Kahn reactions to big hits, the train. A request ranked below
   the event playing, loading or waiting is dropped. */
#ifdef RT216_FATALTEST
volatile u32 s216pl[124]={0x5f9a3c71}; extern volatile unsigned long rt216ft[];   /* test: unique (outcome<<16|sound id, tick): 1 not in the bank, 3 announcer line waits or dropped, 4 no sample, 5 played, 6 announcer played */
static void s216_pl(int id,int o){extern volatile unsigned long rt63_bench[];u32 k_;if(!rt216ft[3] && !(rt216ft[7]&16))return;for(k_=0;k_<s216pl[1]&&(s216pl[2+2*k_]&0xffffff)!=(((u32)o<<16)|(u16)id);k_++);if(k_==s216pl[1]&&k_<60){s216pl[2+2*k_]=((u32)o<<16)|(u16)id;s216pl[3+2*k_]=rt63_bench[2];s216pl[1]++;}}
#define S216_PL(o) s216_pl(id,o);
static int s224_mn;
#define S216_MUS(k) s216_pl((k)+10*(++s224_mn%50),8);   /* v224 test: music start (900), fade (901), stop (902), loop start (903); +10 per call */
#define S216_PLI(i,o) s216_pl(s167_ent[i].id,o);
#else
#define S216_PL(o)
#define S216_MUS(k)
#define S216_PLI(i,o)
#endif
static int s167_ev_rank(int id)
{
  if((id>=448 && id<=464) || id==385)return 3;   /* 385 (v226): "It's official. You suck.": Noob Saibot wins */
  if(id==466 || id==344 || id==345 || (id>=387 && id<=390) || id==393 || id==394 || id==413 || id==434 || (id>=467 && id<=484))return 2;
  return 1;
}
static int s167_ev_busy(void)
{
  int k,r=0;u32 now=GetAudioTime();
  for(k=0;k<S167_VOICES;k++)if(s167_v[k].ent>=0 && s167_v[k].end>now && (s167_ent[s167_v[k].ent].flags&1)){int q=s167_ev_rank(s167_ent[s167_v[k].ent].id);if(q>r)r=q;}
  if(s167_ev_pending>=0){int q=s167_ev_rank(s167_ent[s167_ev_pending].id);if(q>r)r=q;}
  if(s167_ev_loading>=0){int q=s167_ev_rank(s167_ent[s167_ev_loading].id);if(q>r)r=q;}
  return r;
}
static int s167_ev_ok(int i,int pan)
{
  rt167s[7]++;rt167s[19]=s167_ent[i].id;rt167e[1]++;rt167e[8]=s167_ent[i].id;
  if(s167_ev_rank(s167_ent[i].id)<s167_ev_busy()){
#ifdef RT216_FINISH
    /* v216: "Fatality" (and the other finisher names) comes right after "<fighter> wins", which is
       still playing: it waits for it instead of being dropped (one line slot). Only behind a line
       that is playing: a more important line waiting or loading still wins */
    {int id=s167_ent[i].id,r=s167_ev_rank(id),q=0;
     if(s167_ev_pending>=0)q=s167_ev_rank(s167_ent[s167_ev_pending].id);
     if(s167_ev_loading>=0 && s167_ev_rank(s167_ent[s167_ev_loading].id)>q)q=s167_ev_rank(s167_ent[s167_ev_loading].id);
     if(((id>=387 && id<=390) || id==393 || id==394
#ifdef RT245_KAHN
         || (id>=336 && id<=339)   /* v271: Shao Kahn's own speeches: he can start one, pointing, while "Fight!" is still heard */
#endif
         ) && r>=q && s167_slot){
       s167_q(0x10000u|id);s167_ev_pending=i;s167_ev_pan=pan;s167_ev_asked=rt167_vbl();s216_ev_wait=1;S216_PLI(i,10)return 0;}}
#endif
    rt167e[12]++;rt167e[13]=s167_ent[i].id;S216_PLI(i,8)return 0;}
  if(s167_ent[i].id==466){m_elapsed_on=1;m_elapsed_t0=rt167_vbl();}
  s167_q(0x10000u|s167_ent[i].id);
#ifdef RT201_FIGHT
  if(s256_lent && !rt248_up)rt256_slot(0);
#endif
  if(!s167_slot)return 0;
  if(s167_ev_in==i && s167_ev_loading<0){rt167e[5]++;rt167e[4]++;return 1;}
  s167_ev_pending=i;s167_ev_pan=pan;s167_ev_asked=rt167_vbl();s216_ev_wait=0;
  return 0;
}
/* v257: ADP4 decodes each value from the one before. A voice cut in the middle of a sound and started again at once may still hold
   something of it (an FZ-1 had static under "Sub-Zero wins", which with two booms starts on cut voices), and the next sound plays with
   an offset of thousands, clipping. So a cut voice first plays these 192 codes, 4 ms, with its gains at 0: up against the decoder's stop from
   wherever it is, down to exactly 0, silence (tools/lead257.py makes them). The sound itself starts at the next picture (s257_tick). */
static const u32 s257_codes[24]={
  0x77777777u,0x77777777u,0x7777b880u,0x80088008u,0x08808008u,0x08808008u,0x80080880u,0x08808008u,
  0x08800880u,0x08800880u,0x08800880u,0x08800880u,0x80808008u,0x08080808u,0x08080808u,0x08080808u,
  0x08080808u,0x08080808u,0x08080808u,0x08080808u,0x08080808u,0x08080808u,0x08080808u,0x08080808u};
static Item s257_smp=-1;static u8 s257_pan[S167_VOICES];
volatile u32 rt257[4]={0x52535435};   /* [1] resets played [2] sounds started after one */
static void s204_release(Voice *v)
{
  if(v<s167_v+S167_VOICES && !v->rel && (v->wait || (int)(v->end-GetAudioTime())>-3))v->cut=1;
  v->wait=0;
  if(v->rel)return;
  s167_q(0x40000u|(u32)(v-s167_v)<<12);
  /* also once it has finished: a finished voice holds its last value too, and on the DSP that
     can be far from 0 (a few thousand), so its gains always step down */
#ifdef RT209_NORAMP
  /* v209 experiment, off: a finished voice whose sound ends near silence (bank flags bit 1,
     tools/quiet209.py) without the ramp. Not silent: the emulator's DSP still gave a 0.5 ms blip
     of about 800 on the restart, so the held value is not the decoded tail */
  if(v->ent>=0 && (s167_ent[v->ent].flags&2) && (int)(v->end-GetAudioTime())<=0){
    StopInstrument(v->ins,NULL);v->rel=1;S255(rt209q[1]++);return;}
#endif
  if(v->l||v->r){s204_ramp(v->lg,v->rg,v->l,v->r);S255(rt204s[(int)(v->end-GetAudioTime())>0?1:3]++);}
  StopInstrument(v->ins,NULL);
  v->rel=1;v->l=v->r=0;
}
static void s167_halt(Voice *v)
{
  s204_release(v);v->end=0;v->ent=-1;
}

#ifdef S216_STATS
/* v216 test: [1] SDX2 plays asked [2] dropped (its voice busy with a more important sound) [3] cut one short [4] test plays */
volatile u32 rt216x[8]={0x58323136,0};
#endif
static void s167_play(int id,int pan)
{
  int i;BankEnt *e;
  rt167s[2]++;rt167s[16]=(u32)id;
  if(!s167_bank)return;
#ifdef RT225_ROSTER
  /* v228: Smoke's spear asks for the crusher's second smoosh as sound 268, which only finisher files have; his own
     bank has the same recording as 264 (the PC game asked for 268 too, and the throw was silent) */
  if(id==268 && id<=s167_maxid && s167_map[268]<0)id=264;
#endif
#if defined(RT216_FATALTEST) || defined(RT184_MOVES)
  if(id<0 || id>s167_maxid || s167_map[id]<0){static volatile u32 un[18]={0x554e4b31};u32 k;for(k=0;k<un[1]&&un[2+k]!=(u32)id;k++);if(k==un[1]&&k<16){un[2+k]=(u32)id;un[1]++;}}
#endif
  if(id<0 || id>s167_maxid || s167_map[id]<0){rt167s[6]++;S216_PL(1)return;}
  i=s167_map[id];e=&s167_ent[i];
#ifdef RT215_SDX2
  /* v220: a finisher sound with an SDX2 copy takes the SDX2 voice when it is free (a fourth voice
     once the match is over), else its ADP4 copy goes the usual way */
  if(s167_rt[i].alt>0 && s167_v[S167_VOICES].end<=GetAudioTime()){
    Voice *v=&s167_v[S167_VOICES];s204_release(v);s204_go(v,S167_VOICES,i,pan);rt220a[1]++;return;}
#endif
  if((e->flags&1) && !s167_ev_ok(i,pan)){S216_PL(3)return;}
  if(s167_rt[i].sample<0 && !(e->flags&1)){S216_PL(4)return;}
  S216_PL((e->flags&1)?6:5)
  s167_voice(i,pan);
}
/* v228: the sample item of announcer line i, whose sound is in the slot now: one item at a time */
static int s228_made=-1;
static void s228_drop(void)
{
  int k;Item old;
  if(s228_made<0 || !(s167_ent[s228_made].flags&1) || (old=s167_rt[s228_made].sample)<0)return;
  for(k=0;k<S167_NV;k++)if(s167_v[k].cur==old){
    Voice *v=&s167_v[k];s204_release(v);StopInstrument(v->ins,NULL);
    if(v->att>=0)DetachSample(v->att);v->att=-1;v->cur=-1;v->end=0;}
  DeleteItem(old);s167_rt[s228_made].sample=-1;
}
static void s228_line(int i)
{
  BankEnt *e=&s167_ent[i];
  if(s228_made!=i)s228_drop();
  s167_rt[i].sample=CreateSampleVA(AF_TAG_ADDRESS,s167_slot,AF_TAG_NUMBYTES,e->bytes,
    AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
    AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
  if(s167_rt[i].sample<0)s167_err(s167_rt[i].sample);
  s228_made=i;
}
#ifdef RT201_FIGHT
/* v256: a pause stops the music and every sound, so the announcer's buffer (20 KB) holds nothing that is heard: the pause menu
   takes its place (rt/rt_set248.inc), and it comes back when the menu is gone. lend 1: given up; 0: taken back */
void rt256_slot(int lend)
{
  if(lend && s167_slot){
    if(s167_ev_loading>=0)WaitIO(s167_evreq);
    s167_ev_loading=s167_ev_in=s167_ev_pending=-1;s228_drop();s228_made=-1;
    FreeMem(s167_slot,S167_SLOT_ALLOC);s167_slot=0;s256_lent=1;
  } else if(!lend && s256_lent && (s167_slot=(u8*)AllocMem(S167_SLOT_ALLOC,MEMTYPE_AUDIO))!=0)s256_lent=0;
}
#endif
/* v242: the arena's closing music (TUNE_END_*), played as a round ends without a finisher. "<fighter> wins" comes six ticks
   later and took its voice, or it got none: the lowest priority in the bank. Now it takes one from anything and keeps it */
#define S242_END(id) ((id)>=438 && (id)<=447)
static void s167_voice(int i,int pan)
{
  int best,pr;u32 now;BankEnt *e=&s167_ent[i];Voice *v;
  /* v239: an announcer's call takes a voice from anything else. "Fatality" was dropped when every voice was at a sound
     more important than it by the bank: body parts landing (Kabal's pump, Jax's boot, Stryker's taser) */
  pr=(e->flags&1) && s167_ev_rank(e->id)>=2?7:S242_END(e->id)?8:e->prio;
  if((e->flags&1) && s167_rt[i].sample<0){s228_line(i);if(s167_rt[i].sample<0)return;}
  now=GetAudioTime();
#ifdef RT215_SDX2
  /* v216h: an SDX2 sound goes straight to the SDX2 voices; the ADP4 voice choice below is for ADP4
     sounds only (with no ADP4 voice it used to compare against voice 0, an SDX2 voice, and could drop it) */
  if(e->flags&4){   /* v215: an SDX2 sound plays on an SDX2 voice; v216: a free one, else the least important */
#ifdef S216_STATS
#define S216_N(i) rt216x[i]++
#else
#define S216_N(i)
#endif
#if S216_SDXV==1
    best=S167_VOICES;S216_N(1);
    if(s167_v[best].end>now){
      if(s167_v[best].prio>pr){S216_N(2);return;}
      S216_N(3);
    }
#else
    int k;best=S167_VOICES;S216_N(1);
    for(k=S167_VOICES;k<S167_NV;k++)if(s167_v[k].end<=now){best=k;break;}
    if(k==S167_NV){
      for(k=S167_VOICES+1;k<S167_NV;k++){Voice *a=&s167_v[k],*b=&s167_v[best];
        if(a->prio<b->prio || (a->prio==b->prio && a->end<b->end))best=k;}
      if(s167_v[best].prio>pr){S216_N(2);return;}
      S216_N(3);
    }
#endif
  }
  else
#endif
  {
  /* v203: a free voice first, even when the same sound is still playing: stopping a voice in
     the middle of its waveform is a click (moving the select cursor retriggered its sound on the
     same voice every step) */
#ifdef RT209_QUIET
  /* v209: a free voice that already holds this sample first: no DetachSample/AttachSample */
  for(best=0;best<S167_VOICES;best++)if(s167_v[best].end<=now && s167_v[best].cur==s167_rt[i].sample)break;
  if(best<S167_VOICES)S255(rt209q[2]++);
  else
#endif
  for(best=0;best<S167_VOICES;best++)if(s167_v[best].end<=now)break;
  if(best<S167_VOICES)rt167s[14]++;
  else{
    for(best=0;best<S167_VOICES;best++)if(s167_v[best].ent==i)break;
    if(best<S167_VOICES)rt167s[13]++;
    else{
      int k;best=0;
      /* the lowest priority; among equals the one closest to its end (the smallest cut) */
      for(k=1;k<S167_VOICES;k++){
        Voice *a=&s167_v[k],*b=&s167_v[best];
        if(a->prio<b->prio || (a->prio==b->prio && a->end<b->end))best=k;
      }
      if(s167_v[best].prio>pr){rt167s[4]++;return;}
      rt167s[5]++;
    }
  }
  }
  v=&s167_v[best];
  s204_release(v);    /* (a quick gain ramp if it is still playing) */
  s204_go(v,best,i,pan);
}
static void s204_go(Voice *v,int best,int i,int pan)
{
  BankEnt *e=&s167_ent[i];int g,l,r,busy=0;u32 now=GetAudioTime();
  Item smp=s167_rt[i].sample;u32 dq=s167_rt[i].dur;
#ifdef RT215_SDX2
  if(best>=S167_VOICES && s167_rt[i].alt>0){smp=s167_rt[i].alt;dq=s167_rt[i].altdur;}   /* v220: its SDX2 copy */
#endif
  s167_q(0x80000u|(u32)best<<14|(s167_ent[i].id&0x3fff));
  if(best<S167_VOICES && v->cut){
    v->cut=0;
    if(s257_smp<0)s257_smp=CreateSampleVA(AF_TAG_ADDRESS,s257_codes,AF_TAG_NUMBYTES,sizeof(s257_codes),AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,
      AF_TAG_FRAMES,sizeof(s257_codes)*2,AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
    if(s257_smp>=0){
      if(v->att>=0)DetachSample(v->att);
      v->att=AttachSample(v->ins,s257_smp,NULL);v->cur=v->att<0?-1:s257_smp;
      if(v->att>=0 && StartInstrumentVA(v->ins,AF_TAG_RATE,0x8000,AF_TAG_AMPLITUDE,0x7fff,TAG_END)>=0){
        v->rel=0;v->wait=1;s257_pan[best]=(u8)(pan<0?0:pan>127?127:pan);v->ent=i;v->prio=e->prio;v->start=now;v->end=now+4+s218_dur(dq);
        if(S242_END(e->id))v->prio=8;
        if((e->flags&1) && s167_ev_rank(e->id)>=2)v->prio=7;
        S255(rt257[1]++);return;}
    }
  }
#ifdef RT209_QUIET
  if(!v->rel)   /* (s204_release has just stopped it) */
#endif
  StopInstrument(v->ins,NULL);
  if(v->cur!=smp){
    if(v->att>=0)DetachSample(v->att);
    v->att=AttachSample(v->ins,smp,NULL);
    if(v->att<0){s167_err(v->att);v->cur=-1;v->end=0;return;}
    v->cur=smp;
  }
  if(pan<0)pan=0;if(pan>127)pan=127;
  g=S167_GAIN*s167_vol/127;
  l=pan<=64?g:g*(127-pan)/63;
  r=pan>=64?g:g*pan/64;
  if(StartInstrumentVA(v->ins,AF_TAG_RATE,(u32)e->rate*0x8000u/44100u,AF_TAG_AMPLITUDE,0x7fff,TAG_END)<0){s167_err(-10);v->end=0;return;}
#ifdef RT209_QUIET
#ifdef RT218_SNDCHK
  if(rt218_knob){TweakKnob(v->lg,l);TweakKnob(v->rg,r);s218_pend[best]=2;}else
#endif
  {if(v->l!=l)TweakKnob(v->lg,l);if(v->r!=r)TweakKnob(v->rg,r);}v->l=l;v->r=r;   /* v209: (gains left up by a quiet release) */
#else
  TweakKnob(v->lg,l);TweakKnob(v->rg,r);v->l=l;v->r=r;   /* after the start: never on a held value */
#endif
  v->rel=0;
  v->ent=i;v->prio=e->prio;v->start=now;v->end=now+s218_dur(dq);
  if(S242_END(e->id))v->prio=8;
  if((e->flags&1) && s167_ev_rank(e->id)>=2)v->prio=7;   /* v182: nothing steals "<fighter> wins"; v239: nor the announcer's other calls */
  rt167s[3]++;rt167s[20+best]++;
#ifdef RT218_SNDCHK
  s218_go[best]++;
#endif
  for(i=0;i<S167_VOICES;i++)if(s167_v[i].end>now)busy++;
  if(e->flags&1){u32 d=rt167_vbl()-s167_ev_asked;rt167e[9]=d;if(d>rt167e[10])rt167e[10]=d;}
  if((u32)busy>rt167s[18])rt167s[18]=(u32)busy;
}

/* ------------------------------------------------------------ music stream
   SOUND/MUSGRAVE.BIN: SDX2 stereo at 22,050 Hz (2 bytes per frame). A 32 KiB
   ring of four 8 KiB chunks plays as one looping sample on dcsqxdhalfstereo
   (mixer inputs 6/7). The play position comes from the audio clock; a chunk
   is refilled by an asynchronous read once the voice has left it. If the
   reads fall behind (a long blocking load), the voice stops and restarts
   when the ring is full again.
   rt167u: [0] magic [1] state 0 off 1 filling 2 playing 3 paused
   [2] starts [3] chunks read [4] underruns [5] read errors [6] gain
   [7] last track asked [8] tracks ignored [9] fades [10] position (bytes)
   [11] most chunks ahead [12] fewest chunks ahead while playing */
volatile u32 rt167u[16]={0x55313637,0};
#ifdef S216_MONO
/* v216: mono SDX2 music (1 byte a frame): 4 KiB chunks hold the time 8 KiB stereo chunks did,
   so the 16 KiB ring buffers as long as the stereo 32 KiB one and every chunk-based timing holds */
#define M_CHUNK 4096
#define M_BPF 1
#else
#define M_CHUNK 8192
#define M_BPF 2
#endif
#define M_NCH 4
#define M_RING (M_CHUNK*M_NCH)
#define M_RATE 22050
#define M_SKIP_FIGHT (8*M_CHUNK)   /* 1.486 s */
#if defined(RT182_SUBWAY)
#define TRK_GRAVE167 37     /* mksound.h TRK_SUBWAY (PlayStation track 25, TRAIN.RAW) */
#elif defined(RT182_STREET)
#define TRK_GRAVE167 43     /* mksound.h TRK_STREET (PlayStation track 23, STREET.RAW) */
#elif defined(RT179_BANK)
#define TRK_GRAVE167 40     /* mksound.h TRK_BANK (PlayStation track 17, BANK.RAW) */
#elif defined(RT198_PIT) || defined(RT245_KAHN)
#define TRK_GRAVE167 46     /* mksound.h TRK_PIT, the Win95 tune table for BKGD_PIT_MOD */
#elif defined(RT199_PORTAL)
#define TRK_GRAVE167 18     /* mksound.h TRK_HIDDEN (SPECIALM.RAW) */
#elif defined(RT193_TEMPLE)
#define TRK_GRAVE167 29     /* mksound.h TRK_CHURCH (Win95 CD numbering; PlayStation track 22, CHRUCH.RAW) */
#elif defined(RT179_ROOF) || defined(RT176_BELL)
#define TRK_GRAVE167 34     /* mksound.h TRK_ROOF (Win95 CD numbering; PlayStation track 21, ROOF.RAW) */
#elif defined(RT200_NOWALL)
#define TRK_GRAVE167 18     /* mksound.h TRK_HIDDEN: get_background_tune for any arena past the Pit */
#elif defined(RT172_TOWER)
#define TRK_GRAVE167 46     /* mksound.h TRK_PIT (Win95 CD numbering; PlayStation track 19), mkmain.c tune table for BKGD_TOWER_MOD */
#elif defined(RT170_SOUL)
#define TRK_GRAVE167 24     /* mksound.h TRK_SOUL (Win95 CD numbering; PlayStation track 20) */
#elif defined(RT168_BRIDGE)
#define TRK_GRAVE167 21     /* mksound.h TRK_BRIDGE (Win95 CD numbering; PlayStation track 28) */
#else
#define TRK_GRAVE167 2      /* mksound.h TRK_GRAVE (Win95 CD numbering; PlayStation track 27) */
#endif
static u8 *m_ring;
static Item m_ins=-1,m_smp=-1,m_att=-1,m_req=-1,m_gl=-1,m_gr=-1,m_amp=-1;
static int m_gain,m_knob=-1;   /* v204 m_knob: what the mixer has; 0 while the voice is stopped */
static void m_halt(void)   /* v204: the music's gains step down to 0 before the voice stops */
{
  s167_q(0xC0000u);
  if(m_gl>=0 && m_knob>0){s204_ramp(m_gl,m_gr,m_knob,m_knob);S255(rt204s[2]++);}
  else if(m_gl>=0){TweakKnob(m_gl,0);TweakKnob(m_gr,0);}
  m_knob=0;
  StopInstrument(m_ins,NULL);
}
static BlockFile m_file;
static u32 m_fsize,m_floop,m_fstart;     /* bytes, multiples of M_CHUNK */
static int m_state,m_inflight;
static u32 m_next;                       /* next absolute chunk to read */
static u32 m_t0,m_rate,m_played;         /* audio time at start, ticks/s, bytes before t0 */
/* v188: play position from the exact audio clock rate (16.16 Hz). The clock is
   derived from the 44.1 kHz DAC (about 239.67 Hz by default); v167-v187 used the
   whole-number part, which ran 0.28% ahead of the music and, after about a
   minute of continuous play, refilled the ring over data not yet played. */
static u32 m_rate16,m_rq,m_rr,m_last,m_frames,m_frem;
volatile u32 rt188a[8]={0x41313838,0};   /* [1] GetAudioRate (16.16) [2] frames/tick*65536 quotient [3] position resyncs */
static int m_target,m_from;       /* gain 0..0x7fff (m_gain: above) */
static u32 m_fade_t0,m_fade_len;
static u32 m_resume_chunk;

static u32 m_file_off(u32 n)
{
  u32 o=m_fstart+n*M_CHUNK;
  if(o<m_fsize)return o;
  return m_floop+(o-m_fsize)%(m_fsize-m_floop);
}
static void m_set_gain(int g)
{
  if(g<0)g=0;if(g>0x7fff)g=0x7fff;
  m_gain=g;rt167u[6]=(u32)g;
  if(m_state!=2)g=0;
  if(g==m_knob)return;
  /* v204: while the music plays, a change of gain (a fade's step each frame, the gain going up
     as the voice starts) glides over 16 steps instead of jumping in one sample */
  if(m_gl>=0){if(m_state==2 && m_knob>=0)s204_glide(m_gl,m_gr,m_knob,g);else{TweakKnob(m_gl,g);TweakKnob(m_gr,g);}}
  m_knob=g;
}
static int m_vol_gain(int vol);
static void m_open(void)
{
  if(m_ins>=0)return;
#ifdef S216_MONO
  /* v216 test: mono music (one SDX2 channel to both mixer inputs) */
  m_ins=LoadInstrument("dcsqxdhalfmono.dsp",0,100);
  if(m_ins<0){s167_err(m_ins);return;}
  if(ConnectInstruments(m_ins,"Output",s167_mix,"Input6")<0 ||
     ConnectInstruments(m_ins,"Output",s167_mix,"Input7")<0)s167_err(-20);
#else
  m_ins=LoadInstrument("dcsqxdhalfstereo.dsp",0,100);
  if(m_ins<0){s167_err(m_ins);return;}
  if(ConnectInstruments(m_ins,"LeftOutput",s167_mix,"Input6")<0 ||
     ConnectInstruments(m_ins,"RightOutput",s167_mix,"Input7")<0)s167_err(-20);
#endif
  m_gl=GrabKnob(s167_mix,"LeftGain6");m_gr=GrabKnob(s167_mix,"RightGain7");
  {Item a=GrabKnob(s167_mix,"RightGain6"),b=GrabKnob(s167_mix,"LeftGain7");
   if(a>=0)TweakKnob(a,0);if(b>=0)TweakKnob(b,0);}
  m_gain=0;m_knob=-1;m_set_gain(0);
}
/* Tracks this build streams (Win95 CD numbering), their files, and whether the
   PlayStation track opens with the baked-in "Fight!" call. */
typedef struct {int trk;const char *dos,*blk;int skip,scale;u32 loop;} M167Track;   /* v190 loop: bytes (0: the game's loop sector) */   /* v189 scale: gain x scale/256 (tracks mixed with an ambient loop are stored quieter) */
static const M167Track m_tracks[]={
#if defined(RT201_SELPROG)
  /* v202: the select program plays only the select tune (the arenas' tunes are in their folders) */
  {8,"SOUND\\MUSSEL.BIN","SOUND/MUSSEL.BIN",0,256,0},     /* TRK_SELECT, PlayStation track 7 */
#elif defined(RT182_KNOCK)
  {37,"SOUND\\MUSSUBW.BIN","SOUND/MUSSUBW.BIN",M190_F(SUBW,256)},   /* TRK_SUBWAY, PlayStation track 25 */
  {143,"SOUND\\MUSTHRS.BIN","SOUND/MUSTHRS.BIN",0,256,0},  /* TRK_THRUSUB (renumbered, knock179.h), track 24 */
  {43,"SOUND\\MUSSTRT.BIN","SOUND/MUSSTRT.BIN",M190_F(STRTX,S189_STRT_SCALE)},   /* TRK_STREET, track 23: Street rounds (v189: wind mixed in) */
#elif defined(RT179_KNOCK)
  {40,"SOUND\\MUSBANK.BIN","SOUND/MUSBANK.BIN",M190_F(BANK,256)},   /* TRK_BANK, PlayStation track 17 */
  {134,"SOUND\\MUSTHRU.BIN","SOUND/MUSTHRU.BIN",0,256,0},  /* TRK_THRUBANK (renumbered, knock179.h), track 18 */
  {34,"SOUND\\MUSROOF.BIN","SOUND/MUSROOF.BIN",M190_F(ROOF,256)},   /* TRK_ROOF, track 21: Rooftop rounds */
#elif defined(RT172_KNOCK)
  {24,"SOUND\\MUSSOUL.BIN","SOUND/MUSSOUL.BIN",M190_F(SOUL,256)},   /* TRK_SOUL, PlayStation track 20 */
  {34,"SOUND\\MUSTHRU.BIN","SOUND/MUSTHRU.BIN",0,256,0},   /* TRK_THRUBANK, track 18: after the knock-through */
  {46,"SOUND\\MUSPIT.BIN","SOUND/MUSPIT.BIN",M190_F(PIT,256)},     /* TRK_PIT, track 19: Balcony rounds (v188: it opens with "Fight!" too, 0.447 on the check) */
#elif defined(RT199_PORTAL) || defined(RT200_NOWALL)
  /* v199: no soundtrack file for this tune: PlayStation track 26 (SPECIALM.RAW), "Fight!" skipped,
     the game's own loop */
  {TRK_GRAVE167,S167_MUSIC_FILE,S167_MUSIC_BLOCK,1,256,0},
#else
  {TRK_GRAVE167,S167_MUSIC_FILE,S167_MUSIC_BLOCK,M190_F(S167_TUNE,S167_PS1_SCALE)},
#endif
#if defined(RT245_KAHN) && defined(S216_MONO)
  {9,"SOUND\\MUSYWIN.BIN","SOUND/MUSYWIN.BIN",0,256,0},   /* v245: TRK_YOUWIN (mksound.h), PlayStation track 9, YOUWIN.RAW */
#endif
#if defined(RT216_FINISH) && defined(S216_MONO) && !defined(RT201_SELPROG)
  /* v224: the babality's music (TRK_BABYP3, PlayStation track 5, BABALITY.RAW), streamed once the
     babality's loads are done (nothing else reads the disc then) */
  {5,"SOUND\\MUSBABY.BIN","SOUND/MUSBABY.BIN",0,256,0},
  {4,"SOUND\\MUSFRND.BIN","SOUND/MUSFRND.BIN",0,256,0},   /* TRK_FRIENDP1 (mksound.h), PlayStation track 15, FRIEND1.RAW */
  {116,"SOUND\\MUSSKFR.BIN","SOUND/MUSSKFR.BIN",0,256,0},   /* v224: TRK_FRIENDP3 (-1 in mksound.h), PlayStation track 16, SKFRIEND.RAW: Shao Kahn's friendship speech */
  {16,"SOUND\\MUSANIM.BIN","SOUND/MUSANIM.BIN",0,256,0},   /* TRK_ANIMALP1 (mksound.h), PlayStation track 3, ANIMAL1.RAW */
#endif
#if defined(RT201_FIGHT) && defined(S216_MONO)
  {3,"CONT\\BUYIN.BIN","CONT/BUYIN.BIN",0,256,0},   /* v243: TRK_BUYIN (mksound.h), PlayStation track 8, BUYIN.RAW: the continue screen (rt_cont243.inc) */
  {243,"CONT\\OVERT.BIN","CONT/OVERT.BIN",0,256,0},   /* v243: TUNE_GAMEOVER, sound 435 of gameover.lcd */
#endif
#if defined(RT201_PSEL) && !defined(RT201_SELPROG)
  /* v201: the select screen (TRK_SELECT): no soundtrack file for it, PlayStation track 7 (SELECTSC.RAW), the game's own loop */
  {8,"SOUND\\MUSSEL.BIN","SOUND/MUSSEL.BIN",0,256,0},     /* TRK_SELECT (mksound.h) */
#endif
};
static const M167Track *m_cur;
static int m_vol_gain(int vol)
{
  long g;
  if(vol<=0)return 0;
  g=(long)vol*0x6000/0x3cff;
  g=g*s248_music>>8;   /* v248 */
  if(m_cur)g=g*m_cur->scale/256;   /* v189: tracks stored quieter to leave room for the mixed-in wind */
  return g>0x7fff?0x7fff:(int)g;
}
static int m_open_track(const M167Track *t)
{
  long size;
  if(t==m_cur)return 0;
  if(m_inflight>=0){WaitIO(m_req);m_inflight=-1;}
  if(m_cur){if(m_req>=0){DeleteItem(m_req);m_req=-1;}CloseBlockFile(&m_file);m_cur=0;}
  size=rt_disc_file_size(t->dos);
  if(size<M_RING*2){s167_err(-21);return -1;}
  memset(&m_file,0,sizeof(m_file));
  {char path[48];rt228_path(t->blk,path);if(OpenBlockFile(path,&m_file)<0){s167_err(-23);return -1;}}
  m_req=CreateBlockFileIOReq(m_file.fDevice,0);
  if(m_req<0){s167_err(-24);return -1;}
  m_fsize=(u32)size&~(M_CHUNK-1);m_cur=t;
  return 0;
}
static void m_alloc(void)
{
  if(m_ring || m_ins<0)return;
  m_ring=(u8*)AllocMem(M_RING,MEMTYPE_AUDIO|MEMTYPE_FILL);
  if(!m_ring){s167_err(-22);return;}
  if(m_open_track(&m_tracks[0])<0){FreeMem(m_ring,M_RING);m_ring=0;return;}
  m_smp=CreateSampleVA(AF_TAG_ADDRESS,m_ring,AF_TAG_NUMBYTES,M_RING,AF_TAG_CHANNELS,M_BPF,AF_TAG_WIDTH,2,
    AF_TAG_FRAMES,M_RING/M_BPF,AF_TAG_COMPRESSIONTYPE,ID_SDX2,AF_TAG_COMPRESSIONRATIO,2,
    AF_TAG_SUSTAINBEGIN,0,AF_TAG_SUSTAINEND,M_RING/M_BPF,TAG_END);
  if(m_smp<0){s167_err(-24);return;}
  m_att=AttachSample(m_ins,m_smp,NULL);
  if(m_att<0)s167_err(m_att);
  m_rate16=(u32)GetAudioRate();if(m_rate16<(100u<<16))m_rate16=240u<<16;
  m_rate=m_rate16>>16;
  m_rq=((u32)M_RATE*65536u)/m_rate16;m_rr=((u32)M_RATE*65536u)%m_rate16;   /* 22050*65536 fits in 32 bits */
  rt188a[1]=m_rate16;rt188a[2]=m_rq;
  m_inflight=-1;
}
static u32 m_pos(void)       /* absolute bytes played since chunk 0 */
{
  u32 now=GetAudioTime(),d=now-m_last;
  m_last=now;
  while(d){                         /* frames += d * 22050 / rate, remainder carried */
    u32 s=d>64?64:d;d-=s;
    m_frames+=s*m_rq;m_frem+=s*m_rr;
    if(m_frem>=m_rate16){m_frames+=m_frem/m_rate16;m_frem%=m_rate16;}
  }
  return m_played+m_frames*M_BPF;
}
static void m_fill_from(u32 chunk)   /* (re)start buffering at an absolute chunk (multiple of M_NCH) */
{
  if(m_state==2)m_halt();
  m_resume_chunk=chunk;m_next=chunk;m_state=1;
}
static u32 s224_t0,s224_len;
#ifdef T226_MEAS   /* test: kind (1 asked, 2 fade, 3 stop, 4 ended) | track, GetAudioTime, bytes played */
volatile u32 rt226m[2+3*24]={0x32323654};static u32 rt226trk;
static u32 m_pos(void);
#define T226_LOG(kind) do{int k_=rt226m[1]%24;rt226m[1]++;rt226m[2+3*k_]=((u32)(kind)<<24)|((u32)m_state<<16)|rt226trk;rt226m[3+3*k_]=GetAudioTime();rt226m[4+3*k_]=m_state==2?m_pos():0;}while(0)
#else
#define T226_LOG(kind) do{}while(0)
#endif
static int m_once;     /* v226: the friendship's tune and speech play once: m_tick stops them at their end */

/* v224: ms of the tune still to play (0: none playing); the friendship's bonus waits on it */
volatile u32 rt224tl[6]={0x544c3234};   /* test: [1] calls [2] m_state [3] length ms [4] elapsed ms */
int rt224_tune_left_ms(void)
{
  u32 r,el;
  S255(rt224tl[1]++);S255(rt224tl[2]=(u32)m_state);S255(rt224tl[3]=s224_len);
  if(m_state!=1 && m_state!=2)return 0;
  /* v226: a tune that plays once: what is left of the sound itself. The clock below runs from the request, so
     the disc's seek and the first reads were cut off the tune's end */
  if(m_once){u32 n=m_fsize-m_fstart,at;if(m_state==1)return (int)s224_len;at=m_pos();return at<n?(int)((n-at)/M_BPF*10u/(M_RATE/100))+1:0;}
  r=(u32)(GetAudioRate()>>16);if(!r)r=240;
  el=(GetAudioTime()-s224_t0)*1000u/r;S255(rt224tl[4]=el);
  return el<s224_len?(int)(s224_len-el):0;
}
static void m_start(int trk,int vol,int sector,int fade_ms,int loop_sector)
{
  const M167Track *t=0;int i;
  rt167u[7]=(u32)trk;
  for(i=0;i<(int)(sizeof(m_tracks)/sizeof(m_tracks[0]));i++)if(m_tracks[i].trk==trk)t=&m_tracks[i];
  if(!t){rt167u[8]++;return;}
  if(!m_ring)return;
  if(m_state==2)m_halt();
  m_state=0;
  if(m_inflight>=0){WaitIO(m_req);m_inflight=-1;}
  if(m_open_track(t)<0)return;
  m_fstart=((u32)sector*M_RATE/75*M_BPF)&~(M_CHUNK-1);if(m_fstart>=m_fsize)m_fstart=0;
  /* The PlayStation tracks open with Shao Kahn's "Fight!" (0-1.46 s), over the
     music: there the music started at the fight call. This build starts the
     tune at the round reset and plays "Fight!" itself (tsound 0x10), so with
     --ps1-music it skips the voice. The v190 tunes have no call (skip 0). */
  if(t->skip && m_fstart<M_SKIP_FIGHT)m_fstart=M_SKIP_FIGHT;
  m_floop=t->loop?t->loop:((u32)loop_sector*M_RATE/75*M_BPF)&~(M_CHUNK-1);if(m_floop>=m_fsize)m_floop=0;   /* v190: the tune's own seamless point */
  s224_t0=GetAudioTime();s224_len=((m_fsize-m_fstart)/M_BPF)*10u/(M_RATE/100);   /* v224: when the tune started, its length (ms) */
  m_target=m_vol_gain(vol);
  m_from=0;m_fade_len=fade_ms>0?(u32)fade_ms:0;m_fade_t0=rt167_vbl();
  m_set_gain(m_fade_len?0:m_target);
  rt167u[2]++;rt167u[12]=99;
  m_once=trk==4 || trk==116 || trk==243
#ifdef RT245_KAHN
    || trk==9   /* v245: "you win" */
#endif
    ;
#ifdef T226_MEAS
  rt226trk=(u32)trk;
#endif
  T226_LOG(1);
  m_fill_from(0);
}
static void m_stop(void)
{
  T226_LOG(3);
  if(m_state==2)m_halt();
  m_state=0;
}
static void m_tick(void)
{
  u32 pos;
  if(!m_ring)return;
  if(m_inflight>=0){
    IOReq *io;
    if(!CheckIO(m_req))return;
    io=(IOReq*)LookupItem(m_req);
    if(io && io->io_Error<0)rt167u[5]++;
    m_inflight=-1;m_next++;rt167u[3]++;
  }
  /* gain ramp (ms) */
  if(m_fade_len){
    u32 e=rt167_vbl()-m_fade_t0;
    if(e>=m_fade_len){m_fade_len=0;m_set_gain(m_target);rt167u[9]++;}
    else m_set_gain(m_from+(int)((long)(m_target-m_from)*(long)e/(long)m_fade_len));
  }
  if(m_state==0 || m_state==3)return;
  if(m_state==1){
    if(m_next<m_resume_chunk+M_NCH){
      if(AsynchReadBlockFile(&m_file,m_req,m_ring+(m_next%M_NCH)*M_CHUNK,M_CHUNK,m_file_off(m_next))<0){rt167u[5]++;m_state=0;return;}
      m_inflight=1;return;
    }
    m_played=m_resume_chunk*M_CHUNK;m_t0=GetAudioTime();m_last=m_t0;m_frames=0;m_frem=0;rt188a[3]++;
    if(StartInstrument(m_ins,NULL)<0){s167_err(-25);m_state=0;return;}
    m_state=2;m_set_gain(m_gain);   /* v204: the gain once it plays */
    return;
  }
  pos=m_pos();rt167u[10]=pos;
  /* the files end with 0.1 s of silence: stop inside it, before the ring comes round to the start */
  if(m_once && pos+M_RATE/20*M_BPF>=m_fsize-m_fstart){T226_LOG(4);m_halt();m_state=0;return;}
  if(pos>=m_next*M_CHUNK){          /* playing data that never arrived */
    rt167u[4]++;
    m_fill_from((pos/M_CHUNK+M_NCH-1)/M_NCH*M_NCH);
    return;
  }
  {u32 ahead=m_next-pos/M_CHUNK;if(ahead>rt167u[11])rt167u[11]=ahead;if(ahead<rt167u[12])rt167u[12]=ahead;}
  /* chunk m_next goes where chunk m_next-M_NCH played; that one must be finished */
  if(pos>=(m_next-M_NCH+1)*M_CHUNK){
    if(AsynchReadBlockFile(&m_file,m_req,m_ring+(m_next%M_NCH)*M_CHUNK,M_CHUNK,m_file_off(m_next))<0){rt167u[5]++;return;}
    m_inflight=1;
  }
}

/* Main-stack poll from the presentation loop: finish/start event reads. */
#ifdef RT218_SNDCHK
static void s218_sample(void)
{
  u32 now=GetAudioTime(),vb=rt167_vbl();int k,b=0;
  if(!s167_ok)return;
  s218_frames++;
  for(k=0;k<S167_NV;k++){
    s32 x;
    if(s167_v[k].end>now){s218_busy[k]++;if(k<S167_VOICES)b++;}
    if(s218_pend[k] && --s218_pend[k]==0 && s167_v[k].end>now){TweakKnob(s167_v[k].lg,s167_v[k].l);TweakKnob(s167_v[k].rg,s167_v[k].r);}
    if(s218_pr[k]>=0 && ReadProbe(s218_pr[k],&x)>=0){if(x!=s218_last[k])s218_live[k]++;s218_last[k]=x;if(x<0)x=-x;if(x>s218_peak[k])s218_peak[k]=x;if(x>=1000)s218_loud[k]++;
      if(k==s218_lv){if(x>s218_pp)s218_pp=x;if(x>=1000)s218_pl++;}}
  }
  if((u32)b>s218_max)s218_max=(u32)b;
  if(s218_tstep>=0 && s218_tstep<3 && vb-s218_tms>=600u*(u32)s218_tstep){
    static const int pan[3]={0,64,127};int j=s218_tstep++;
    if(s218_tid[j]>=0){s204_release(&s167_v[j]);s204_go(&s167_v[j],j,s218_tid[j],pan[j]);}
  }
}
static int s218_vstep,s218_vlast=-1,s218_remapped,s218_rmerr;
static void s218_pick(void)
{
  int i,j;
  for(j=0;j<3;j++)s218_tid[j]=-1;
  for(i=0;i<s167_n;i++){
    BankEnt *e=&s167_ent[i];
    if((e->flags&5) || s167_rt[i].sample<0)continue;
    for(j=0;j<3;j++)if(s218_tid[j]<0 || s167_rt[i].dur>s167_rt[s218_tid[j]].dur){
      int m;for(m=2;m>j;m--)s218_tid[m]=s218_tid[m-1];s218_tid[j]=i;break;}
  }
}
/* v218b: the three longest ADP4 effects in the bank, on voices 0, 1 and 2 (left, centre, right), 0.6 s apart */
void rt218_test(void)
{
  int j;
  if(!s167_ok || !s167_bank)return;
  s218_pick();
  for(j=0;j<3;j++)s218_peak[j]=0;
  s218_tms=rt167_vbl();s218_tstep=0;
}
void rt218_reset(void)
{
  int k;for(k=0;k<S167_NV;k++){s218_busy[k]=s218_live[k]=s218_go[k]=s218_loud[k]=0;s218_peak[k]=0;}s218_max=0;s218_frames=0;s218_tstep=-1;
  s218_c0[0]=rt167s[15];s218_c0[1]=rt167s[8];s218_c0[2]=rt167s[5];s218_c0[3]=rt167s[4];
}
/* v218e: up while paused plays one test sound, centred, on one voice: sound 1 on voices 0, 1, 2,
   then sound 3 on voices 0, 1, 2 (is it the voice or the sound?) */
void rt218_vtest(void)
{
  int k,v,id;
  if(!s167_ok || !s167_bank)return;
  if(!s218_vstep)s218_pick();   /* (each round of six: the list starts at 0, not -1, so always choose) */
  k=s218_vstep;s218_vstep=(k+1)%6;v=k%3;id=s218_tid[k<3?0:2];
  if(id<0)return;
  s204_release(&s167_v[v]);s204_go(&s167_v[v],v,id,64);s218_vlast=k;s218_lv=v;s218_pp=0;s218_pl=0;
}
/* v218h: high punch while paused unloads voice 2's instrument and loads a fresh one (same mixer input) */
void rt218_remap(void)
{
  Voice *v=&s167_v[2];Item ins;
  if(!s167_ok || S167_VOICES<3)return;
  s167_halt(v);
  if(s218_pr[2]>=0){DeleteProbe(s218_pr[2]);s218_pr[2]=-1;}
  if(v->att>=0){DetachSample(v->att);v->att=-1;}v->cur=-1;
  if(UnloadInstrument(v->ins)<0)s218_rmerr++;
  ins=LoadInstrument("adpcmvarmono.dsp",0,100);
  if(ins<0){s218_rmerr++;v->ins=-1;return;}
  v->ins=ins;
  if(ConnectInstruments(ins,"Output",s167_mix,"Input2")<0)s218_rmerr++;
  s218_pr[2]=CreateProbe(ins,"Output",NULL);
  TweakKnob(v->lg,0);TweakKnob(v->rg,0);v->l=v->r=0;v->rel=1;
  s218_remapped++;
}
/* four lines under the pause text (rt/rt_gpu.c rt217_line): the FZ-1 sound check */
void rt218_text(void)
{
  extern void rt217_line(int n,const char *s);
  char l[48];int k,n;
  rt218d[2]=(u32)GetAudioCyclesUsed();
  sprintf(l,"FRAMES %d MAX %d DSP %d ERR %d",(int)s218_frames,(int)s218_max,(int)rt218d[2],(int)rt167s[9]);rt217_line(2,l);
  /* (the pause itself is one stop-all) */
  n=sprintf(l,"KNOB %s STOPALL %d STOPID %d STEAL %d DROP %d",rt218_knob?"ON":"OFF",(int)(rt167s[15]-s218_c0[0]),(int)(rt167s[8]-s218_c0[1]),(int)(rt167s[5]-s218_c0[2]),(int)(rt167s[4]-s218_c0[3]));(void)n;rt217_line(3,l);
  n=sprintf(l,"START");for(k=0;k<S167_NV;k++)n+=sprintf(l+n," %d",(int)s218_go[k]);
  n+=sprintf(l+n," BUSY");for(k=0;k<S167_NV;k++)n+=sprintf(l+n," %d",(int)s218_busy[k]);rt217_line(4,l);
  n=sprintf(l,"LIVE");for(k=0;k<S167_NV;k++)n+=sprintf(l+n," %d",(int)s218_live[k]);
  n+=sprintf(l+n," LOUD");for(k=0;k<S167_NV;k++)n+=sprintf(l+n," %d",(int)s218_loud[k]);rt217_line(5,l);
  n=sprintf(l,"PEAK");for(k=0;k<S167_NV;k++)n+=sprintf(l+n," %d",(int)(s218_peak[k]/100));
  if(s218_tstep<0)n+=sprintf(l+n," RIGHT TEST");
  else for(k=0;k<3;k++)n+=sprintf(l+n," %d",s218_tid[k]<0?0:(int)(s167_rt[s218_tid[k]].dur*1000u/1024u));
  rt217_line(6,l);
  if(s218_vlast<0)n=sprintf(l,"UP VOICE TEST");
  else n=sprintf(l,"UP VOICE %d SOUND %d PEAK %d LOUD %d",s218_vlast%3,s218_vlast<3?1:3,(int)(s218_pp/100),(int)s218_pl);
#if defined(RT218_SDXFIRST)
  n+=sprintf(l+n," SDXFIRST");
#elif !defined(S216_MONO)
  n+=sprintf(l+n," OLD");
#endif
  if(s218_remapped)n+=sprintf(l+n," R%d",s218_remapped);
  if(s218_rmerr)n+=sprintf(l+n," ERR %d",s218_rmerr);
  rt217_line(7,l);
}
#endif
static void s257_tick(void)
{
  int k;
  for(k=0;k<S167_VOICES;k++){Voice *v=&s167_v[k];
    if(v->wait && GetAudioTime()-v->start>=2){   /* (240 a second: 4 ms have passed) */
      int i=v->ent;v->wait=0;StopInstrument(v->ins,NULL);v->rel=1;v->ent=-1;v->end=0;
      if(i>=0 && i<s167_n && s167_rt[i].sample>=0){s204_go(v,k,i,s257_pan[k]);S255(rt257[2]++);}}}
}
#ifdef RT201_FIGHT
static int s273_want=-1;
void rt273_want(int id)   /* v273: an event line that will be asked for soon (a floor breaking: src/boom273.h) */
{
  if(s167_bank && id<=s167_maxid && s167_map[id]>=0 && (s167_ent[s167_map[id]].flags&1) && s167_ev_in!=s167_map[id])s273_want=s167_map[id];
}
#endif
void rt167_sound_tick(void)
{
#ifdef RT218_SNDCHK
  s218_sample();
#endif
#ifdef S216_TEST_SDX2
  {static u32 n;if(s167_bank && ++n%240==0){rt216x[4]++;s167_play(S216_TEST_SDX2,64);}}   /* v216 test: an SDX2 sound every 4 s */
#endif
  m_tick();s257_tick();
  if(s167_evreq<0 || !s167_slot)return;   /* (v256: the pause menu has the buffer) */
  if(s167_ev_loading>=0){
    IOReq *io;
    if(!CheckIO(s167_evreq))return;
    io=(IOReq*)LookupItem(s167_evreq);
    if(io && io->io_Error<0){rt167e[7]++;s167_ev_in=-1;}
    else {s167_ev_in=s167_ev_loading;rt167e[3]++;}
    s167_ev_loading=-1;
  }
#ifdef RT201_FIGHT
  if(s273_want>=0 && s167_ev_pending<0 && !s167_ev_busy()){   /* v273: a sound wanted soon: into the buffer, unplayed */
    BankEnt *e=&s167_ent[s273_want];int k;
    for(k=0;k<S167_VOICES;k++)if(s167_v[k].ent>=0 && (s167_ent[s167_v[k].ent].flags&1))s167_halt(&s167_v[k]);
    s167_ev_in=-1;
    if(AsynchReadBlockFile(&s167_evf,s167_evreq,s167_slot,(e->bytes+2047)&~2047,e->off)>=0){s167_ev_loading=s273_want;rt167e[2]++;}
    s273_want=-1;
  }
#endif
  if(s167_ev_pending<0)return;
#ifdef RT216_FINISH
  if(s216_ev_wait){   /* v216: wait (up to 4 s) for the line playing to end, then load this one */
    int k,busy=0;u32 now=GetAudioTime();
    for(k=0;k<S167_VOICES;k++)if(s167_v[k].ent>=0 && s167_v[k].end>now && (s167_ent[s167_v[k].ent].flags&1))busy=1;
    if(busy){if(rt167_vbl()-s167_ev_asked>4000){rt167e[6]++;S216_PLI(s167_ev_pending,9)s167_ev_pending=-1;s216_ev_wait=0;}return;}
    s216_ev_wait=0;s167_ev_asked=rt167_vbl();
  }
#endif
  if(rt167_vbl()-s167_ev_asked>1500){rt167e[6]++;S216_PLI(s167_ev_pending,9)s167_ev_pending=-1;return;}   /* too late to say it (ms) */
  if(s167_ev_in==s167_ev_pending){
    int i=s167_ev_pending;s167_ev_pending=-1;rt167e[4]++;s167_q(0x20000u|s167_ent[i].id);S216_PLI(i,7)s167_voice(i,s167_ev_pan);return;
  }
  {
    int i=s167_ev_pending,k;BankEnt *e=&s167_ent[i];
    /* nothing may play the slot while it is overwritten */
    for(k=0;k<S167_VOICES;k++)if(s167_v[k].ent>=0 && (s167_ent[s167_v[k].ent].flags&1))s167_halt(&s167_v[k]);
    s167_ev_in=-1;
    if(AsynchReadBlockFile(&s167_evf,s167_evreq,s167_slot,(e->bytes+2047)&~2047,e->off)<0){rt167e[7]++;s167_ev_pending=-1;return;}
    s167_ev_loading=i;rt167e[2]++;
  }
}
/* ------------------------------------------------ game-facing entry points */
/* Instruments are loaded on the main stack at boot: LoadInstrument needs more
   stack than a game process has. The bank itself loads with the fight module. */
extern short f_music;
unsigned long PsxSoundInit(char *p)
{
  (void)p;s167_open();
  /* the port never runs the options/CMOS defaults that set the music level
     (mkinit: f_music=2, "rockin"); without it the game treats music as off */
  if(!f_music)f_music=2;
  return 0;
}
void PsxSoundLoadClear(void){}
#ifdef RT201_SELPROG
void PsxSoundLoadData(int a){(void)a;s167_load();}   /* v202: the select sounds */
#else
void PsxSoundLoadData(int a){if(a==2 /* SOUNDLOADDATA_RAND: fight module */)s167_load();}
#endif
void PsxSoundLoadDataLoadPerm(int a){(void)a;}
void PsxSoundLoadFighter1(int a){(void)a;s167_load();}
void PsxSoundLoadFighter2(int a){(void)a;s167_load();}
#ifdef RT216_FINISH
static void s224_animal(int ochar);
void PsxSoundLoadFighter1Animality(int a){s224_animal(a);}
void PsxSoundLoadFighter2Animality(int a){s224_animal(a);}
#else
void PsxSoundLoadFighter1Animality(int a){(void)a;}
void PsxSoundLoadFighter2Animality(int a){(void)a;}
#endif
#ifdef RT216_FINISH
static void s224_baby(int ochar);
void PsxSoundLoadFighter1Babality(int a){s224_baby(a);}
void PsxSoundLoadFighter2Babality(int a){s224_baby(a);}
#else
void PsxSoundLoadFighter1Babality(int a){(void)a;}
void PsxSoundLoadFighter2Babality(int a){(void)a;}
#endif
#ifdef RT216_FINISH
/* v216: the winner's fatality sound bank (SOUND/FSZ216.BIN, FLAO216.BIN: the PlayStation's
   fsubzero / fkunglao, tools/fat_snd216.py), loaded as the fatality starts, as the original does.
   Its sounds that the arena bank lacks are added to the bank's tables. Once per fight program
   (it exits after the match). rt216s: [1] loaded [2] sounds added (v224: per sound) [3] the same [4] refused */
volatile u32 rt216s[6]={0x46534e44,0};
#if defined(RT225_ROSTER) && !defined(RT201_SELPROG)
#define S225_FREE_RT if(s225_n){FreeMem(s167_ent,s225_n*sizeof(BankEnt));FreeMem(s167_rt,s225_n*sizeof(EntRt));s225_n=0;}else FreeMem(s167_rt,s167_n*sizeof(EntRt));
#else
#define S225_FREE_RT FreeMem(s167_rt,s167_n*sizeof(EntRt));
#endif
/* v224: a finisher bank (S167 format, resident sounds): the sounds the tables lack are added */
#ifdef RT215_SDX2
/* v224: each sound in a block of its own, as s220_alt_file: after a finisher's loads the free memory is
   in pieces, and one block for a whole bank (49 KB for Sub-Zero's animality) was refused */
static void s224_merge(const char *fname)
{
  BlockFile bf;Item rq;u32 *hd;int n,i,k,add=0;BankEnt *fe,*ne;EntRt *nr;u32 tick;char path[48];
  if(!fname || !s167_bank || !s167_ok || !s167_map)return;
  rt228_path(fname,path);
  if(!(hd=(u32*)AllocMem(2048,MEMTYPE_ANY))){S255(rt216s[4]++);S255(rt216s[5]=2);return;}
  memset(&bf,0,sizeof(bf));
  if(OpenBlockFile(path,&bf)<0){FreeMem(hd,2048);S255(rt216s[4]++);S255(rt216s[5]=1);return;}
  if((rq=CreateBlockFileIOReq(bf.fDevice,0))<0){CloseBlockFile(&bf);FreeMem(hd,2048);S255(rt216s[4]++);S255(rt216s[5]=1);return;}
  if(AsynchReadBlockFile(&bf,rq,hd,2048,0)<0 || WaitIO(rq)<0){S255(rt216s[4]++);S255(rt216s[5]=3);goto done;}
  if(hd[0]!=0x53313637u || hd[1]>120u){S255(rt216s[4]++);S255(rt216s[5]=4);goto done;}
  n=(int)hd[1];fe=(BankEnt*)((u8*)hd+16);
  for(i=0;i<n;i++)if(fe[i].id<=s167_maxid && s167_map[fe[i].id]<0 && fe[i].bytes && !(fe[i].flags&1))add++;
  if(!add)goto done;
  ne=(BankEnt*)AllocMem((s167_n+add)*sizeof(BankEnt),MEMTYPE_ANY);
  nr=(EntRt*)AllocMem((s167_n+add)*sizeof(EntRt),MEMTYPE_ANY|MEMTYPE_FILL);
  if(!ne || !nr){if(ne)FreeMem(ne,(s167_n+add)*sizeof(BankEnt));if(nr)FreeMem(nr,(s167_n+add)*sizeof(EntRt));S255(rt216s[4]++);S255(rt216s[5]=5);goto done;}
  memcpy(ne,s167_ent,s167_n*sizeof(BankEnt));
  memcpy(nr,s167_rt,s167_n*sizeof(EntRt));
  tick=(u32)(GetAudioRate()>>16);if(!tick)tick=240;(void)tick;
  for(i=0,k=s167_n;i<n;i++){
    BankEnt *e=&fe[i];u32 a,st,len;u8 *b;
    if(!(e->id<=s167_maxid && s167_map[e->id]<0 && e->bytes && !(e->flags&1)))continue;
    a=hd[2]+e->off;st=a&~2047u;len=((a+e->bytes+2047u)&~2047u)-st;
    if(!(b=(u8*)AllocMem((long)len,MEMTYPE_AUDIO))){S255(rt216s[4]++);S255(rt216s[5]=6);continue;}
    if(AsynchReadBlockFile(&bf,rq,b,(long)len,(long)st)<0 || WaitIO(rq)<0){FreeMem(b,(long)len);S255(rt216s[4]++);S255(rt216s[5]=7);continue;}
    ne[k]=*e;
    nr[k].sample=CreateSampleVA(AF_TAG_ADDRESS,b+(a-st),AF_TAG_NUMBYTES,e->bytes,
      AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
      AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
    if(nr[k].sample<0){s167_err(nr[k].sample);FreeMem(b,(long)len);continue;}
    nr[k].dur=(e->bytes*2*1024u)/e->rate;
    k++;
  }
  /* switch the tables (voices keep their indices; the old entries are part of the arena bank) */
  S225_FREE_RT
  s167_ent=ne;s167_rt=nr;
  for(i=s167_n;i<k;i++)s167_map[ne[i].id]=(s16)i;
  S255(rt216s[1]++);S255(rt216s[2]+=(u32)(k-s167_n));S255(rt216s[3]+=(u32)(k-s167_n));
  s167_n=k;
done:
  DeleteItem(rq);CloseBlockFile(&bf);FreeMem(hd,2048);
}
#else
static void s224_merge(const char *fname)
{
  long size,room;u8 *b;u32 *h,tick;int n,i,k,add=0;BankEnt *fe,*ne;EntRt *nr;
  if(!fname || !s167_bank || !s167_ok || !s167_map)return;
  size=rt_disc_file_size(fname);
  if(size<16){S255(rt216s[4]++);S255(rt216s[5]=1);return;}
  room=(size+2047)&~2047L;
  b=(u8*)AllocMem(room,MEMTYPE_AUDIO);
  if(!b){S255(rt216s[4]++);S255(rt216s[5]=2);return;}
  if(rt_read_disc_file(fname,b,room)<size){FreeMem(b,room);S255(rt216s[4]++);S255(rt216s[5]=3);return;}
  h=(u32*)b;
  if(h[0]!=0x53313637u){FreeMem(b,room);S255(rt216s[4]++);S255(rt216s[5]=4);return;}
  n=(int)h[1];fe=(BankEnt*)(b+16);
  for(i=0;i<n;i++)if(fe[i].id<=s167_maxid && s167_map[fe[i].id]<0 && fe[i].bytes && !(fe[i].flags&1))add++;
  if(!add){FreeMem(b,room);return;}
  ne=(BankEnt*)AllocMem((s167_n+add)*sizeof(BankEnt),MEMTYPE_ANY);
  nr=(EntRt*)AllocMem((s167_n+add)*sizeof(EntRt),MEMTYPE_ANY|MEMTYPE_FILL);
  if(!ne || !nr){if(ne)FreeMem(ne,(s167_n+add)*sizeof(BankEnt));if(nr)FreeMem(nr,(s167_n+add)*sizeof(EntRt));FreeMem(b,room);S255(rt216s[4]++);S255(rt216s[5]=5);return;}
  memcpy(ne,s167_ent,s167_n*sizeof(BankEnt));
  memcpy(nr,s167_rt,s167_n*sizeof(EntRt));
  tick=(u32)(GetAudioRate()>>16);if(!tick)tick=240;
  for(i=0,k=s167_n;i<n;i++){
    BankEnt *e=&fe[i];
    if(!(e->id<=s167_maxid && s167_map[e->id]<0 && e->bytes && !(e->flags&1)))continue;
    ne[k]=*e;
    nr[k].sample=CreateSampleVA(AF_TAG_ADDRESS,b+h[2]+e->off,AF_TAG_NUMBYTES,e->bytes,
      AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
      AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
    if(nr[k].sample<0){s167_err(nr[k].sample);continue;}
    nr[k].dur=(e->bytes*2*1024u)/e->rate;
    k++;
  }
  /* switch the tables (voices keep their indices; the old entries are part of the arena bank) */
  S225_FREE_RT
  s167_ent=ne;s167_rt=nr;
  for(i=s167_n;i<k;i++)s167_map[ne[i].id]=(s16)i;
  S255(rt216s[1]++);S255(rt216s[2]=(u32)size);S255(rt216s[3]=(u32)(k-s167_n));
  s167_n=k;
}
#endif
static void s216_fatal_snd(int ochar)
{
  static int done;
#ifdef RT225_ROSTER
  const Fighter225 *f=s225_get(ochar);const char *fname=f && f->code[0]?s228_name('F',f,0):0;
#else
  const char *fname=ochar==4?"SOUND\\FSZ216.BIN":ochar==9?"SOUND\\FLAO216.BIN":0;
#endif
  if(done || !fname)return;
  done=1;s224_merge(fname);
}
static void s220_alt_file(const char *fname);
/* v224: the babality's bank (the poof, the cry; tools/fin_snd224.py) and the tone every finisher ends
   with (TS_WINS_TONE, in no arena bank), each with its SDX2 copies */
static void s224_bank(const char *adp4,const char *sdx2){s224_merge(adp4);s220_alt_file(sdx2);}
void rt224_common(void)
{
  static int done;if(done)return;
  done=1;s224_bank("SOUND\\FCOM224.BIN","SOUND\\FCOM224S.BIN");
#if defined(RT225_ROSTER) && !defined(RT201_SELPROG)
  {extern int rt225_loser(void);   /* v225: the loser's death scream */
   const Fighter225 *f=s225_get(rt225_loser());if(f)s224_merge(s228_name('D',f,0));}
#endif
}
static void s224_animal(int ochar)   /* the animality's bank (tools/fin_snd224.py) */
{
  static int done;
#ifdef RT225_ROSTER
  const Fighter225 *f=s225_get(ochar);
  if(done || !f || !f->code[0])return;
  done=1;s224_merge(s228_name('A',f,0));s220_alt_file(s228_name('A',f,1));
#else
  if(done || (ochar!=4 && ochar!=9))return;
  done=1;s224_bank(ochar==4?"SOUND\\FASZ224.BIN":"SOUND\\FALAO224.BIN",ochar==4?"SOUND\\FASZ224S.BIN":"SOUND\\FALAO224S.BIN");
#endif
}
static void s224_baby(int ochar)
{
  static int done;
#ifdef RT225_ROSTER
  const Fighter225 *f=s225_get(ochar);
  if(done || !f || !f->code[0])return;
  done=1;s224_merge(s228_name('B',f,0));s220_alt_file(s228_name('B',f,1));
#else
  if(done || (ochar!=4 && ochar!=9))return;
  done=1;s224_bank(ochar==4?"SOUND\\FBSZ224.BIN":"SOUND\\FBLAO224.BIN",ochar==4?"SOUND\\FBSZ224S.BIN":"SOUND\\FBLAO224S.BIN");
#endif
}
/* v220: SDX2 copies of finisher sounds (tools/fat_snd220.py): an S167 file whose entries (flags 4)
   give the SDX2 copy of a sound the tables already have. Kept until the program ends. Nothing if
   there is no room: the ADP4 copies play as before. rt220a: [1] SDX2 copies played [2] copies
   added [3] files refused */
static void s220_alt_file(const char *fname)
{
#ifdef RT215_SDX2
  /* each sound in a block of its own: after a fatality's loads the free memory is in pieces */
  BlockFile bf;Item rq;u32 *hd;int n,i;char path[48];   /* (the header on the heap: a game process's stack is small) */
  if(!s167_bank || !s167_ok || !s167_map)return;
  rt228_path(fname,path);
  if(!(hd=(u32*)AllocMem(2048,MEMTYPE_ANY))){rt220a[3]++;return;}
  memset(&bf,0,sizeof(bf));
  if(OpenBlockFile(path,&bf)<0){FreeMem(hd,2048);rt220a[3]++;return;}
  if((rq=CreateBlockFileIOReq(bf.fDevice,0))<0){CloseBlockFile(&bf);FreeMem(hd,2048);rt220a[3]++;return;}
  if(AsynchReadBlockFile(&bf,rq,hd,2048,0)<0 || WaitIO(rq)<0 || hd[0]!=0x53313637u || hd[1]>120u){rt220a[3]++;goto done;}
  n=(int)hd[1];
  for(i=0;i<n;i++){
    BankEnt *e=(BankEnt*)((u8*)hd+16+16*i);int k;Item smp;u32 a,st,len;u8 *b;
    if(!(e->flags&4) || !e->bytes || e->id>s167_maxid || (k=s167_map[e->id])<0 || s167_rt[k].alt>0)continue;
    a=hd[2]+e->off;st=a&~2047u;len=((a+e->bytes+2047u)&~2047u)-st;
    /* v228: never the last of the memory: these are copies for a better sound, the finisher's effects come after (Cyrax's
       second fatality ended with 15 KB and no room for the blood) */
    {extern unsigned long rt216_free_now(void);if(rt216_free_now()<(unsigned long)len+45056u){rt220a[3]++;continue;}}
    if(!(b=(u8*)AllocMem((long)len,MEMTYPE_AUDIO))){rt220a[3]++;continue;}
    if(AsynchReadBlockFile(&bf,rq,b,(long)len,(long)st)<0 || WaitIO(rq)<0){FreeMem(b,(long)len);rt220a[3]++;continue;}
    smp=CreateSampleVA(AF_TAG_ADDRESS,b+(a-st),AF_TAG_NUMBYTES,e->bytes,AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,
      AF_TAG_FRAMES,e->bytes,AF_TAG_COMPRESSIONTYPE,ID_SDX2,AF_TAG_COMPRESSIONRATIO,2,TAG_END);
    if(smp<0){s167_err(smp);FreeMem(b,(long)len);continue;}
    s167_rt[k].alt=smp;s167_rt[k].altdur=(e->bytes*1024u)/e->rate;rt220a[2]++;
  }
done:
  DeleteItem(rq);CloseBlockFile(&bf);FreeMem(hd,2048);
#else
  (void)fname;
#endif
}
void rt220_sting_sdx2(void){static int done;if(!done){done=1;s220_alt_file("SOUND\\FSTNG220.BIN");}}   /* the fatality sting */
void rt220_fatal_sdx2(int ochar)   /* the winner's fatality bank, after its overlay is in */
{
#ifdef RT225_ROSTER
  static int done;const Fighter225 *g=s225_get(ochar);const char *f=g && g->code[0]?s228_name('F',g,1):0;
#else
  static int done;const char *f=ochar==4?"SOUND\\FSZ220S.BIN":ochar==9?"SOUND\\FLAO220S.BIN":0;
#endif
  if(done || !f)return;
  done=1;s220_alt_file(f);
}
void PsxSoundLoadFighter1Fatality(int a){s216_fatal_snd(a);}
void PsxSoundLoadFighter2Fatality(int a){s216_fatal_snd(a);}
#else
void PsxSoundLoadFighter1Fatality(int a){(void)a;}
void PsxSoundLoadFighter2Fatality(int a){(void)a;}
#endif
void DoSoundBlockClear(int a){(void)a;}
void wess_master_mus_vol_set(int a){(void)a;}
/* CD music entry points (PlayStation semantics; sector = 1/75 s, times in ms) */
int  psxcd_elapsed_sectors(void)
{
  /* start_tune waits for 250 sectors of the "Fight!" stream before the
     music: count from the last "Fight!" request */
  rt167u[13]++;
  if(!m_elapsed_on)return 0;
  rt167u[14]=(rt167_vbl()-m_elapsed_t0)*75/1000;
  return (int)rt167u[14];
}
void psxcd_play_at(int t,int v,int sec){S216_MUS(900+0*t)m_start(t,v,sec,0,0);}
void psxcd_play_at_andloop(int t,int v,int sec,int fade,int lt,int lv,int lsec,int lfade)
{S216_MUS(903)rt167u[15]++;(void)lt;(void)lv;(void)lfade;m_start(t,v,sec,fade,lsec);}
void psxcd_stop(void){S216_MUS(902)m_stop();}
/* v220: the music around a load that stops the game: held (1) before it, so the ring does not loop
   while nothing refills it (an FZ-1 played its last half second two or three times), and picked up
   again (0) after it, at the same volume */
/* v220: an event line (streamed from the events file) read now and kept, so it plays without a disc
   read when it is asked for: the Pit's fatality sting, which the music's reads made too late (and
   dropped) on an FZ-1 */
void rt220_event_resident(int id)
{
  int i;BankEnt *e;u8 *b;long room;Item smp;IOReq *io;
  if(!s167_bank || s167_evreq<0 || id<0 || id>s167_maxid || s167_map[id]<0)return;
  i=s167_map[id];e=&s167_ent[i];
  if(!(e->flags&1) || !e->bytes)return;
  room=(e->bytes+2047)&~2047L;
  if(!(b=(u8*)AllocMem(room,MEMTYPE_AUDIO)))return;
  if(s167_ev_loading>=0){   /* the line being read finishes first, as the tick would take it */
    WaitIO(s167_evreq);io=(IOReq*)LookupItem(s167_evreq);
    if(io && io->io_Error<0){rt167e[7]++;s167_ev_in=-1;}else{s167_ev_in=s167_ev_loading;rt167e[3]++;}
    s167_ev_loading=-1;
  }
  if(AsynchReadBlockFile(&s167_evf,s167_evreq,b,room,e->off)<0 || WaitIO(s167_evreq)<0){FreeMem(b,room);return;}
  io=(IOReq*)LookupItem(s167_evreq);if(io && io->io_Error<0){FreeMem(b,room);return;}
  smp=CreateSampleVA(AF_TAG_ADDRESS,b,AF_TAG_NUMBYTES,e->bytes,AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,e->bytes*2,
    AF_TAG_COMPRESSIONTYPE,ID_ADP4,AF_TAG_COMPRESSIONRATIO,4,TAG_END);
  if(smp<0){s167_err(smp);FreeMem(b,room);return;}
  s167_rt[i].sample=smp;s167_rt[i].dur=(e->bytes*2*1024u)/e->rate;
  e->flags&=~1;rt167e[11]++;   /* now a resident sound */
}
void psxcd_pause(void);
static int s220_held,s220_gain;
void rt220_music_hold(int on)
{
  if(on){if(m_state==2){s220_gain=m_target;psxcd_pause();s220_held=1;}}
  else if(s220_held){s220_held=0;if(m_state==3){m_target=s220_gain;m_set_gain(m_target);m_fill_from(m_resume_chunk);}}
}
/* v204: before the program exits to the launcher: the music and every voice fade to silence,
   so nothing is left holding a value when the instruments go away */
void rt204_quiet(void)
{
  int k;
  if(!s167_ok)return;
  S255(rt204s[4]++);
  if(m_state==2)m_halt();
  m_state=0;m_set_gain(0);
  for(k=0;k<S167_NV;k++){Voice *v=&s167_v[k];
    if(v->l||v->r)s204_ramp(v->lg,v->rg,v->l,v->r);
    if(k<S167_VOICES && !v->rel)v->cut=1;v->wait=0;   /* v257 */
    StopInstrument(v->ins,NULL);v->rel=1;v->l=v->r=0;}
}
#if defined(RT201_FIGHT) && defined(S216_MONO)
/* v243: the continue screen's sounds, after the match (rt/rt_cont243.inc): the voices are quiet and the banks no longer used */
void rt243_bank_free(void)   /* the match is over and the voices are quiet: the arena's sounds are not played again */
{
  if(s167_bank && s243_room>0){FreeMem(s167_bank,s243_room);s167_bank=0;s243_room=0;}
}
void rt243_tune(int over){m_start(over?243:3,0x2000,0,0,0);}   /* cd_vol_tbl[f_music 2] */
void rt243_play(int trk){m_start(trk,0x2000,0,0,0);}
int rt243_tune_on(void){return m_state==1 || m_state==2;}
void rt243_sample(const void *at,long bytes,long rate,int gain)   /* v257: SDX2, both on the one voice; gain: 256 as the fight's sounds */
{
  Voice *v=&s167_v[S167_VOICES];Item s;int g=S167_GAIN*gain>>8;if(g>0x7fff)g=0x7fff;
  if(!s167_ok || !at)return;
  s=CreateSampleVA(AF_TAG_ADDRESS,at,AF_TAG_NUMBYTES,bytes,AF_TAG_CHANNELS,1,AF_TAG_WIDTH,2,AF_TAG_FRAMES,bytes,
    AF_TAG_COMPRESSIONTYPE,ID_SDX2,AF_TAG_COMPRESSIONRATIO,2,TAG_END);
  if(s<0){s167_err(s);return;}
  s204_release(v);StopInstrument(v->ins,NULL);if(v->att>=0)DetachSample(v->att);
  v->att=AttachSample(v->ins,s,NULL);v->cur=s;v->ent=-1;if(v->att<0){s167_err(v->att);v->cur=-1;return;}
  if(StartInstrumentVA(v->ins,AF_TAG_RATE,(u32)rate*0x8000u/44100u,AF_TAG_AMPLITUDE,0x7fff,TAG_END)<0){s167_err(-10);return;}
  TweakKnob(v->lg,g);TweakKnob(v->rg,g);v->l=v->r=g;v->rel=0;v->end=GetAudioTime()+(u32)bytes*240u/(u32)rate;
}
#endif
void psxcd_pause(void){if(m_state==2){m_resume_chunk=m_pos()/M_CHUNK/M_NCH*M_NCH;m_halt();m_state=3;}else if(m_state==1)m_state=3;}
void psxcd_restart(int v){if(m_state==3){m_target=m_vol_gain(v);m_set_gain(m_target);m_fill_from(m_resume_chunk);}}
void psxspu_set_cd_vol(int v){m_fade_len=0;m_target=m_vol_gain(v);m_set_gain(m_target);}
void psxspu_start_cd_fade(int ms,int v)
{if(!v){S216_MUS(901)}T226_LOG(2);m_from=m_gain<0?0:m_gain;m_target=m_vol_gain(v);m_fade_t0=rt167_vbl();m_fade_len=ms>0?(u32)ms:1;}
void wess_master_sfx_vol_set(int a){s167_vol=a<0?0:a>127?127:a;rt167s[17]=(u32)s167_vol;}
void wess_pan_mode_set(int a){(void)a;}
void wess_seq_stop(int id)
{
  int i;
  if(!s167_bank)return;
  for(i=0;i<S167_NV;i++){
    Voice *v=&s167_v[i];
    if(v->ent>=0 && s167_ent[v->ent].id==(u16)id && v->end>GetAudioTime()){s167_halt(v);rt167s[8]++;}
  }
}
void wess_seq_stopall(void)
{
  int i;
  rt167s[15]++;
  if(!s167_ok)return;
  for(i=0;i<S167_NV;i++)if(s167_v[i].ent>=0)s167_halt(&s167_v[i]);
}
void wess_seq_trigger(int id){s167_play(id,64);}
void wess_seq_trigger_special(int id,void *attr)
{
  /* TriggerPlayAttr: u32 mask; u8 volume; u8 pan; ... (mask bit1 = pan) */
  const u8 *a=(const u8*)attr;int pan=64;
  if(a && (*(const u32*)a & 2))pan=a[5];
#ifdef RT201_PSEL
  /* v201: on the PlayStation the select screen's tune is a sound-bank cue that starts the CD track */
  if(id==436){extern short cd_vol_tbl[];m_alloc();psxcd_play_at(8,cd_vol_tbl[f_music],2);return;}   /* TUNE_SELECT -> TRK_SELECT */
#endif
  s167_play(id,pan);
}
#endif
