/* Keep decoding capacity without a permanent 32 KiB loading/text scratch. */
#include "win_port.h"
#include "system.h"
#include "mksony.h"
#include <string.h>
#include <stdio.h>
#include "rt.h"
volatile unsigned long rt157[32]={0x53313537,
#ifdef RT157_SCRATCH
1
#else
0
#endif
};
#ifdef RT157_SCRATCH
extern void *rt156_alloc(unsigned long);
static LONG idle_image[1];
static LONG *decoded_image;
static char text_small[1024];
static char *text_current=text_small;
/* v184: the buffer starts small (RT184_DECODE_SMALL) and is made at startup,
   while memory is still in one piece: the combat leftovers are Kung Lao's hat
   frames (at most 1,184 bytes decoded); the original 32 KiB was taken whole
   by the first special and never given back.  Each decode measures its
   output first and the buffer grows to the original size only if it would
   not fit, so nothing is ever written past its end.  [15] grows, [16] the
   largest decode, [17] the deepest cursor (bytes from the base). */
#ifndef RT184_DECODE_SMALL
#define RT184_DECODE_SMALL 4096
#endif
static unsigned long decoded_cap;
static LONG *decoded_old;
LONG *rt157_image_buffer(void){return decoded_image?decoded_image:idle_image;}
void rt157_need_image_buffer(void)
{
  if(!decoded_image){decoded_image=(LONG*)rt156_alloc(RT184_DECODE_SMALL);decoded_cap=RT184_DECODE_SMALL;rt157[2]++;}
  /* Saved engine cursors may still point at the pre-allocation sentinel (or
     at the small buffer after it grew).  Rebase them on each request; real
     external cursors remain untouched. */
  if(!idcomp_base || idcomp_base==idle_image || idcomp_base==decoded_old)idcomp_base=decoded_image;
  if(!idcomp_ptr || idcomp_ptr==idle_image || (decoded_old && (unsigned long)idcomp_ptr-(unsigned long)decoded_old<=RT184_DECODE_SMALL))idcomp_ptr=decoded_image;
  rt157[3]++;
}
/* decoded size of an original compressed image, without writing it */
static unsigned long rt184_val(const unsigned char *d,long k)
{
  const unsigned char *g=d+(k>>2)*3;
  switch(k&3){case 0:return g[0]>>2;case 1:return (g[1]>>4)|((g[0]<<4)&0x30);case 2:return ((g[1]<<2)&0x3c)|(g[2]>>6);default:return g[2]&0x3f;}
}
static unsigned long rt184_decoded_size(const unsigned char *src)
{
  long n=(long)(src[0]|(src[1]<<8)|((unsigned long)src[2]<<16))-4,k=0;unsigned long out=0,i;
  if(n<=0)return 0;
  switch(src[3]&0x3f){
  case 2:{const signed char *s=(const signed char*)src+4;while(n>0){long c=*s++;if(c<0){out+=1-c;s++;n-=2;}else{out+=c+1;s+=c+1;n-=c+2;}}return out;}
  case 3:n=n+n/3-(src[3]>>6);
    while(k<n){i=rt184_val(src+4,k++);if(i<32){out+=i+1;k++;}else{i-=32;out+=i+1;k+=i+1;}}
    return out;
  case 1:{   /* v198: 64-colour (unsonyRLE): little-endian codes, as unsonyRLE reads them */
    const unsigned char *w=src+4,*e=src+4+n;
    while(w+1<e){unsigned v=w[0]|(w[1]<<8);w+=2;if(v&0x8000){unsigned long r=v&0x1ff;if(!r)r=64;out+=r&~1UL;}else out+=2;}
    return out;}
  default:return DECOMP_BUFFER_SIZE;   /* not measured, the original capacity */
  }
}
static void rt184_room(unsigned long need)
{
  unsigned long used;
  rt157_need_image_buffer();
  if((unsigned long)idcomp_ptr-(unsigned long)decoded_image>decoded_cap)return;   /* an external cursor: as before */
  used=(unsigned long)idcomp_ptr-(unsigned long)decoded_image;
  if(need>rt157[16])rt157[16]=need;
  if(used+need+4>rt157[17])rt157[17]=used+need+4;
  if(used+need+4<=decoded_cap)return;
  if(decoded_cap>=DECOMP_BUFFER_SIZE || need+4>DECOMP_BUFFER_SIZE){rt157[8]++;rt_fatal("image decode exceeds 32 KiB");}
  /* grow: earlier images of this frame stay readable in the small buffer */
  decoded_old=decoded_image;
  decoded_image=(LONG*)rt156_alloc(DECOMP_BUFFER_SIZE);decoded_cap=DECOMP_BUFFER_SIZE;rt157[15]++;
  if(idcomp_base==decoded_old)idcomp_base=decoded_image;
  idcomp_ptr=decoded_image;
}
void rt157_need_image_room(const unsigned char *src){rt184_room(rt184_decoded_size(src));}
char *rt157_font_buffer(unsigned long bytes)
{
  if(bytes>rt157[9])rt157[9]=bytes;
  rt157[10]++;
  if(bytes<=sizeof(text_small))text_current=text_small;
  else{
    rt184_room(bytes);
    if((unsigned long)idcomp_ptr<(unsigned long)decoded_image || (unsigned long)idcomp_ptr+bytes>(unsigned long)decoded_image+decoded_cap){rt157[8]++;rt_fatal("font scratch capacity exceeded");}
    text_current=(char*)idcomp_ptr;rt157[11]++;
  }
  return text_current;
}
char *rt157_font_current(void){return text_current;}
/* All three engine formatted-text APIs pass one argument. Reserve a
   conservative bound for literals, its string/integer expansion and every
   numeric width/precision before calling the original sprintf formatter. */
