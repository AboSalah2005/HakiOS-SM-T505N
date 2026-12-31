#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include "floor.h"
int main(void){
 unsigned r[]={300000,0,1056000,1420800,1536000,2016000};
 for(unsigned i=0;i<6;i++)for(unsigned c=0;c<=2100000;c+=1000)
 for(int a=0;a<2;a++)for(unsigned h=0;h<15;h++)for(int p=0;p<2;p++){
 unsigned x=interactive_floor(i,0,6,r,c,p?43:84,a,10,h,5);
 assert(x==i||(a&&p&&h>5&&h<=10&&r[i]&&r[x]>r[i]&&r[x]<=c&&r[x]<=1536000));
 }
 assert(interactive_floor(2,0,6,r,1800000,43,true,10,9,5)==4);
}
