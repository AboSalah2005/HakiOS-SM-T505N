#pragma once
static int attach31(struct vctx *v,uint32_t old){
 if(!v->stay||v->phase!=2||v->pas!=3||v->posted||
    (old&~0x03000000u)!=0x200263ffu||v->l.id0!=0x4c017e04u||
    v->l.id1!=0x20000005u||!(v->l.ctrl&1024)||!d_idle(v))return 0;
 uint32_t want=s2_cb0(v);
 if(want!=0x20006300u)return 0;
 v->route_step=31;
 for(unsigned i=0;i<4;i++)if(!route_is(v,0,old))return 0;
 v->route_step=32;
 v->mmu[768]=want;hakios_barrier();
 for(unsigned i=0;i<8;i++){
  if(!route_is(v,0,want)||!d_idle(v))return 0;
  if(i!=7)delay(1);
 }
 v->route_step=33;
 return route_is(v,0,want);
}
