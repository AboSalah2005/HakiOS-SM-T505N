/* Selected optional background producers only. CPU percent of ONE core.
 * Never match by prefix or p_comm: p_comm truncates at 16 bytes. */
static unsigned gta_budget(const char *name, unsigned enabled, unsigned monitor)
{
    if (enabled != 1 || monitor || !name) return 0;
    if (!strcmp(name,"BackgroundShortcutRunner")) return 25;
    if (!strcmp(name,"modelcatalogd")) return 25;
    if (!strcmp(name,"homed")) return 20;
    if (!strcmp(name,"generativeexperiencesd")) return 25;
    /* Limit discretionary background indexing and proactive work.
     * No change to foreground processes or the shared XPC dispatchers. */
    if (!strcmp(name,"assetsd")) return 25;
    if (!strcmp(name,"biomed")) return 25;
    if (!strcmp(name,"routined")) return 25;
    if (!strcmp(name,"hybridsearchd")) return 25;
    if (!strcmp(name,"proactiveeventtrackerd")) return 25;
    /* R13: restrict optional finance and background prediction/sync.
     * Keep the UI, its live wallpaper host, LS and input path unrestricted. */
    /* R19MC RAM experiment: background reminders competed with profile
     * migration in all three runs. Do not restrict profiled or XPC hosts. */
    if (!strcmp(name,"remindd")) return 25;
    /* Optional analysis/index producers only. Keep shared asset,
     * dispatch, accessibility and rendering services unrestricted. */
    if (!strcmp(name,"mediaanalysisd") || !strcmp(name,"photoanalysisd") ||
        !strcmp(name,"osanalyticshelper") || !strcmp(name,"analyticsd")) return 15;
    if (!strcmp(name,"financed")) return 25;
    if (!strcmp(name,"duetexpertd")) return 25;
    if (!strcmp(name,"biomesyncd")) return 25;
    /* Five R30A 10-s intervals: 9154..9728 ms for linkd and top
     * sampled CAS thread. Bound this producer only, not UI/XPC hosts. */
    if (!strcmp(name,"linkd")) return 35;
    return 0;
}
