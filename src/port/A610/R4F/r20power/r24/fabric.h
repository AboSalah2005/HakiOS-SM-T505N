#pragma once
/* No SM7150 offsets. gcc points at the SM6115 CFG group (0x01436000).
 * ClockDxe gcc_hlos1_vote_gpu_smmu_clk is a separate resource. */
enum { FAB_CFG=1, FAB_MEM=2, FAB_SNOC=4, FAB_AHB=8, FAB_MMU=16, FAB_ALL=31 };
static inline unsigned fabric_mask(const volatile uint32_t *gcc,const volatile uint32_t *cc){
 if(!gcc || (gcc[1]&0x80000001u)!=1)return 0;
 unsigned m=FAB_CFG;
 if((gcc[3]&0x80000001u)==1)m|=FAB_MEM;
 if((gcc[6]&0x80000001u)==1)m|=FAB_SNOC;
 if(cc && (cc[0x1078/4]&0x80000001u)==1)m|=FAB_AHB;
 if(cc && (cc[0x5000/4]&0x80000001u)==1)m|=FAB_MMU;
 return m;
}
static inline int fabric_stable(unsigned first,unsigned second,int route,int power){
 return first==FAB_ALL && second==FAB_ALL && route==1 && power==1;
}
