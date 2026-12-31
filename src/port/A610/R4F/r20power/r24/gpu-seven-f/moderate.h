/* Level 1 retains the loader's dimming. Allow only a bounded intermediate
 * OSM row on repeated fresh near-neutral samples. No voltage writes. */
struct mid_guard {unsigned streak,last;bool warm;};
static bool moderate(struct mid_guard *g,unsigned level,unsigned polls,bool fresh,
 int mv,int ma,int battery,int die){
    if(die>=600||battery>=36)g->warm=true;
    if(die>=100&&die<=550&&battery>=5&&battery<=33)g->warm=false;
    if(!fresh||level!=1||!polls||mv<3750||mv>4450||ma<=-50||ma>=50||
       battery<5||battery>=36||die<100||die>=600||g->warm){
        g->streak=0;g->last=polls;return false;
    }
    if(g->last!=polls){if(polls!=g->last+1u)g->streak=0;g->last=polls;if(g->streak<4)++g->streak;}
    return g->streak>=4;
}

struct burst_state { unsigned left,rest; uint64_t seen; };
static bool allow_burst(struct burst_state*s,bool ready,uint64_t now,uint64_t hint,uint64_t ttl){
    bool fresh=hint>s->seen && now>=hint && now-hint<ttl;
    if(!ready)s->left=0;
    if(s->rest)--s->rest;
    if(ready&&fresh&&!s->rest&&!s->left){s->left=6;s->rest=32;}
    if(!s->left)return false;
    if(fresh)s->seen=hint;
    --s->left;
    return true;
}
