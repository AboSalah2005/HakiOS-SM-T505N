#include <stdint.h>
#include <assert.h>
#include <stdio.h>
enum {HAKIOS_TOUCH_DOWN,HAKIOS_TOUCH_MOVE,HAKIOS_TOUCH_UP};
static unsigned ox,oy;
static unsigned counts[3];
static void hakios_touch_post(unsigned type,unsigned id,unsigned x,unsigned y){
 assert(type<3 && id<10 && x<=65535 && y<=65535);ox=x;oy=y;counts[type]++;
}
#include "nt_events.h"
static uint8_t p[65];
static struct nt_frame st;
static int send_frame(void){
 p[64]=0;for(int i=0;i<64;i++)p[64]-=p[i];
 return nt_events(&st,p,65,1200,2000);
}
int main(void){
 nt_post(1,0,138,0);assert(!ox&&!oy);
 nt_post(1,0,1061,1999);assert(ox==65535&&oy==65535);
 nt_post(1,0,600,1000);assert(ox>32767&&ox<32810&&oy>32767&&oy<32810);
 for(int i=0;i<10;i++)p[6*i]=((i+1)<<3)|1;
 assert(send_frame()==0 && counts[0]==10 && st.mask==1023);
 for(unsigned x=0;x<=1200;x++)for(unsigned y=0;y<=2000;y++){
  p[0]=10;p[1]=x>>4;p[2]=y>>4;p[3]=(x<<4)|(y&15);
  assert(send_frame()==0 && st.x[0]==(x==1200?1199:x) && st.y[0]==(y==2000?1999:y));
 }
 p[64]^=1;assert(nt_events(&st,p,65,1200,2000)==-3 && st.mask==1023);
 assert(nt_events(&st,p,64,1200,2000)==-1);
 p[6]=p[0];assert(send_frame()==-4 && st.mask==1023);
 for(int i=0;i<6;i++)p[i]=0x77;
 assert(send_frame()==-2 && st.mask==1023);
 for(int i=0;i<64;i++)p[i]=0;
 assert(send_frame()==0 && counts[2]==10 && counts[1]>0 && !st.mask);
 puts("PASS 2403201 positions, 10 contacts, release, corrupt, short, duplicate and handshake");
}
