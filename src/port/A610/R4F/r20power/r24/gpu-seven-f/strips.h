#pragma once
/* Host validation only. No v5 address space can run this descriptor.
 * The fixed slot addresses below are proposed IOVAs, NOT physical addresses.
 * Require a dedicated 91-page input + 114-page output. No GOP or IOSurface
 * mapping to the GPU. Never pass user pointers to a command or DMA mapper.
 * Caller pins one opaque source until the last strip is presented.
 */
enum { STRIPS=16, IN_ROWS=112, OUT_ROWS=125, IN_P=832, OUT_P=928,
 SRC_SLOT=0x1400000, DST_SLOT=0x1600000, IN_PAGES=91, OUT_PAGES=114 };
_Static_assert(IN_P*IN_ROWS*4==IN_PAGES*4096,"source extent");
_Static_assert(OUT_P*OUT_ROWS*4<=OUT_PAGES*4096,"target extent");
_Static_assert(STRIPS*IN_ROWS==1792&&STRIPS*OUT_ROWS==2000,"exact phase");
struct strip_io {
 void *ctx;
 /* Must validate active lease, cache maintenance, epoch, CP idle, writes,
  * successful completion and absence of faults before returning true.
  * A failed completion quarantines BOTH staging buffers until device idle. */
 int (*transfer)(void *,const uint32_t *,unsigned,unsigned);
 /* Called synchronously on the display worker. Copy into its existing
  * fixed GOP at x=138 after waiting for scan safety. Never retain data. */
 int (*present)(void *,unsigned,const uint32_t *,unsigned);
 uint32_t *in,*out;
 size_t in_size,out_size;
};
static int strip_plan(uint32_t *ib,unsigned token) {
 uint32_t primary[10];
 if(!token||!b_plan(primary,ib,token))return 0;
 if(ib[30]!=b_type4(0x8c17,4)||ib[35]!=b_type4(0x8405,2)||
    ib[38]!=b_type4(0xb4c0,5)||ib[44]!=b_type4(0x8401,4)||
    ib[58]!=a610_type7(0x2c,1)||ib[B_WORDS-8]!=A610_SCRATCH_IOVA+4*B_BASE)return 0;
 ib[32]=DST_SLOT;ib[34]=OUT_P/16;
 ib[37]=((OUT_ROWS-1)<<16)|923;
 ib[40]=(IN_ROWS<<15)|828;ib[41]=SRC_SLOT;ib[43]=(IN_P/16)<<9;
 ib[48]=(IN_ROWS-1)<<8;
 ib[B_WORDS-8]=DST_SLOT;
 return 1;
}
static int separate(const void *p,size_t a,const void *q,size_t b) {
 uintptr_t x=(uintptr_t)p,y=(uintptr_t)q;
 if(!x||!y||x>UINTPTR_MAX-a||y>UINTPTR_MAX-b)return 0;
 return x+a<=y||y+b<=x;
}
/* One active frame per owner. 0 = redraw WHOLE frame via original path.
 * Refuse v5 unconditionally; no hardware submission implementation here. */
static int strip_frame(struct strip_io *io,unsigned abi,unsigned first,
 const uint32_t *pixels,size_t bytes,unsigned pitch) {
 if(!io||!io->transfer||!io->present||abi!=6||!first||first>0xffffffefu||
   pitch<3312||pitch>65536||(pitch&3)||((uintptr_t)pixels&3)||
   bytes<(size_t)pitch*1791+3312||io->in_size!=IN_PAGES*4096||
   io->out_size!=OUT_PAGES*4096||(((uintptr_t)io->in|(uintptr_t)io->out)&4095)||
   !separate(io->in,io->in_size,io->out,io->out_size)||
   !separate(pixels,bytes,io->in,io->in_size)||!separate(pixels,bytes,io->out,io->out_size))return 0;
 for(unsigned t=0;t<STRIPS;t++){
  uint32_t ib[B_WORDS];
  unsigned token=first+t;
  if(!strip_plan(ib,token))return 0;
  for(unsigned y=0;y<IN_ROWS;y++){
   const uint32_t *s=pixels+(t*IN_ROWS+y)*(pitch/4);
   uint32_t *d=io->in+y*IN_P;
   for(unsigned x=0;x<828;x++)d[x]=s[x]|0xff000000u;
   memset(d+828,0,(IN_P-828)*4);
  }
  for(unsigned y=0;y<OUT_ROWS;y++)for(unsigned x=924;x<OUT_P;x++)
   io->out[y*OUT_P+x]=token;
  for(unsigned j=OUT_ROWS*OUT_P;j<io->out_size/4;j++)io->out[j]=token;
  if(!io->transfer(io->ctx,ib,B_WORDS,token))return 0;
  for(unsigned y=0;y<OUT_ROWS;y++)for(unsigned x=924;x<OUT_P;x++)
   if(io->out[y*OUT_P+x]!=token)return 0;
  for(unsigned j=OUT_ROWS*OUT_P;j<io->out_size/4;j++)if(io->out[j]!=token)return 0;
  if(!io->present(io->ctx,t*OUT_ROWS,io->out,OUT_P))return 0;
 }
 return 1;
}
