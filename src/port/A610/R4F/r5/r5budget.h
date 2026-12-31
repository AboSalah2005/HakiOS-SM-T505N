#include "../budget/budget.h"
extern void hakios_tl(const char *, ...) __printflike(1, 2);
static void r5_apply(proc_t p,task_t task){
    unsigned goal=gta_budget(p->p_name,1,0);
    if(!goal)return;
    uint32_t policy=0;
    uint8_t pct=0;
    uint64_t interval=0,deadline=0;
    int rc=proc_get_task_ruse_cpu(task,&policy,&pct,&interval,&deadline);
    if(rc || pct || interval || deadline || policy){
        hakios_tl("r5-policy: %s[%d] retained pct=%u policy=%u rc=%d\n",p->p_name,proc_getpid(p),pct,policy,rc);
        return;
    }
    rc=proc_set_task_ruse_cpu(task,TASK_POLICY_RESOURCE_ATTRIBUTE_THROTTLE,(uint8_t)goal,
        40ull*NSEC_PER_MSEC,0,FALSE);
    if(!rc)rc=proc_get_task_ruse_cpu(task,&policy,&pct,&interval,&deadline);
    hakios_tl("r5-policy: %s[%d] target=%u applied=%u ns=%llu mode=%u rc=%d\n",
        p->p_name,proc_getpid(p),goal,pct,interval,policy,rc);
}
