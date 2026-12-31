#pragma once
#include "inspect.h"
struct rail_pair {struct cx_fields cx,mx;};
static inline bool rail_merge(struct rail_pair *p,uint32_t type,struct cx_fields f){
 if(!f.seen)return true;
 if(!p||(f.seen&~7u))return false;
 struct cx_fields *v=type==0x78637772?&p->cx:type==0x786d7772?&p->mx:NULL;
 if(!v)return false;
 if(f.seen&1)v->limit=f.limit;
 if(f.seen&2)v->enable=f.enable;
 if(f.seen&4)v->level=f.level;
 v->seen|=f.seen;return true;
}
static inline bool rail_complete(struct cx_fields v){
 return (v.seen&6)==6 && v.enable<=1 && v.level!=UINT32_MAX && (!(v.seen&1)||v.level<=v.limit);
}
static inline bool rails_complete(const struct rail_pair *p){
 return p && rail_complete(p->cx) && rail_complete(p->mx);
}
static inline bool rails_ready(const struct rail_pair *p){
 return rails_complete(p)&&p->cx.enable==1&&p->mx.enable==1&&
        p->cx.level>=64&&p->mx.level>=p->cx.level;
}
