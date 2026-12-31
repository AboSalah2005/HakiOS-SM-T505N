#include "input.h"
/* SM-T505N only. Direct read slots from this image's PmicDxe, no This parameter.
 * Do not call QcomChargerApp's offline policy, or set PMIC limits here. */
static void print(const char *fmt, ...);
static void flush_log(void);
static void put_char(char c);
typedef struct { int32_t unused, ma, mv, temp; } gta_sample;
typedef struct {
    uint64_t rev;
    void *reserved;
    efi_status (EFIAPI *read)(uint32_t, gta_sample *);
} gta_qg;
typedef struct {
    uint64_t rev;
    void *reserved[4];
    efi_status (EFIAPI *port)(uint32_t, uint32_t *);
    void *reserved2[17];
    efi_status (EFIAPI *state)(uint32_t, uint8_t *);
} gta_smb;
_Static_assert(__builtin_offsetof(gta_smb,state)==0xb8,"SMB ABI");
_Static_assert(__builtin_offsetof(gta_qg,read)==0x10 && sizeof(gta_sample)==16,"QG ABI");
_Static_assert(__builtin_offsetof(gta_smb,port)==0x28,"SMB APSD ABI");
static gta_qg *gauge;
static gta_smb *smb;
static efi_guid qg_id={0xdfd415df,0xb41d,0x49d0,{0xa8,0xf4,0x1e,0xf8,0x4e,0x0c,0x38,0xce}};
static efi_guid smb_id={0xae6ae96e,0x483f,0x42ae,{0x9c,0xc1,0x9f,0xac,0x1b,0x58,0x47,0x28}};
/* Only the read-only embedded gta4l boot opts into these rules.
 * Firmware config values are used as conservative bounds, never written to hardware. */
/* Cold GPU tests may start above this voltage. Keep the independent XNU
 * start/exit guards unchanged and require a fresh primary-gauge sample. */
enum { GTA_START_MV=3500, GTA_EXIT_MV=3200, GTA_GPU_LEASE_MV=3600,
       GTA_DCP=3, GTA_UNKNOWN=255 };
static int gta_embedded, gta_exit_requested, gta_low_samples;
static uint32_t gta_source=GTA_UNKNOWN;
static void locate_power(void)
{
    if (BS->locate_protocol(&qg_id,NULL,(void**)&gauge)!=0 || !gauge ||
        gauge->rev!=0x10016 || !gauge->read) gauge=NULL;
    if (BS->locate_protocol(&smb_id,NULL,(void**)&smb)!=0 || !smb ||
        smb->rev!=0x10011 || !smb->state) smb=NULL;
}
static int primary_sample(gta_sample *s)
{
    memset(s,0,sizeof(*s));
    return gauge && gauge->read(1,s)==0 && s->mv>=2500 && s->mv<=5000 &&
        s->ma>=-10000 && s->ma<=10000 && s->temp>=-40 && s->temp<=100;
}
/* Before usb_start: the device protocol signals USB init and takes DP/DM.
 * Only an unambiguous dedicated charger gets a no-data session. */
static int gta_preflight(void)
{
    gta_sample s;
    uint32_t source=GTA_UNKNOWN;
    gta_embedded=1;
    unsigned ok=0;
    for (unsigned attempt=0; attempt<3; attempt++) {
        if (attempt) BS->stall(200000);
        locate_power();
        if (primary_sample(&s)) { ok=1;break; }
    }
    if (!ok) return 0;
    if (s.mv<GTA_START_MV) return 0;
    if (smb && smb->port && !smb->port(1,&source) && source<=6)
        gta_source=source;
    else gta_source=GTA_UNKNOWN;
    return 1;
}
static void gta_guard(int valid,int idx,int mv)
{
    if (!gta_embedded || !running_live || gta_exit_requested) return;
    if (!valid || idx!=1 || mv>=GTA_EXIT_MV) { gta_low_samples=0; return; }
    if (++gta_low_samples==2) {
        gta_exit_requested=1;
        /* The same cooperative stop as oem stop. Do not reset during UFS I/O. */
        ((struct kernel_live *)(uintptr_t)running_live)->stop=1;
        print("gta-power: low voltage %d mV, requesting XNU return\n",(uint64_t)mv);
    }
}
/* With this QG, positive current drains the cell. Never override SMB policy.
 * 3 five-second samples to dim, 6 to yield the optional OSM boost.
 * Release only after sustained measured inflow and recovered voltage. */
