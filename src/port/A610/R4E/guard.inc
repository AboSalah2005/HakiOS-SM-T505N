#include "budget.h"
#include "policy.h"
static vm_offset_t gta_tm;
static struct heat_guard guard;
static uint32_t last_polls;
static uint64_t changed;
static bool power_sample(uint64_t stamp,int *mv,int *temp){
    if(!gta_word)return false;
    volatile uint32_t *p=gta_word-13;
    uint32_t seq=p[4];
    __asm__ volatile("dmb sy" ::: "memory");
    unsigned flags=p[5], polls=p[11], level=p[13];
    *mv=(int)p[7]; *temp=(int)p[9];
    __asm__ volatile("dmb sy" ::: "memory");
    if((seq&1) || seq!=p[4] || !polls || flags!=10 || level!=0x47544100u)return false;
    if(last_polls!=polls){last_polls=polls;changed=stamp;}
    return stamp-changed<6000000;
}
static int cpu_hot(void){
    if(!gta_tm)return TH_NONE;
    int highest=TH_NONE;
    for(unsigned s=6;s<=12;s++){
        int temp=TH_NONE;
        for(unsigned n=0;n<4 && temp==TH_NONE;n++)
            temp=th_tsens_tenths(rd(gta_tm+0xa0+s*4));
        if(temp<100)return TH_NONE;
        if(temp>highest)highest=temp;
    }
    return highest;
}
