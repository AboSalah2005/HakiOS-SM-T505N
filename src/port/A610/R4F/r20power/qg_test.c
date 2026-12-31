#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#define LOADER_BATTERY_MAGIC            0x2154544142574452ULL
#define LOADER_BATTERY_VERSION          1
#define LOADER_BATTERY_VALID            (1u << 0)
#define LOADER_BATTERY_PRESENT          (1u << 1)
#define LOADER_BATTERY_CHARGER_PRESENT  (1u << 2)
#define LOADER_BATTERY_VOLTAGE_VALID    (1u << 3)
#define LOADER_BATTERY_CHARGING         (1u << 4)
#define LOADER_BATTERY_SOC_ESTIMATED    (1u << 5)
#define LOADER_PAGE_SIZE                0x4000UL

struct loader_battery {
	uint64_t magic;
	uint32_t version, size;
	volatile uint32_t sequence;
	uint32_t flags;
	int32_t soc_percent, voltage_mv, current_ma, temperature_c;
	uint32_t charger_action, polls, failures, reserved;
};


#include "qg.h"
int main(void){
 struct loader_battery s={LOADER_BATTERY_MAGIC,1,56,2,10,-1,3708,0,21,0,50,0,0x47544101};
 assert(sizeof(s)==56&&gta_qg_only(&s));
 for(unsigned f=0;f<64;f++){s.flags=f;assert(gta_qg_only(&s)==(f==10));}
 s.flags=10;s.sequence++;assert(!gta_qg_only(&s));s.sequence++;
 s.reserved=0;assert(!gta_qg_only(&s));s.reserved=0x47544100;
 s.current_ma=-224;assert(gta_qg_only(&s));
 s.soc_percent=11;assert(!gta_qg_only(&s));s.soc_percent=-1;
 s.voltage_mv=0;assert(!gta_qg_only(&s));
 puts("PASS QG-only ABI, 64 flag combinations, writer exclusion, invalid voltage, unrelated producers");
}
