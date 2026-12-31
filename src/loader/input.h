#pragma once
enum flow_kind { UNTRUSTED, DRAIN, NEUTRAL, WEAK_IN, NET_IN };
struct input_history {
 uint64_t last,start,first_off;
 unsigned charging,off,running,source;
};
static inline unsigned cell_flow(int trusted,int ma){
 return !trusted?UNTRUSTED:ma>=50?DRAIN:ma>=0?NEUTRAL:ma>-100?WEAK_IN:NET_IN;
}
/* Two corroborating readings on each edge. APSD describes port type,
 * not presence. A gap invalidates continuity, including boost evidence. */
static inline uint64_t observe(struct input_history *h,uint64_t ms,unsigned src,
 unsigned active,unsigned flow){
 if(!ms || ms<=h->last || ms-h->last>11000 || h->source!=src ||
    flow==UNTRUSTED || active>1)*h=(struct input_history){0};
 h->last=ms; h->source=src;
 if(!ms||flow==UNTRUSTED||active>1)return 0;
 if(active==1 && flow==NET_IN){
  if(!h->charging&&!h->running)h->start=ms;
  if(h->charging<2)h->charging++;
  if(h->charging==2)h->running=1;
  h->off=0;
 }else{
  h->charging=0;
  if(h->running && active==0 && (flow==DRAIN || flow==NEUTRAL)){
   if(!h->off)h->first_off=ms;
   if(++h->off==2){
    uint64_t duration=h->first_off-h->start;
    h->off=h->running=0;
    return duration;
   }
  }else h->off=0;
 }
 return 0;
}