struct budget { unsigned losses,gains,level; };
static struct budget budget;
static unsigned step_budget(struct budget *b,int valid,int mv,int ma,int active){
    if(!valid){b->losses=b->gains=0;return b->level;}
    if(ma>=50 || (mv<3750 && (active!=1 || ma>-100))){
        b->gains=0;
        if(b->losses<6)b->losses++;
        if(b->losses>=3 && !b->level)b->level=1;
        if(b->losses>=6 && mv<3650)b->level=2;
    }else if(active==1 && ma<=-100 && mv>=3650){
        b->losses=0;
        if(b->gains<6)b->gains++;
        if(b->gains>=6)b->level=0;
    }else{b->losses=b->gains=0;}
    return b->level;
}
static void charger_poll(void)
{
    if (!charger_enabled) return;
    gta_sample s;
    uint8_t state=255;
    int valid=0, idx=-1;
    /* PMI632 is the companion PMIC. Both drivers check missing indices. */
    for (int i=1; i>=0; --i) {
        memset(&s,0,sizeof(s));
        if (gauge && gauge->read(i,&s)==0 && s.mv>=2500 && s.mv<=5000 &&
            s.ma>=-10000 && s.ma<=10000 && s.temp>=-40 && s.temp<=100) {
            valid=1; idx=i; break;
        }
    }
    /* Match the gauge PMIC. Never borrow the other PMIC's active flag. */
    uint32_t source=GTA_UNKNOWN;
    if(smb && smb->port && (smb->port(1,&source)!=0 || source>6)) source=GTA_UNKNOWN;
    if (smb) {
        uint8_t active=255;
        if (smb->state(1,&active)==0 && active<=1) state=active;
    }
    static unsigned prev_source=256,prev_state=256,prev_valid=256;
    unsigned trusted=valid && idx==1;
    unsigned changed=source!=prev_source || state!=prev_state || trusted!=prev_valid;
    if(changed) {
        print("gta-input poll=%d apsd=%d active=%d primary=%d\n",(uint64_t)charger_shared.polls+1,(uint64_t)source,(uint64_t)state,(uint64_t)trusted);
        prev_source=source;prev_state=state;prev_valid=trusted;
    }
    gta_guard(valid,idx,valid?s.mv:0);
    /* QG does not populate SOC. Keep it unknown, even if VBUS is present. */
    static struct input_history hist;
    uint64_t ticks,hz;
    __asm__ volatile("mrs %0,cntfrq_el0":"=r"(hz));
    __asm__ volatile("mrs %0,cntvct_el0":"=r"(ticks));
    uint64_t ms=hz?(ticks/hz)*1000+((ticks%hz)*1000)/hz:0;
    if(!hist.last || ms<=hist.last || ms-hist.last>11000 || hist.source!=source || state>1)
        budget.gains=budget.losses=0;
    unsigned flow=cell_flow(trusted,s.ma);
    uint64_t span=observe(&hist,ms,source,state,flow);
    if(span)print("gta-input confirmed off first-on-to-first-off-ms=%d apsd=%d flow=%d\n",span,(uint64_t)source,(uint64_t)flow);
    unsigned prior=budget.level;
    unsigned level=step_budget(&budget,valid && idx==1,s.mv,s.ma,state);
    charger_shared.sequence++;
    __atomic_thread_fence(__ATOMIC_RELEASE);
    if (!trusted) charger_shared.failures++;
    charger_shared.flags=valid && idx==1 ? (2u|8u) : 0;
    charger_shared.voltage_mv=valid && idx==1?s.mv:-1;
    charger_shared.current_ma=valid && idx==1?s.ma:0;
    charger_shared.temperature_c=valid && idx==1?s.temp:-273;
    charger_shared.soc_percent=-1;
    charger_shared.reserved=0x47544100u|level;
    charger_shared.polls++;
    __atomic_thread_fence(__ATOMIC_RELEASE);
    charger_shared.sequence++;
#if defined(__aarch64__)
    _Static_assert(sizeof(charger_shared)==56 && __builtin_offsetof(struct loader_battery,reserved)==52,"battery ABI");
    clean_dcache((uint64_t)(uintptr_t)&charger_shared,(uint64_t)(uintptr_t)&charger_shared+sizeof(charger_shared));
#endif
    if(prior!=level) print("gta-budget level=%d poll=%d\n",(uint64_t)level,(uint64_t)charger_shared.polls);
    
    if (changed || charger_shared.polls<=3 || charger_shared.polls%6==0)
        print("gta-power n=%d pmic=%d valid=%d mv=%d signed_ma=%s%d temp=%s%d smb_active=%d\n",
          (uint64_t)charger_shared.polls,(uint64_t)(valid?idx:255),(uint64_t)valid,
          (uint64_t)(valid?s.mv:0),valid && s.ma<0?"-":"",
          (uint64_t)(valid?(s.ma<0?-s.ma:s.ma):0),valid && s.temp<0?"-":"",
          (uint64_t)(valid?(s.temp<0?-s.temp:s.temp):0),(uint64_t)state);
}
static void charger_start(void)
{
    if (!PLAT || !str_eq(PLAT->name,"gta4l")) return;
    locate_power();
    charger_enabled=(gauge || smb);
    print("gta-power qg=%d smb=%d soc=unknown\n",(uint64_t)!!gauge,(uint64_t)!!smb);
    charger_poll();
}
