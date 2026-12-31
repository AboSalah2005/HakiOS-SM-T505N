extern void repaint(uint32_t *,const uint32_t *,unsigned);
static uint32_t reference[2000][1200] __attribute__((aligned(16)));
static struct cp_sample state;
static unsigned dirty,submitted,visible,fail,waited,revoked;
static int live(void *c,uint64_t e,const struct ui_space *m){
 (void)c;return !revoked&&e==33&&m==&arena;
}
static int clean(void *c,struct ui_space *m,unsigned start,unsigned end){
 (void)c;assert(!dirty&&m==&arena&&start==state.rp&&end!=start);
 assert(!m->scratch[0]&&!m->scratch[16]);
 if(fail==1)return 0;
 dirty=1;return 1;
}
static int sample(void *c,struct cp_sample *q){(void)c;*q=state;return 1;}
static int submit(void *c,unsigned end){
 (void)c;assert(dirty);dirty=0;submitted++;
 unsigned i=state.rp;
 if(i==8187){assert(arena.ring[i]==a610_type7(0x10,4));i=0;}
 assert(arena.ring[i+1]==a610_type7(0x3f,3)&&arena.ring[i+2]==UI_IB_VA&&arena.ring[i+4]==83);
 assert(end==(i+8)%8192);
 uint32_t *p=arena.scratch,*buf=arena.indirect,id=buf[3];
 if(fail==2||(fail==15&&submitted==9))return 0;
 if(fail==3)revoked=1;
 p[0]=id;p[16]=~id;p[32]=0x5aa55aa5;p[48]=0x30;p[49]=DST_SLOT;p[51]=58;p[53]=buf[37];
 for(unsigned y=0;y<125;y++)for(unsigned x=0;x<924;x++)
  arena.target[928*y+x]=arena.source[832*((2*y+1)*112/250)+(2*x+1)*828/1848];
 p[60]=arena.target[0];
 state=(struct cp_sample){end,end,0,1,id,~id};
 if(fail==4)state.fault=1;
 if(fail==5)state.fence^=1;
 if(fail==6)state.idle=0;
 if(fail==7)p[49]^=4;
 if(fail==8)arena.target[924]=0;
 if(fail==9)p[60]^=1;
 if(fail==10)state.rp=end+1;
 if(fail==11)state.wp=end+1;
 if(fail==12)p[32]=0;
 return 1;
}
static int wait_tick(void *c){(void)c;return ++waited<3;}
static int invalidate(void *c,struct ui_space *m){
 (void)c;assert(m==&arena);return !(fail==13&&submitted);
}
static int display(void *c,unsigned y,const uint32_t *data,unsigned pitch){
 (void)c;assert(!dirty&&y==(visible%16)*125&&pitch==928);
 if(fail==14)return 0;
 for(unsigned row=0;row<125;row++)for(unsigned x=0;x<924;x++)
  assert(data[row*pitch+x]==(0xff000000u|image[(2*(y+row)+1)*1792/4000][(2*x+1)*828/1848]));
 for(unsigned row=0;row<125;row++)memcpy(&panel[y+row][138],data+row*pitch,924*4);
 visible++;return 1;
}
static void stream_tests(void){
 struct stream_ops b={NULL,live,clean,submit,sample,wait_tick,invalidate,display};
 repaint(reference[0],image[0],848);
 for(fail=0;fail<=15;fail++){
  memset(panel,0,sizeof panel);
  struct stream s={0};
  submitted=visible=dirty=waited=revoked=0;
  memset(arena.ring,0,sizeof arena.ring);
  memset(arena.scratch,0,sizeof arena.scratch);
  assert(first_stage(arena.ring,8192,arena.scratch,1024,33));
  uint32_t id=bridge_cookie(33);
  state=(struct cp_sample){19,19,0,1,id,~id};
  assert(!stream_open(&s,&arena,&r,33,&b));
  uint32_t *p=arena.scratch;
  p[0]=id;p[16]=~id;p[32]=0x5aa55aa5;p[48]=0x30;p[49]=0x1200140;p[51]=58;
  p[53]=923;p[56]=0x33;p[57]=0x99;p[58]=0xee;p[59]=0xff;p[60]=b_pixel(0);
  for(unsigned j=0;j<924;j++)p[80+j]=b_pixel((2*j+1)*828/1848);
  assert(stream_open(&s,&arena,&r,33,&b));
  #define DRAW stream_draw(&s,image[0],sizeof image,sizeof image[0])
  if(!fail){
   assert(DRAW&&DRAW&&visible==32&&submitted==32);
   assert(!memcmp(panel,reference,sizeof panel));
   s.head=state.rp=state.wp=8187;assert(DRAW&&s.head==128);
   s.head=state.rp=state.wp=8184;assert(DRAW&&s.head==120);
   s.token=0xfffffffeu;assert(!DRAW&&s.quarantined);
  }else{
   assert(!DRAW&&visible==(fail==15?8:0)&&s.quarantined);
   assert(memcmp(panel,reference,sizeof panel));
   repaint(panel[0],image[0],848);
   assert(!memcmp(panel,reference,sizeof panel));
   unsigned n=submitted;assert(!DRAW&&submitted==n);
  }
 }
 puts("PASS HOST repeated IBs, full raster, two ring wraps, token limit, 15 quarantine paths, R30A full repaint");
}
