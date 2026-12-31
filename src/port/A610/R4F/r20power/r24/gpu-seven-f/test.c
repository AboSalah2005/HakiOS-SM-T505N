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
 stream_tests();
 for(bad=1;bad<=19;bad++){
  issued=shown=0;assert(!RUN(6,sizeof image));
  assert(shown==(bad<=16?bad-1:0));
 }
 printf("PASS HOST MODEL ONLY: %u pixels including margins, 19 injected failures, v5 refused\n",same);
}
