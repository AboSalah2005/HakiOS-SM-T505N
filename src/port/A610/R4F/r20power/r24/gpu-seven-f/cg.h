#pragma once
/* CoreGraphics 24B119 __TEXT,__text. Match exactly scalar FADD H,
 * independent of which UI service hosts it. Preserve FPCR handling in
 * rb_step and the existing earlier backboardd row handoff. */
static inline bool cg_add_pc(uint64_t pc,uint64_t slide,uint32_t instr) {
 if((instr&0xffe0fc00u)!=0x1ee02800u || pc<slide || (pc&3))return false;
 uint64_t addr=pc-slide;
 return addr>=0x183b17dc0ULL && addr<0x184082fb4ULL;
}
