#pragma once
/* Fixed SM6115 828 -> 924 full-width UI row. No client buffers or variable opcodes.
 * Mesa tu_clear_blit.cc r2d_setup_common / r2d_run, A6XX XML.
 * 19-word primary ring; IB starts at byte 512 of its first page.
 * Private output page: markers at 0/64/128, 928x1 surface at byte 320.
 * Rect [0,924) x [0,1). Everything outside must stay zero. */
enum { B_IB=128, B_WORDS=83, B_SOURCE=1024, B_BASE=80, B_PITCH=928, B_HEIGHT=1, B_INPUT=832 };
_Static_assert(B_IB+B_WORDS<=1024&&B_IB>=64,"isolated IB");
_Static_assert(B_BASE+B_HEIGHT*B_PITCH<=1024,"isolated destination");
/* Input lives on its own private page, beyond the only posted 19 words.
 * Matching byte formats preserve BGRA without a color conversion. */
_Static_assert(B_SOURCE+B_HEIGHT*B_INPUT<=A610_RING_WORDS,"private source");
static uint32_t b_pixel(unsigned x){
 return 0xff000000u | ((0xe29933u+0x51f3u*x)&0xffffffu);
}
static int b_intact(const volatile uint32_t *ring){
 for(unsigned i=0;i<1024;i++)
  if(ring[B_SOURCE+i]!=(i<828?b_pixel(i):0))return 0;
 return 1;
}
static inline uint32_t b_type4(unsigned reg,unsigned count){
 return 0x40000000u|(reg<<8)|((unsigned)!__builtin_parity(reg)<<27)|
    ((unsigned)!__builtin_parity(count)<<7)|count;
}
static int b_plan(uint32_t *p,uint32_t *buf,uint32_t cookie){
 uint32_t markers[10];
 if(!a610_fence_packet(markers,10,cookie))return 0;
 uint32_t *o=buf;
 for(unsigned i=0;i<4;i++)*o++=markers[i];
 /* Linux a6xx_hw_init and KGSL: request normal rendering through
  * the platform-authenticated ZAP, and require an idle completion before IB.
  * No direct trust register writes and no fallback on rejection. */
 p[0]=a610_type7(0x66,1);p[1]=0;
 p[2]=a610_type7(0x26,0);
 p[3]=a610_type7(0x3f,3);p[4]=A610_RING_IOVA+B_IB*4;p[5]=0;p[6]=B_WORDS;
 p[7]=a610_type7(0x26,0);p[8]=a610_type7(0x10,1);p[9]=0;
 const uint32_t ctl=(15u<<20)|(0x30u<<8);
 *o++=a610_type7(0x26,0);
 /* A610/605 single render backend, Mesa a6xx_gen1_low and
  * tu_cmd_buffer.cc render-state initialization. */
 *o++=b_type4(0x8e01,1);*o++=1;
 *o++=b_type4(0x8e04,1);*o++=0x04100000;
 *o++=b_type4(0x8811,1);*o++=0x10;
 *o++=b_type4(0x8110,1);*o++=2;
 *o++=a610_type7(0x46,1);*o++=0x19; /* invalidate color */
 *o++=b_type4(0x8e07,1);*o++=0x01000001; /* 1 CCU, color offset 8 KiB */
 *o++=b_type4(0x8c01,1);*o++=0;
 *o++=b_type4(0x8c00,1);*o++=ctl;
 *o++=b_type4(0x8400,1);*o++=ctl;
 *o++=b_type4(0xacc0,1);*o++=(15u<<12)|(0x30u<<3);
 *o++=b_type4(0x8c2c,4);*o++=0x33;*o++=0x99;*o++=0xee;*o++=0xff;
 *o++=b_type4(0x8c17,4);*o++=0x30;
 *o++=A610_SCRATCH_IOVA+B_BASE*4;*o++=0;*o++=(B_PITCH*4)/64;
 *o++=b_type4(0x8405,2);*o++=0;*o++=923;
 /* Mesa r2d_src_buffer, a6xx.xml: height starts at bit 15, pitch
  * in units of 64 B starts at bit 9. Source coordinates are 17.8. */
 *o++=b_type4(0xb4c0,5);*o++=0x00500030;
 *o++=(B_HEIGHT<<15)|828u;*o++=A610_RING_IOVA+4*B_SOURCE;*o++=0;
 *o++=((B_INPUT*4)/64)<<9;
 *o++=b_type4(0x8401,4);*o++=0;*o++=827u<<8;*o++=0;*o++=0;
 *o++=a610_type7(0x26,0);
 /* Echo only our fixed 2D destination and rectangle to a separate
  * cache line of the same private page, before the blit. */
 *o++=a610_type7(0x3e,3);*o++=0x8c17|(4u<<18);
 *o++=A610_SCRATCH_IOVA+192;*o++=0;
 *o++=a610_type7(0x3e,3);*o++=0x8405|(2u<<18);
 *o++=A610_SCRATCH_IOVA+208;*o++=0;
 *o++=a610_type7(0x2c,1);*o++=3; /* CP_BLIT linear image source */
 *o++=a610_type7(0x26,0);
 *o++=a610_type7(0x46,4);*o++=0x1d; /* color cache flush timestamp */
 *o++=A610_SCRATCH_IOVA+128;*o++=0;*o++=0x5aa55aa5;
 *o++=a610_type7(0x26,0);
 *o++=a610_type7(0x3e,3);*o++=0x8c2c|(4u<<18);
 *o++=A610_SCRATCH_IOVA+224;*o++=0;
 *o++=a610_type7(0x73,5);*o++=1u<<30;
 *o++=A610_SCRATCH_IOVA+240;*o++=0;
 *o++=A610_SCRATCH_IOVA+4*(B_BASE);*o++=0;
 for(unsigned i=4;i<10;i++)*o++=markers[i];
 return o-buf==B_WORDS;
}
struct pixel_proof { unsigned edge,center,hits,bad,guard,first,stamp,valid,echo[6],echo_ok,cpread,rgba[4]; };
static inline struct pixel_proof b_check(const volatile uint32_t *page){
 struct pixel_proof r={0};
 for(unsigned i=0;i<6;i++)r.echo[i]=page[48+i];
 r.echo_ok=r.echo[0]==0x30&&r.echo[1]==0x1200140&&!r.echo[2]&&r.echo[3]==58&&
   r.echo[4]==0&&r.echo[5]==923;
 r.cpread=page[60];for(unsigned i=0;i<4;i++)r.rgba[i]=page[56+i];
 r.stamp=page[32];r.first=page[B_BASE];
 for(unsigned i=0;i<1024;i++){
  if(!i||i==16||i==32||(i>=56&&i<=60)||(i>=48&&i<54))continue;
  if(i>=B_BASE&&i<B_BASE+924){
   unsigned x=i-B_BASE;
   uint32_t v=page[i];
   if(v==b_pixel(x*828/924))r.edge++;
   if(v==b_pixel((2*x+1)*828/1848))r.center++;
  }else if(page[i])r.guard++;
 }
 /* Count matches to one whole sampling convention, never a mix. */
 r.hits=r.center>r.edge?r.center:r.edge;r.bad=924-r.hits;
 r.valid=r.cpread==r.first&&r.rgba[0]==0x33&&r.rgba[1]==0x99&&r.rgba[2]==0xee&&r.rgba[3]==0xff&&r.echo_ok&&r.hits==924&&!r.bad&&!r.guard&&r.stamp==0x5aa55aa5;
 return r;
}
static int first_stage(uint32_t *ring,size_t words,uint32_t *scratch,size_t count,uint64_t epoch){
 if(!ring||!scratch||!epoch||words!=A610_RING_WORDS||count!=1024||
    scratch[0]||scratch[16])return 0;
 for(unsigned i=9;i<2048;i++)if(ring[i])return 0;
 for(unsigned i=0;i<1024;i++)if(scratch[i])return 0;
 for(unsigned i=0;i<828;i++)ring[B_SOURCE+i]=b_pixel(i);
 uint32_t cookie=bridge_cookie(epoch);
 return a610_init_packet(ring,9)&&b_plan(ring+9,ring+B_IB,cookie)&&
   ring[9]==a610_type7(0x66,1)&&!ring[10]&&ring[12]==a610_type7(0x3f,3)&&ring[13]==A610_RING_IOVA+B_IB*4&&!ring[14]&&
   ring[15]==B_WORDS&&ring[B_IB+3]==cookie&&ring[B_IB+B_WORDS-4]==A610_SCRATCH_IOVA+64&&!ring[B_IB+B_WORDS-3]&&ring[B_IB+B_WORDS-2]==~cookie;
}
static inline int first_completed(const struct bridge_slot *s,uint64_t epoch){
 return s->kind==FENCED_JOB&&s->write_ptr==19&&bridge_drained(s,epoch)&&
    a610_fence_done(s->read_ptr,19,s->fault,bridge_cookie(epoch),s->seen,s->fence);
}
