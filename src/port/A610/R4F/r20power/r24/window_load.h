#pragma once
/* Absolute ticks, one cumulative per-CPU idle counter per decision window.
 * A quick input decision must not consume the regular sample. */
struct load_window { uint64_t start, idle[7]; unsigned valid; };
static inline void load_snapshot(struct load_window *w, uint64_t now,
 const uint64_t *idle, unsigned valid, int commit, uint32_t *out){
 uint64_t span=now-w->start;
 for(unsigned i=0;i<7;i++){
  unsigned bit=1u<<i;
  out[i]=0;
  if((valid&w->valid&bit) && now>w->start && span<=((uint64_t)-1)/100 &&
     idle[i]>=w->idle[i]){
   uint64_t delta=idle[i]-w->idle[i];
   if(delta<span)out[i]=(uint32_t)((span-delta)*100/span);
  }
  if(commit)w->idle[i]=idle[i];
 }
 if(commit){w->start=now; w->valid=valid&127;}
}
