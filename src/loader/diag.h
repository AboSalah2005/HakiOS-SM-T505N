#pragma once
/* Preserve the first fault in private loader memory. Do no console I/O
 * during acquisition, validation, or reverse release. */
static struct {const char *why; uint64_t a,b;} lease_fault;
static inline void record_fault(const char *why,uint64_t a,uint64_t b){
 if(!lease_fault.why){lease_fault.why=why;lease_fault.a=a;lease_fault.b=b;}
}
#define LEASE_FAIL(reason,a,b) record_fault((reason),(uint64_t)(a),(uint64_t)(b))
static void report_fault(void){
 if(lease_fault.why)
  print("r24 reject=%s a=%x b=%x\n",lease_fault.why,lease_fault.a,lease_fault.b);
}
