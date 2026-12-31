#pragma once
/* A new input event may bypass ramp latency, never the existing power gates. */
static inline unsigned interactive_floor(unsigned want,unsigned start,unsigned rows,
 const unsigned *rates,unsigned cap,unsigned mask,bool allowed,uint64_t now,uint64_t hint,uint64_t span){
 if(!allowed || mask!=0x2bu || !hint || now<hint || now-hint>=span ||
    start>=rows || want>=rows || !rates[want] || rates[want]>cap)return want;
 unsigned best=want;
 for(unsigned i=start;i<rows;i++)
  if(rates[i]>rates[best] && rates[i]<=cap && rates[i]<=1536000u)best=i;
 return best;
}
