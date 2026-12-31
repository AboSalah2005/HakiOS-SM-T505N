#include <string.h>
#include <stdio.h>
#include <assert.h>
#include "budget.h"
#define gta_budget previous_budget
#include "../../../r20ui/budget.h"
#undef gta_budget
int main(void){
 const char *names[]={"linkd2","link","Linkd","linkd.helper","Preferences","SpringBoard","backboardd","iconservicesagent","runningboardd","launchd","lsd","homed","modelcatalogd",NULL};
 for(unsigned i=0;i<sizeof names/sizeof *names;i++)
  assert(gta_budget(names[i],1,0)==previous_budget(names[i],1,0));
 assert(!gta_budget("linkd",0,0)&&!gta_budget("linkd",1,1)&&gta_budget("linkd",1,0)==35);
 puts("PASS linkd only, core services unchanged");
}
