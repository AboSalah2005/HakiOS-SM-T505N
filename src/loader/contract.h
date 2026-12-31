#pragma once
#define UI_CP 61031u
#define UI_HEAD 0x3133475242445447ULL
#define UI_TAIL 0x3133444e45415447ULL
#define UI_BANK_PAGES 232u
static inline int ui_preflight(unsigned cores,int explicit_cp,int patched,int other,
 int embedded,int write,int busy,uint64_t resident,uint64_t low,uint64_t high){
 return cores==7&&explicit_cp&&patched&&other&&!embedded&&!write&&!busy&&
    resident==173228032ULL&&low>=0x99000000ULL&&high>low&&high<=0x100000000ULL&&
    !((low|high)&4095)&&high-low>=UI_BANK_PAGES*4096;
}
