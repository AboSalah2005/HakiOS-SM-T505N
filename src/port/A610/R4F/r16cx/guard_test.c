#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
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

int main(void){
 struct heat_guard g={0};
 for(unsigned i=1;i<=9;i++){
    for(unsigned j=0;j<20;j++)assert(safe_sample(&g,454,true,3764,21,0,i)==(i>=8));
 }
 assert(!safe_sample(&g,700,true,3764,21,0,9));
 assert(!safe_sample(&g,650,true,3764,21,0,10));
 assert(!safe_sample(&g,454,true,3764,21,0,11));
 assert(g.good==1);
 assert(!safe_sample(&g,454,true,3764,21,0,19)&&g.good==1);
 assert(!safe_sample(&g,454,true,3636,21,0,19)&&g.good==0);
 assert(!safe_sample(&g,454,true,3764,21,0,19)&&g.good==0);
 assert(!safe_sample(&g,454,true,3764,21,1,20));
 assert(!safe_sample(&g,454,false,3764,21,0,21));
 assert(!safe_sample(&g,454,true,3764,40,0,22));
 assert(!safe_sample(&g,454,true,3764,21,0,0));
 unsigned r[]={300000,600000,800000,1056000,1401600,1536000,1612800,1804800,2016000};
 for(unsigned c=0;c<9;c++)for(unsigned busy=0;busy<=100;busy++){
    unsigned calm=0;
    assert(next_row(0,c,3,r,9,2016000,busy,&calm,true,true)==0);
 }
 puts("PASS unique polls, stale/gapped/invalid samples, hysteresis, veto and 909 revert cases");
}
