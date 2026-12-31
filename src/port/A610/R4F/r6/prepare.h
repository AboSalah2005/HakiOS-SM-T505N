/* Configure no clocks if the parent domains cannot be verified.
 * A prior run showed a valid enable vote with CLK_OFF still set.
 * A firmware-owned live SNOC is never toggled or released here. */
static unsigned a610_prepare_link(struct gate_sample *t,struct a610_link *l){
    t->cfg=gate_read(0);t->mem=gate_read(2);t->snoc=gate_read(5);
    l->route=-1;
    if(!l->cc || (t->cfg&0x80000001u)!=1)return 4;
    l->route=-2;
    if(!a610_powered(l))return 5;
    l->route=-6;
    if(!sm6115_handoff(l->cc,gta4l_a610.chip,gta4l_a610.cc))return 9;
    l->route=-3;
    if((t->mem&0x80000001u)!=1)return 6;
    if((t->snoc&0x80000001u)==1){
        a610_check_route(l);
        t->active=t->end=gate_read(5);
        t->active_mem=gate_read(2);
        return (t->end==t->snoc&&t->active_mem==t->mem)?7:8;
    }
    if(!a610_powered(l))return 5;
    return gate_exercise(t,a610_check_route,l);
}
