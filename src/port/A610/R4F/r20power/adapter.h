/* Early boot supply acquisition and reverse-order release. */
#include "../r7/gpu/domains.h"
#include "roots.h"
struct borrowed_power {struct root_lease roots;volatile uint32_t *cc; bool borrowed;};
static uint32_t local_read(void *ctx,unsigned reg){
 struct borrowed_power *p=ctx;
 return p->cc[reg/4];
}
static void local_write(void *ctx,unsigned reg,uint32_t value){
 struct borrowed_power *p=ctx;
 if(!p->borrowed)return;
 p->cc[reg/4]=value;
 hakios_barrier();
}
static void local_wait(unsigned us){delay(us);}
static bool local_reserve(void *ctx){
 struct borrowed_power *p=ctx;
 if(!p->cc||p->borrowed||!gta4l_gpu_reserve())return false;
 if(!roots_take(p->cc,&p->roots)){
  if(roots_drop(p->cc,&p->roots))p->borrowed=!gta4l_gpu_release();
  else p->borrowed=true;
  return false;
 }
 p->borrowed=true;
 return true;
}
static bool local_release(void *ctx){
 struct borrowed_power *p=ctx;
 if(!p->borrowed)return false;
 if(!roots_drop(p->cc,&p->roots)||!gta4l_gpu_release())return false;
 p->borrowed=false;
 return true;
}
