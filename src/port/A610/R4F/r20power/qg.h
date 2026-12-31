/* Exact loader ABI. Voltage without SOC is valid telemetry, not a percent. */
static bool gta_qg_only(const struct loader_battery *s){
 return s->magic==LOADER_BATTERY_MAGIC && s->version==1 &&
   s->size==56 && s->polls && !(s->sequence&1) &&
   s->reserved>=0x47544100u && s->reserved<=0x47544102u &&
   s->flags==(LOADER_BATTERY_PRESENT|LOADER_BATTERY_VOLTAGE_VALID) &&
   s->soc_percent==-1 && s->voltage_mv>=2500 && s->voltage_mv<=5000 &&
   s->temperature_c>=-40 && s->temperature_c<=100 &&
   s->current_ma>=-10000 && s->current_ma<=10000;
}
