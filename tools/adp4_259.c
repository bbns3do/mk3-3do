/* v259: the console's ADPCM decoder (decodeadpcm.dsp), to the bit, and an encoder for it (tools/adp4_259.py).
   The change from one sample to the next is ((2 m + 1) * step) >> 3 kept in 16 bits: over 32,767 it turns over, so the sound goes the wrong
   way, to the stop, and stays thousands off from there on. IMA's own arithmetic has no such limit and its encoders use such codes. */
static const short STEP[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const signed char IDX[8]={-1,-1,-1,-1,2,4,6,8};
typedef struct{int p,i;}S;
static int lim(int x,int a,int b){return x<a?a:x>b?b:x;}
static S con(S s,int c){int d=(short)(((2*(c&7)+1)*STEP[s.i])>>3);s.p=lim(c&8?s.p-d:s.p+d,-32768,32767);s.i=lim(s.i+IDX[c&7],0,88);return s;}
static S ima(S s,int c){int t=STEP[s.i],d=t>>3;if(c&4)d+=t;if(c&2)d+=t>>1;if(c&1)d+=t>>2;s.p=lim(c&8?s.p-d:s.p+d,-32768,32767);s.i=lim(s.i+IDX[c&7],0,88);return s;}
#define CODE(b,k,hi) (((k)&1)==(hi)?(b)[(k)>>1]&15:(b)[(k)>>1]>>4)      /* hi: the high half first */
/* what is meant (IMA) and what the console makes of it; returns the codes that turn over */
int adp4_decode2(const unsigned char*b,int n,int hi,short*meant,short*made)
{S a={0,0},c={0,0};int k,bad=0;for(k=0;k<n*2;k++){int x=CODE(b,k,hi);if(((2*(x&7)+1)*STEP[c.i])>>3>32767)bad++;a=ima(a,x);c=con(c,x);if(meant)meant[k]=(short)a.p;if(made)made[k]=(short)c.p;}return bad;}
/* t[n] in n codes the console plays as meant: a beam search over whole codes, none of which turn over, for the least squared error */
#define B 24
int adp4_encode2(const short*t,int n,int hi,unsigned char*out)
{
  typedef struct{S s;double e;int from;unsigned char c;}N;static N a[B],b[B*16];int na=1,k,i,c;
  unsigned char*C;int*F;extern void*malloc(unsigned long);extern void free(void*);
  C=malloc((unsigned long)n*B);F=malloc((unsigned long)n*B*sizeof(int));if(!C||!F)return -1;
  a[0].s.p=a[0].s.i=0;a[0].e=0;
  for(k=0;k<n;k++){
    int nb=0;N o[B];int no=0;
    for(i=0;i<na;i++)for(c=0;c<16;c++){
      double d;if(((2*(c&7)+1)*STEP[a[i].s.i])>>3>32767)continue;
      b[nb].s=con(a[i].s,c);d=b[nb].s.p-t[k];b[nb].e=a[i].e+d*d;b[nb].from=i;b[nb].c=(unsigned char)c;nb++;}
    while(no<B&&nb){int m=0,q,dup=0;for(i=1;i<nb;i++)if(b[i].e<b[m].e)m=i;
      for(q=0;q<no;q++)if(o[q].s.i==b[m].s.i&&(o[q].s.p==b[m].s.p||(q>=B/2&&o[q].s.p-b[m].s.p<8&&b[m].s.p-o[q].s.p<8)))dup=1;
      if(!dup){C[(long)k*B+no]=b[m].c;F[(long)k*B+no]=b[m].from;o[no++]=b[m];}
      b[m]=b[--nb];}
    na=no;for(i=0;i<no;i++)a[i]=o[i];
  }
  {int j=0;for(i=1;i<na;i++)if(a[i].e<a[j].e)j=i;
   for(k=n-1;k>=0;k--){int x=C[(long)k*B+j];unsigned char*q=out+(k>>1);if((k&1)==hi)*q=(unsigned char)((*q&0xf0)|x);else *q=(unsigned char)((*q&0x0f)|x<<4);j=F[(long)k*B+j];}}
  free(C);free(F);return 0;
}
