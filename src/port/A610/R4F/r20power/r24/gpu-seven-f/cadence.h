#pragma once
/* Each isolated display job gets fresh hardware timing. A GPU job takes
 * sixteen serialized round trips. Don't put that cost on each subsequent
 * interactive frame if it exceeds one measured panel refresh. */
struct ui_cadence {uint64_t last, cost; unsigned cpu,gpu,avoided;};
static inline bool ui_hardware(struct ui_cadence *p,uint64_t now,uint64_t gap,uint64_t period,uint64_t touch){
 bool moving=p->last && now>=p->last && now-p->last<gap;
 // A stalled producer can leave a long gap during a swipe. Also
 // cover the first newly produced frame after a delayed input, even
 // when the touch itself is older than the normal activity interval.
 bool input=touch && (touch>p->last || (now>=touch && now-touch<gap));
 p->last=now;
 if(period && p->cost>period && (moving || input)){
    if(!moving && input)++p->avoided;
    ++p->cpu;return false;
 }
 return true;
}
static inline void ui_completed(struct ui_cadence *p,uint64_t end){
 if(end>p->last)p->cost=end-p->last;
 ++p->gpu;
}
