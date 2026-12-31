#pragma once
static inline unsigned ui_light(unsigned demand,unsigned thermal,unsigned power_cap){
    unsigned c=thermal<power_cap?thermal:power_cap;
    return demand<c?demand:c;
}
static inline unsigned ui_default(unsigned init,unsigned old,int matched){
    return matched && old==50 && init==50 ? 600 : init;
}
