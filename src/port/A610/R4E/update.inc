    uint64_t stamp=now_us();
    if(!gta_count || stamp<gta_next) return;
    gta_next=stamp+250000;
    gta_budget_read();
    int mv=0,batt=0,hot=cpu_hot();
    bool fresh=power_sample(stamp,&mv,&batt);
    bool go=safe_sample(&guard,hot,fresh,mv,batt,gta_budget_level);
    static unsigned samples;
    ++samples;
    for(unsigned i=0;i<gta_count;i++){
        struct gta_vote *v=&gta_votes[i];
        unsigned peak=0;
        for(unsigned c=0;c<7;c++) if(v->mask&(1u<<c))peak=MAX(peak,busy[c]);
        unsigned limit=(rd(v->limit)&0x3ffu)*19200u;
        unsigned cap=MIN(limit,v->cap);
        unsigned want=next_row(v->original,v->current,v->target,v->rate,v->rows,
          cap,peak,&v->calm,go,gta_budget_level==2 || guard.hot || batt>=40 || (mv>0 && mv<3650));
        if(rd(v->reg)!=v->current){gta_restore();return;}
        bool change=want!=v->current;
        if(change){
            wr(v->reg,want);
            __asm__ volatile("dsb sy" ::: "memory");
            if(rd(v->reg)!=want){gta_restore();return;}
            v->current=want;
        }
        if(samples==1 || samples%40==0 || (change && samples<100))
            hakios_tl("gta-dvfs: mask=%x busy=%u row=%u req=%u limit=%u t10=%d mv=%d batt=%d fresh=%u go=%u\n",v->mask,peak,want,v->rate[want],limit,hot,mv,batt,(unsigned)fresh,(unsigned)go);
    }
