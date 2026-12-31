#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui_row.h"
int main(){
 assert(ui_geometry(1200,2000,4800,0,0,828,1792,138,0,1062,2000,138,1062,0,2000));
 for(int i=0;i<14;i++){
  int a[]={1200,2000,4800,0,0,828,1792,138,0,1062,2000,138,1062,0,2000};
  a[i]--;
  assert(!ui_geometry(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10],a[11],a[12],a[13],a[14]));
 }
 for(unsigned step=1;step<=2000;step++){
  unsigned reused=0;
  for(unsigned i=0;i<2000;i+=step){
   unsigned end=i+step<2000?i+step:2000;
   for(unsigned y=i;y<end;y++){
    assert(ui_source_y(y)==(2*y+1)*1792/4000 && ui_source_y(y)<1792);
    if(ui_repeat(y,end)){assert(y+1<end&&ui_source_y(y)==ui_source_y(y+1));reused++;y++;}
   }
  }
  if(step==16 || step==2000)printf("stripe=%u reused=%u\n",step,reused);
 }
 alignas(64) uint32_t src[829],out[2400];
 for(unsigned z=0;z<256;z++){
  unsigned delta=z&1;
  uint32_t mask=(z&2)?0xff000000u:0u;
  for(unsigned i=0;i<829;i++)src[i]=i*0x77aa11u+z*0x336699u;
  memset(out,0x5a,sizeof out);
  if(z&4)ui_emit<true>(out+138,out+1338,src+delta,mask);
  else ui_emit<false>(out+138,NULL,src+delta,mask);
  unsigned edge=0;
  for(unsigned i=0;i<2400;i++){
   unsigned x=i%1200-138;
   uint32_t ref=((i<1200||(z&4))&&x<924)?(src[delta+((2*x+1)*828)/1848]|mask):0x5a5a5a5a;
   assert(out[i]==ref);
   if(i<1200&&x<924&&out[i]==(src[delta+x*828/924]|mask))edge++;
  }
  assert(edge==516);
 }
 uint32_t cache[12]={0};
 const uint32_t alpha=0xff000000;
 for(unsigned x=0;x<828;x++)src[x]=(x<<24)|0x112233;
 assert(ui_emit<true>(out,out+1200,src,alpha,cache,false)==0);
 assert(ui_emit<true>(out,out+1200,src,alpha,cache,true)==12);
 for(unsigned pos=0;pos<828;pos++){
   src[pos]^=1;
   assert(ui_emit<true>(out,out+1200,src,alpha,cache,true)==10);
   for(unsigned x=0;x<924;x++) {
    uint32_t val=src[(2*x+1)*828/1848]|alpha;
    assert(out[x]==val && out[x+1200]==val);
   }
   src[pos]^=1;
   assert(ui_emit<true>(out,out+1200,src,alpha,cache,true)==10);
 }
 cache[8]=0;
 assert(ui_emit<true>(out,out+1200,src,alpha,cache,true)==11);
 memset(out,0,sizeof out);
 assert(!ui_emit<true>(out,out+1200,src,alpha,cache,false));
 for(unsigned x=0;x<924;x++)assert(out[x]==0xff112233&&out[1200+x]==0xff112233);
 assert(ui_emit<false>(out,NULL,src,alpha,cache,true)==6);
 assert(!ui_emit<false>(out,NULL,src,0,cache,true));
 alignas(16) uint32_t panel[2400]={};
 for(unsigned base=136;base<=138;base+=2){
  memset(panel,0,sizeof panel);
  assert(!ui_emit<true>(panel+base,panel+1200+base,src,alpha,cache,false));
  for(unsigned x=0;x<2400;x++)
   assert(panel[x]==((x%1200>=base&&x%1200<base+924)?0xff112233u:0));
 }
 puts("PASS panel+544 and panel+552 alignment, adjacent canaries");
 puts("PASS 828 isolated color changes, alpha, 1/2 rows, invalidation");
 puts("PASS 2000 stripes, 614400 words incl margins and non-written second rows");
}