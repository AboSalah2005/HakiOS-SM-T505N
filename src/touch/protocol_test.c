#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
enum {HAKIOS_TOUCH_DOWN,HAKIOS_TOUCH_MOVE,HAKIOS_TOUCH_UP};
static unsigned events;
static void hakios_touch_post(unsigned type,unsigned id,unsigned x,unsigned y){
 assert(type<3 && id<10 && x<=65535 && y<=65535);events++;
}
static bool nt_xfer(unsigned n);
static void nt_wait(unsigned ms){assert(ms<=10);}
#include "nt_protocol.h"
#define hakios_tl printf
#include "nt_stream.h"
static uint8_t chip[0x40000];
static unsigned page,fail,ops,writes;
static bool start_ok=true, hold_init, boot_seen;
static unsigned reset_reads;
static bool image_valid(void){
 return !memcmp(chip,ntfw+512,0x20000) &&
        !memcmp(chip+0x20000,ntfw+0x22000,0xb688) &&
        !memcmp(chip+0x2b688,ntfw,512) && !memcmp(chip+0x3f100,ntfw+24,8);
}
static bool nt_xfer(unsigned n){
 if(++ops==fail)return false;
 if(tx[0]==255 && n==3){page=(tx[1]<<15)|(tx[2]<<7);return true;}
 unsigned a=page+(tx[0]&127);
 assert(a+n<=sizeof(chip));
 if(tx[0]&128){
   memcpy(chip+a,tx+1,n-1);
   if(a<0x2fe00){assert(chip[0x3f7e8]==0x69);writes+=n-1;}
   if(a==0x3f10d && start_ok && image_valid()){
     assert(chip[0x3f30e]==128 && chip[0x2fe50]==0xae);
     boot_seen=true; chip[0x2fe60]=0xa0;
   }
 }else {
   if(a==0x2fe60 && boot_seen && ++reset_reads>=3 && !hold_init)chip[a]=0xa1;
   memcpy(rx+2,chip+a,n-2);
 }
 return true;
}
static void init(void){
 memset(chip,0,sizeof(chip));ops=writes=reset_reads=0;boot_seen=false;
 chip[0x3f007]=0x23;chip[0x3f008]=0x65;chip[0x3f009]=3;
}
int main(void){
 init();assert(nt_boot()==0);
 assert(!memcmp(chip,ntfw+512,0x20000));
 assert(!memcmp(chip+0x20000,ntfw+0x22000,0xb688));
 assert(writes==0x2b888 && image_valid());
 assert(!memcmp(chip+0x3f100,ntfw+24,8));
 assert(chip[0x3f30e]==128 && chip[0x2fe50]==0xae);
 unsigned transfers=ops;
 struct nt_frame f={0};
 chip[0x2fe00]=9;chip[0x2fe40]=247;
 assert(!nt_frame_read(&f)&&events==1);
 chip[0x2fe00]=chip[0x2fe40]=0;
 assert(!nt_frame_read(&f)&&events==2);
 struct nt_stream stream={0};
 chip[0x2fe40]=1;
 for(unsigned i=0;i<5000;i++){
   int rc=nt_frame_read(&f);assert(rc==-3 && nt_next(&stream,&f,rc)>0);
 }
 assert(!stream.contact && events==2);
 chip[0x2fe00]=9;chip[0x2fe40]=247;
 assert(nt_next(&stream,&f,nt_frame_read(&f))==12 && stream.contact && events==3);
 for(unsigned i=0;i<9;i++)assert(nt_next(&stream,&f,-3)>0);
 assert(!f.mask && events==4);
 assert(nt_next(&stream,&f,nt_frame_read(&f))==12 && events==5);
 chip[0x2fe00]=chip[0x2fe40]=0;
 assert(nt_next(&stream,&f,nt_frame_read(&f))==24 && events==6);
 for(unsigned i=1;i<=8;i++)assert((nt_next(&stream,&f,-5)==0)==(i==8));
 puts("PASS 5000 bad polls, first contact, stale release, recovery, SPI cutoff");
 init();chip[0x3f007]=0;assert(nt_boot()!=0 && !writes);
 init();chip[0x2fe60]=0xa1;assert(nt_boot()==0 && !writes);
 init();chip[0x3f7f1]=1; assert(nt_boot()==17 && !chip[0x3f10d]);
 init();start_ok=false;assert(nt_boot()==19);start_ok=true;
 init();hold_init=true;assert(nt_boot()==9);hold_init=false;
 for(fail=5;fail<=transfers-6;fail++){init();assert(nt_boot()!=0);}
 printf("PASS image, ID, handshake, touch, release, %u fault positions\n",transfers-10);
}
