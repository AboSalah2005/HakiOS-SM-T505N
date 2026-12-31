#pragma once
/* Specialize single CAS by width. Retain gta_exchange for
 * atomicity, user address validation, fault handling and ordering. */
static inline __attribute__((always_inline)) bool ui_cas_width(arm_saved_state_t *ss,uint32_t instr,unsigned *kind,uint64_t pc,unsigned width){
    uint64_t mask=size_mask(width);
    unsigned rs=(instr>>16)&31;
    uint64_t address=xreg(ss,(instr>>5)&31,true);
    if(address&(width-1))return false;
    uint64_t old[2]={0,0};
    *kind=EMU_LSE_CAS;
    if(gta_exchange(address,xreg(ss,rs,false)&mask,xreg(ss,instr&31,false)&mask,old,9,0,0,width))return false;
    set_xreg(ss,rs,old[0]&mask,false);
    set_saved_state_pc(ss,pc+4);
    return true;
}

static inline bool ui_cas(arm_saved_state_t *ss,uint32_t word,unsigned *kind,uint64_t pc){
 switch(word>>30){
 case 3:return ui_cas_width(ss,word,kind,pc,8);
 case 2:return ui_cas_width(ss,word,kind,pc,4);
 case 1:return ui_cas_width(ss,word,kind,pc,2);
 default:return ui_cas_width(ss,word,kind,pc,1);
 }
}
