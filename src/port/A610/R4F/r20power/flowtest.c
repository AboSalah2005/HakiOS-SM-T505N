#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include "flow.h"
int main(void){
 struct flow_guard s={0};
 for(unsigned i=1;i<=3;i++)assert(flow_allow(&s,i,true,3710,-224)==(i==3));
 for(unsigned i=0;i<500;i++)assert(!flow_allow(&s,4,true,3710,0));
 assert(s.losses==1&&!s.conserve);
 assert(!flow_allow(&s,5,true,3710,0));
 assert(!flow_allow(&s,6,true,3710,130)&&s.conserve);
 for(unsigned i=7;i<=11;i++)assert(!flow_allow(&s,i,true,3750,-110));
 assert(flow_allow(&s,12,true,3750,-110));
 assert(!flow_allow(&s,13,false,3800,-150));
 assert(!flow_allow(&s,15,true,3720,-120));
 assert(!flow_allow(&s,17,true,3720,-120)&&s.gains==1);
 assert(!flow_allow(&s,18,true,3950,101));
 assert(!flow_allow(&s,19,true,3950,-11000));
 puts("PASS stale, repeated, skipped, drain, neutral, recovery and implausible QG readings");
}
