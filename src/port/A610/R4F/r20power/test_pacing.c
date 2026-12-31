
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
typedef unsigned vm_offset_t;
enum {GTA_MAPPED,GTA_READY,GTA_BLOCKED,GTA_LIVE,CBCR_OFF=1};
static struct { unsigned base; } gcc;
static unsigned gta_ctl=2000,gta_phase,tm,boundary,calls,commits,late,initial;
static unsigned rd(unsigned r){
 if(r==1000+0xac)return initial+(tm>=boundary);
 if(r==1000)return 1;
 if(r==gta_ctl+0x30)return tm<late;
 return 0;
}
static void sleep_us(unsigned us){tm+=us;calls++;}
static bool gta_commit(unsigned mode){commits++;return true;}
static bool gta_display_clocks(void){return true;}
static bool
gta_submit(vm_offset_t intf)
{
	if (gta_phase == GTA_MAPPED) {
		if (!gta_display_clocks()) {
			gta_phase = GTA_BLOCKED;
			return false;
		}
		gta_phase = GTA_READY;
	}
	if (gta_phase != GTA_READY && gta_phase != GTA_LIVE) {
		return false;
	}
    if (gta_phase == GTA_LIVE && rd(gta_ctl + 0x18)) {
        /* Another commit may still be completing. Do not write or reset it. */
        for (unsigned n=0;n<170 && rd(gta_ctl+0x18);n++) sleep_us(100);
        if (rd(gta_ctl+0x18)) return false;
    }
    if (rd(gta_ctl + 0x18) || (rd(gcc.base + 0x17020) & CBCR_OFF) ||
	    (rd(gcc.base + 0x17064) & CBCR_OFF)) {
		gta_phase = GTA_BLOCKED;
		return false;
	}
	bool full = gta_phase != GTA_LIVE;
    uint32_t last = rd(intf+0xac);
    if (!gta_commit(full ? 0 : 1)) {
		gta_phase = GTA_BLOCKED;
		return false;
	}
    if(full)last=rd(intf + 0xac);
	for (unsigned elapsed=0;elapsed<38000;) {
		uint32_t delta = rd(intf + 0xac) - last;
		if (delta && delta < 0x80000000u && !(rd(gta_ctl+0x30) & 1) &&
		    !rd(gta_ctl+0x18) && rd(intf) == 1) {
			gta_phase = GTA_LIVE;
			return true;
		}
        /* Keep initial handoff unchanged. During live scan, avoid
         * waking the submitting thread every 100us for a whole refresh.
         * A frame change with pending control bits still needs fine polling. */
        unsigned wait = (full || delta || elapsed<200 || elapsed>=37500) ? 100 : 500;
        if (wait>38000-elapsed) wait=38000-elapsed;
        sleep_us(wait);
        elapsed+=wait;
	}
	gta_phase = GTA_BLOCKED;
	return false;
}


int main(void){
 unsigned before=0,after=0;
 for(int full=0;full<2;full++)for(int wrap=0;wrap<2;wrap++)for(unsigned b=1;b<=37750;b++){
   initial=wrap?UINT32_MAX:0;tm=calls=commits=0;boundary=b;late=b+150;gta_phase=full?GTA_READY:GTA_LIVE;
   assert(gta_submit(1000)&&tm>=late&&tm-late<500&&commits==1);
   if(full)assert(tm-late<100);
   if(!full&&b>=14000&&b<=17000){before+=(late+99)/100;after+=calls;}
 }
 tm=calls=0;boundary=45000;gta_phase=GTA_LIVE;
 assert(!gta_submit(1000)&&tm==38000&&gta_phase==GTA_BLOCKED);
 printf("PASS 151000 cases, 14-17ms simulated waits %u to %u, timeout %u us\n",before,after,tm);
}
