/* Boot-time, synchronous use only, before the display takes the RPM channel.
 * No RPM writes. A borrowed vote must cover the SM6115 320 MHz floor. */
#include "../r7/gpu/domains.h"
struct borrowed_power {volatile uint32_t *cc; bool borrowed;};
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
 if(!p->cc||p->borrowed||!gta4l_gpu_pair_stable())return false;
 p->borrowed=true;
 return true;
}
static bool local_release(void *ctx){
 struct borrowed_power *p=ctx;
 if(!p->borrowed)return false;
 p->borrowed=false;
 return gta4l_gpu_pair_stable();
}
