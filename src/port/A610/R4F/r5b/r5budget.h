#include "../budget/budget.h"
extern void hakios_tl(const char *, ...) __printflike(1, 2);
extern int gta_apply_background_budget(task_t,unsigned,unsigned *);
static void r5_apply(proc_t p, task_t t){
    unsigned goal=gta_budget(p->p_name,1,0), applied=0;
    if(!goal)return;
    int rc=gta_apply_background_budget(t,goal,&applied);
    hakios_tl("r5b-policy: %s[%d] target=%u process=%u rc=%d\n",p->p_name,proc_getpid(p),goal,applied,rc);
}
