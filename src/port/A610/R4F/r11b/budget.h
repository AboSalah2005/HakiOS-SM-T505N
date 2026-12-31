/* Selected optional background producers only. CPU percent of ONE core.
 * Never match by prefix or p_comm: p_comm truncates at 16 bytes. */
static unsigned gta_budget(const char *name, unsigned enabled, unsigned monitor)
{
    if (enabled != 1 || monitor || !name) return 0;
    if (!strcmp(name,"BackgroundShortcutRunner")) return 50;
    if (!strcmp(name,"modelcatalogd")) return 25;
    if (!strcmp(name,"homed")) return 40;
    if (!strcmp(name,"generativeexperiencesd")) return 25;
    /* Limit discretionary background indexing and proactive work.
     * No change to foreground processes or the shared XPC dispatchers. */
    if (!strcmp(name,"assetsd")) return 50;
    if (!strcmp(name,"biomed")) return 25;
    if (!strcmp(name,"routined")) return 25;
    if (!strcmp(name,"hybridsearchd")) return 25;
    if (!strcmp(name,"proactiveeventtrackerd")) return 25;
    return 0;
}
