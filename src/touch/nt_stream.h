/* A polling read is not an IRQ. Invalid reports do not imply a dead bus. */
struct nt_stream {unsigned bad, bus; bool contact;};
static void nt_release_all(struct nt_frame *f){
    for(unsigned i=0;i<10;i++)
        if(f->mask&(1u<<i))nt_post(HAKIOS_TOUCH_UP,i,f->x[i],f->y[i]);
    f->mask=0;
}
static unsigned nt_next(struct nt_stream *s,struct nt_frame *f,int status){
    if(status>=0){
        if(s->bad>=8)hakios_tl("nt36523: report stream resumed\n");
        s->bad=s->bus=0;
        if(f->mask&&!s->contact){
            s->contact=true;
            hakios_tl("nt36523: first valid contact\n");
        }
        return f->mask?12:24;
    }
    if(s->bad<9 && ++s->bad==8){
        nt_release_all(f);
        hakios_tl("nt36523: discarding invalid reports (%d), still polling\n",status);
    }
    if(status==-5){
        if(++s->bus>=8){hakios_tl("nt36523: stopped, SPI failure\n");return 0;}
    }else s->bus=0;
    return s->bad>=8?32:24;
}
