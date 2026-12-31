#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "a610.c"
#include "command.h"
#include "bridge.h"
#include "first.h"
#include "strips.h"
#include "space.h"
#include "submit.h"
#include "stream.h"
static struct ui_space arena __attribute__((aligned(16384)));
static struct ui_reservation r={33,0x90000000,0x91000000,0x84000000,6,0x06010000,UI_ALLOC,{0}};
static void mappings(void){
 for(unsigned i=0;i<UI_ALLOC;i++)r.p[i]=r.lo+(i/4)*32768+(i%4)*4096;
 assert(!make_ui(&arena,&r,32));
 r.abi=5;assert(!make_ui(&arena,&r,33));r.abi=6;
 r.count=21;assert(!make_ui(&arena,&r,33));r.count=UI_ALLOC;
 for(unsigned i=0;i<UI_ALLOC;i++){
  uint64_t old=r.p[i];
  r.p[i]=r.hi;assert(!make_ui(&arena,&r,33));
  r.p[i]=old+1;assert(!make_ui(&arena,&r,33));
  r.p[i]=old;
 }
 for(unsigned i=0;i<4;i++)r.p[i+4]=r.p[i];
 assert(!make_ui(&arena,&r,33));
 for(unsigned i=0;i<4;i++)r.p[i+4]+=32768;
 arena.target_table[511]=1;assert(!make_ui(&arena,&r,33));arena.target_table[511]=0;
 assert(make_ui(&arena,&r,33)&&!make_ui(&arena,&r,33));
 for(unsigned t=0;t<6;t++)for(unsigned j=0;j<512;j++){
  uint64_t *p=t<4?arena.base.table[t]:t==4?arena.source_table:arena.target_table;
  p[j]^=128;assert(!audit_ui(&arena,&r,33));p[j]^=128;
 }
 assert(audit_ui(&arena,&r,33));
 puts("PASS 3072 PTE mutations, 464 bad addresses, stale epoch, v5 and alias rejection");
}
static uint32_t image[1792][848],panel[2000][1200];
static uint32_t input[91*1024] __attribute__((aligned(4096)));
static uint32_t output[114*1024] __attribute__((aligned(4096)));
static unsigned issued,shown,bad;
static int transfer(void *ctx,const uint32_t *ib,unsigned n,unsigned id){
 (void)ctx;
 assert(n==83&&ib[3]==id&&ib[81]==~id&&id==255+issued);
 assert(ib[32]==DST_SLOT&&ib[41]==SRC_SLOT&&ib[75]==DST_SLOT);
 assert(ib[37]==0x7c039b&&ib[40]==0x38033c&&ib[48]==0x6f00);
 unsigned w=(ib[37]&65535)+1,h=(ib[37]>>16)+1;
 unsigned sw=ib[40]&32767,sh=ib[40]>>15;
 unsigned sp=(ib[43]>>9)*16,dp=ib[34]*16;
 issued++;
 if(bad==issued)return 0;
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)
  output[y*dp+x]=input[((2*y+1)*sh/(2*h))*sp+(2*x+1)*sw/(2*w)];
 if(bad==17)output[924]^=1;
 if(bad==18)output[114*1024-1]^=1;
 return 1;
}
static int present(void *ctx,unsigned y,const uint32_t *p,unsigned pitch){
 (void)ctx;
 assert(y==shown*125&&pitch==928);
 if(bad==19)return 0;
 for(unsigned j=0;j<125;j++)memcpy(&panel[y+j][138],p+j*pitch,924*4);
 ++shown;return 1;
}
#include "mock.h"
#define BANK_FSR_STATUS (~0x600u)
struct vctx {
 unsigned phase,posted,last_rp,last_wp,cp_error,fsr,gfsr;
 struct {unsigned retained;}bind;
 struct bridge_slot *s;
 struct {uintptr_t base;}dma;
 struct ui_reservation memory;
 uint64_t root;
 uint32_t gpu[4096];
};
#define hakios_tl(...) ((void)0)
static int cp_gate(void *ctx,uint64_t e){return ctx&&e==33&&!revoked;}
static int cp_wait(void *ctx){return wait_tick(ctx);}
static void hakios_barrier(void){}
static unsigned cleaned;
static void hakios_cache_flush(uintptr_t x,uintptr_t end){
 assert(x>=(uintptr_t)&arena && end<=(uintptr_t)&arena+sizeof arena && end>x);
 if(x==(uintptr_t)arena.source)cleaned|=1;
 if(x==(uintptr_t)arena.target)cleaned|=2;
 if(x==(uintptr_t)arena.scratch)cleaned|=4;
 if(x==(uintptr_t)arena.indirect)cleaned|=8;
 if(x>=(uintptr_t)arena.ring&&end<=(uintptr_t)(arena.ring+8192))cleaned|=16;
}
static int cp_readback(void *ctx,struct cp_sample *q){
 struct vctx *v=ctx;
 if(v->gpu[0x807]!=state.wp){
  assert(cleaned==31);cleaned=0;dirty=1;
  if(!submit(NULL,v->gpu[0x807]))return 0;
  v->gpu[0x806]=state.rp;
 }
 return sample(NULL,q);
}
static int begin_r31_frame(struct vctx *v){return !!v&&!revoked;}
static int end_r31_frame(struct vctx *v){return !!v&&!revoked;}
#include "runtime.h"
static void check_real_callbacks(void){
 static struct vctx v;
 struct bridge_slot slot={.epoch=33};
 v.phase=6;v.posted=3;v.bind.retained=1;v.s=&slot;v.dma.base=(uintptr_t)&arena;
 v.memory=r;v.root=r.p[0];v.gpu[0x806]=v.gpu[0x807]=19;
 submitted=visible=dirty=waited=revoked=fail=0;
 memset(arena.ring,0,sizeof arena.ring);memset(arena.scratch,0,sizeof arena.scratch);
 assert(first_stage(arena.ring,8192,arena.scratch,1024,33));
 uint32_t id=bridge_cookie(33);
 state=(struct cp_sample){19,19,0,1,id,~id};
 uint32_t *p=arena.scratch;
 p[0]=id;p[16]=~id;p[32]=0x5aa55aa5;p[48]=0x30;p[49]=0x1200140;p[51]=58;
 p[53]=923;p[56]=0x33;p[57]=0x99;p[58]=0xee;p[59]=0xff;p[60]=b_pixel(0);
 for(unsigned j=0;j<924;j++)p[80+j]=b_pixel((2*j+1)*828/1848);
 #define PRESENT_UI gta31_draw(image[0],sizeof image,sizeof image[0],display,&v)
 assert(!PRESENT_UI&&!submitted);
 assert(ui_attach(&v));r31.busy=1;assert(!PRESENT_UI&&!submitted);r31.busy=0;
 cleaned=0;
 assert(PRESENT_UI==1&&PRESENT_UI==1&&visible==32&&r31.frames==2);
 assert(submitted==32&&r31.submitted==32&&!memcmp(panel,reference,sizeof panel));
 v.fsr=1;assert(PRESENT_UI==-1&&submitted==32);
 v.fsr=0;assert(!PRESENT_UI&&submitted==32&&!r31.ready);
 puts("PASS R31 runtime.h real callback path with mock registers: 32 completed, ordering, exclusion, fault, CPU fallback");
}
int main(void){
 mappings();
 struct strip_io io={0,transfer,present,input,output,sizeof input,sizeof output};
 for(unsigned y=0;y<1792;y++)for(unsigned x=0;x<828;x++)image[y][x]=y*828+x;
 #define RUN(v,s) strip_frame(&io,v,255,image[0],s,3392)
 assert(!RUN(5,sizeof image)&&!RUN(6,3392*1791+3311));
 io.in=output;assert(!RUN(6,sizeof image));io.in=input;
 assert(!issued&&!shown);
 assert(RUN(6,sizeof image)&&issued==16&&shown==16);
 unsigned same=0;
 for(unsigned y=0;y<2000;y++)for(unsigned x=0;x<1200;x++){
  unsigned ix=x-138;
  unsigned want=ix<924?image[(2*y+1)*1792/4000][(2*ix+1)*828/1848]|0xff000000u:0;
  assert(panel[y][x]==want);same++;
 }
 stream_tests();check_real_callbacks();
 for(bad=1;bad<=19;bad++){
  issued=shown=0;assert(!RUN(6,sizeof image));
  assert(shown==(bad<=16?bad-1:0));
 }
 printf("PASS HOST MODEL ONLY: %u pixels including margins, 19 injected failures, v5 refused\n",same);
}
