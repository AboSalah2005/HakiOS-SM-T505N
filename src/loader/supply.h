#pragma once
enum {R21_CFG,R21_CX,R21_GMU,R21_GX,R21_GFX};
static inline int supply_stage(volatile uint32_t *cc,unsigned i){
 if(!cc)return 0;
 #define CC(a) cc[(a)/4]
  if(i==R21_CFG)return (CC(0x106c)&0x80000003u)==1 && (CC(0x100c)&0x80000003u)==1 &&
    (CC(0x1508)&1) && !(CC(0x1008)&1);
  if(i==R21_CX && (CC(0x1540)&0x80000000u)&&!(CC(0x106c)&1))return 1;
  if(i==R21_GMU && !(CC(0x1120)&0x80000001u)&&(CC(0x1124)&0x371f)==0x505 &&
     (CC(0x1098)&0x80000001u)==1)return 1;
  if(i==R21_GX && (CC(0x100c)&0x80000001u)==0x80000000u && !(CC(0x1508)&1) && !(CC(0x1008)&1))return 1;
  if(i==R21_GFX && !(CC(0x101c)&0x80000001u)&&(CC(0x1020)&0x371f)==0x303 &&
     (CC(0x1054)&0x80000001u)==1 && (CC(0x100)&0x80400007u)==0x80000007u &&
     CC(0x104)==0x21 && CC(0x108)==0x55555555 && (CC(0x10c)&255)==0x55 &&
     (CC(0x110)&0x01338002u)==0x01200002u)return 1;

 #undef CC
 return 0;
}
static inline int supply_live(volatile uint32_t *cc){
 return supply_stage(cc,R21_CX)&&supply_stage(cc,R21_GX)&&
        supply_stage(cc,R21_GMU)&&supply_stage(cc,R21_GFX);
}
/* SNOC belongs to the local acquisition only. Never infer ownership
 * from a warm domain. Firmware leases use a separate owner. */
static inline int local_link_allowed(int acquired,int borrowed,unsigned held,unsigned required,int parents){
 return acquired && borrowed && required && held==required && parents;
}
