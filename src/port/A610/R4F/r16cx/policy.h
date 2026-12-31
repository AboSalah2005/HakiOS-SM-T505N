#pragma once
#include "thermal_core.h"
struct heat_guard {unsigned good,last_poll; bool hot;};
static inline bool safe_sample(struct heat_guard *h, int temp10, bool fresh, int mv, int batt, unsigned budget, unsigned poll){
    if(temp10>=700) h->hot=true;
    if(temp10>=100 && temp10<=620) h->hot=false;
    if(!poll || !fresh || budget || mv<3700 || mv>4450 || batt<5 || batt>=40 ||
       temp10<100 || temp10>=700 || h->hot){h->good=0;h->last_poll=poll;return false;}
    /* 250 ms decisions share a slower PMIC producer. Only consecutive
     * unique valid polls count. A veto takes effect even on a repeated poll. */
    if (h->last_poll!=poll) {
        if (poll!=h->last_poll+1u) h->good=0;
        h->last_poll=poll;
        if (h->good<8) ++h->good;
    }
    return h->good>=8;
}
static inline unsigned next_row(unsigned initial,unsigned current,unsigned base,
    const unsigned *rates,unsigned rows,unsigned cap,unsigned peak,unsigned *calm,
    bool boost,bool revert){
    if(revert || initial>=rows || current>=rows) {*calm=0;return initial;}
    if(peak<30){if(*calm<4)++*calm;}else *calm=0;
    if(*calm>=4)return initial;
    if(!boost)return peak>=60 || current>base ? base:current;
    unsigned want=initial;
    for(unsigned r=initial+1;r<rows;r++){
        if(!rates[r] || rates[r]>cap)continue;
        if(r<=current)want=r;
        else if(peak>=70){want=r;break;}
    }
    if(peak>=60 && want<base && rates[base]<=cap)want=base;
    return want;
}
