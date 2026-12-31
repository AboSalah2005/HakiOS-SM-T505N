/* Shared v1 loader_battery; only the aligned reserved word is used at runtime. */
extern void gta_budget_light(uint32_t);
static volatile uint32_t *gta_word;
static uint32_t gta_budget_level;
static void gta_budget_map(void){
    uint64_t pa=0;
    if(!PE_parse_boot_argn("battery_shared_pa",&pa,sizeof(pa)) || !pa || (pa&7) || (pa&16383)>16384-56)return;
    vm_offset_t base=ml_io_map(pa&~16383ULL,16384);
    if(!base)return;
    volatile uint32_t *p=(volatile uint32_t *)(base+(pa&16383));
    if(p[0]==0x42574452 && p[1]==0x21545441 && p[2]==1 && p[3]==56)
        gta_word=&p[13];
}
static void gta_budget_read(void){
    if(!gta_word)return;
    uint32_t w=*gta_word;
    if(w<0x47544100u || w>0x47544102u)return;
    uint32_t level=w&3;
    if(gta_budget_level==level)return;
    gta_budget_level=level;
    gta_budget_light(level==2?115:level==1?165:1000);
    hakios_tl("gta-budget: XNU level=%u\n",level);
}
