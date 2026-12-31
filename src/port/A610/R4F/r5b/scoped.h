/* Under the task lock, preserve per-thread monitoring and any existing
 * process limit or wall-clock deadline. Do not change exception actions. */
int gta_apply_background_budget(task_t, unsigned, unsigned *);
int gta_apply_background_budget(task_t t,unsigned pct,unsigned *applied){
    if(!t||!pct||pct>100||!applied)return EINVAL;
    int rc=0;
    task_lock(t);
    if(t->rusage_cpu_flags & (TASK_RUSECPU_FLAGS_PROC_LIMIT|TASK_RUSECPU_FLAGS_DEADLINE)){
        rc=EBUSY;
    }else{
        rc=task_set_cpuusage(t,(uint8_t)pct,40ull*NSEC_PER_MSEC,0,
            TASK_RUSECPU_FLAGS_PROC_LIMIT,FALSE);
        if(!rc && (!(t->rusage_cpu_flags & TASK_RUSECPU_FLAGS_PROC_LIMIT) ||
            t->rusage_cpu_percentage!=pct || t->rusage_cpu_interval!=40ull*NSEC_PER_MSEC))rc=EIO;
    }
    *applied=t->rusage_cpu_percentage;
    task_unlock(t);
    return rc;
}