char *rt157_font_format(const char *fmt,const char *string)
{
  unsigned long bound=(unsigned long)strlen(fmt)+64,value;const char *p=fmt;
  if(string)bound+=(unsigned long)strlen(string);
  while(*p){
    if(*p++!='%')continue;
    if(*p=='%'){p++;continue;}
    while(*p && strchr("-+ #0",*p))p++;
    while(*p && *p!='s' && *p!='d' && *p!='i' && *p!='u' && *p!='x' && *p!='X' && *p!='o' && *p!='c' && *p!='p'){
      if(*p>='0' && *p<='9'){
        value=0;do{if(value>32768){bound=32768;break;}value=value*10+(unsigned long)(*p++-'0');}while(*p>='0' && *p<='9');
        if(value>32768 || bound>32768-value){bound=32768;break;}bound+=value;
      }else if(*p=='.' || *p=='h' || *p=='l')p++;
      else{bound=32768;break;}
    }
    if(bound>=32768)break;
    if(*p)p++;
  }
  return rt157_font_buffer(bound);
}
#ifdef RT156_CHECK
void rt157_scratch_selftest(void)
{
  static char reference[4096];
  LONG *saved_base=idcomp_base,*saved_ptr=idcomp_ptr,*old_image=decoded_image;
  char *saved_text=text_current,*p;unsigned long allocations=rt157[2];
  unsigned char *bytes;
  if(rt157[12])return;
  idcomp_base=idcomp_ptr=idle_image;rt157_need_image_buffer();
  if(idcomp_base!=decoded_image || idcomp_ptr!=decoded_image)rt_fatal("scratch initial cursor rebase");
  bytes=(unsigned char*)decoded_image;bytes[0]=0x31;bytes[decoded_cap-1]=0x73;
  idcomp_ptr=idle_image;rt157_need_image_buffer();
  if(idcomp_ptr!=decoded_image || rt157[2]!=allocations+(old_image?0:1) || bytes[0]!=0x31 || bytes[decoded_cap-1]!=0x73)rt_fatal("scratch capacity or repeated cursor rebase");
  {
    extern const unsigned char *name_anim_imgs[];
    extern unsigned char *rt_unbetter(unsigned char*,unsigned char*,int);
    const unsigned char *source=name_anim_imgs[0];unsigned char *expected,*actual;long packed;
    if((source[3]&63)!=3)rt_fatal("scratch decode fixture source type");
    packed=(source[0]|source[1]<<8|source[2]<<16)-4;packed+=packed/3-(source[3]>>6);
    expected=rt_unbetter((unsigned char*)source+4,(unsigned char*)reference,(int)packed);
    if(expected<=(unsigned char*)reference || expected>(unsigned char*)reference+sizeof(reference))rt_fatal("scratch decode reference extent");
    idcomp_ptr=idle_image;actual=uncompress_image((BYTE*)source);
    if(actual!=(unsigned char*)decoded_image || memcmp(actual,reference,expected-(unsigned char*)reference))rt_fatal("scratch legacy decoder integration");
    rt157[14]=1;idcomp_ptr=decoded_image;
  }
  p=rt157_font_format("%05u",0);sprintf(p,"%05u",65535);sprintf(reference,"%05u",65535);
  if(p!=text_small || strcmp(p,reference))rt_fatal("scratch small formatted text");
  p=rt157_font_format("%2048s","ABC");sprintf(p,"%2048s","ABC");sprintf(reference,"%2048s","ABC");
  if(p==text_small || strcmp(p,reference))rt_fatal("scratch long formatted text");
  p=rt157_font_buffer(2048);memset(p,'X',2047);p[2047]=0;
  if(strlen(p)!=2047 || rt157_font_current()!=p)rt_fatal("scratch long text reservation");
  rt157_font_buffer(16);if(text_current!=text_small)rt_fatal("scratch small buffer reuse");
  /* A real decode can register aliases. Retain this diagnostic arena just
     as the production legacy path would; standard combat never acquires it. */
  idcomp_base=saved_base;idcomp_ptr=saved_ptr;text_current=saved_text;rt157[12]=1;
}
#endif
#endif
