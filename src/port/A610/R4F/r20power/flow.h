#pragma once
/* Negative current is inflow on gta4l QG. Do not count repeated DVFS
 * reads as independent fuel-gauge samples or equate zero to charging. */
struct flow_guard { unsigned last, gains, losses; bool conserve; };
static inline bool flow_allow(struct flow_guard *s,unsigned poll,bool fresh,int mv,int ma){
 if(!fresh||!poll||mv<2500||mv>5000||ma< -10000||ma>10000){
  s->last=0;s->gains=s->losses=0;return false;
 }
 if(poll!=s->last){
  if(poll!=s->last+1u)s->gains=s->losses=0;
  s->last=poll;
  if(ma<=-100){
   s->losses=0;
   if(s->gains<6)++s->gains;
   if(s->gains>=6)s->conserve=false;
  }else{
   s->gains=0;
   if(mv<3750 || ma>=50){
    if(s->losses<3)++s->losses;
    if(s->losses>=3)s->conserve=true;
   }else s->losses=0;
  }
 }
 return !s->conserve && ma<50 && (mv>=3750 || (ma<=-100&&s->gains>=3));
}
