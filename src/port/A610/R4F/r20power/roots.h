#pragma once
/* Only borrow a preconfigured SM6115 parent. No PLL, rate or source changes. */
struct root_lease {unsigned owned;};
static bool roots_drop(volatile uint32_t *cc,struct root_lease *r){
 const unsigned reg[]={0x1120/4,0x101c/4};
 for(unsigned j=2;j>0;j--){
  unsigned i=j-1,bit=1u<<i;
  if(!(r->owned&bit))continue;
  uint32_t x=cc[reg[i]];
  if((x&3)!=2)return false;
  cc[reg[i]]=x&~2u;hakios_barrier();
  unsigned n=0;
  while(n++<500 && (cc[reg[i]]&0x80000003u)!=0x80000000u)delay(1);
  if((cc[reg[i]]&0x80000003u)!=0x80000000u)return false;
  r->owned&=~bit;
 }
 return true;
}
static bool roots_take(volatile uint32_t *cc,struct root_lease *r){
 if(!cc||r->owned||!sm6115_configured(cc,0x06010000,0x5990000))return false;
 const unsigned reg[]={0x1120/4,0x101c/4};
 for(unsigned i=0;i<2;i++){
  uint32_t x=cc[reg[i]];
  if(x&1)return false;
  if(!(x&0x80000000u))continue;
  if(x&2)return false;
  r->owned|=1u<<i;
  cc[reg[i]]=x|2u;hakios_barrier();
  unsigned n=0;
  while(n++<500 && (cc[reg[i]]&0x80000003u)!=2)delay(1);
  if((cc[reg[i]]&0x80000003u)!=2)return false;
 }
 return sm6115_handoff(cc,0x06010000,0x5990000);
}
