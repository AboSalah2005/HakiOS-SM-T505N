#pragma once
/* A loader advisory for net discharge is not a request to keep the
 * display dim until the CPU is eligible to boost. Recover on consecutive
 * valid gauge samples independent of the processor load or UI activity. */
struct light_guard {unsigned last,stable;};
static inline unsigned panel_limit(struct light_guard *g,unsigned level,unsigned poll,bool fresh,int mv,int batt,int die){
 if(level>=2||!fresh||!poll||mv<3750||mv>4450||batt<5||batt>33||die<100||die>550){
  g->last=poll;g->stable=0;
  return level>=2 ? 115:165;
 }
 if(g->last!=poll){
  if(g->last+1u!=poll)g->stable=0;
  if(g->stable<3)++g->stable;
  g->last=poll;
 }
 return !level||g->stable==3 ? 1000:165;
}
/* A level-1 near-neutral sample used to be mutually exclusive with
 * clearing the level-0 high clock latch. Keep that latch for high clocks.
 * Grant only intermediate clocks after four independent stable samples. */
static inline bool ui_medium(bool mid_ok,bool full_flow,bool conserving,int ma){
 return mid_ok && (full_flow || (conserving && ma>=-49 && ma<50));
}
