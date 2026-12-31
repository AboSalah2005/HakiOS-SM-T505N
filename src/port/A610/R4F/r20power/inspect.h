/* Passive view of unfragmented active-set SM6115 RPM requests.
 * Input starts at a validated GLINK data header. Never authorizes a vote.
 * Unknown resource payloads are advanced by their checked length, not by
 * a fixed 56-byte stride. Only four-byte values are accepted for CX. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
struct cx_fields { unsigned seen; uint32_t limit,enable,level; };
enum packet_status { PKT_OK, PKT_SHORT, PKT_HEADER, PKT_SIZE, PKT_KVP, PKT_ACK };
static inline enum packet_status inspect_packet(const uint32_t *t,size_t words,
 const uint32_t *r,size_t rx_words,uint32_t id,struct cx_fields *out,size_t *used){
 if(!t||!r||!id||!out||!used||words<11||rx_words<10)return PKT_SHORT;
 if(t[0]!=0x10009||t[3]||t[4]!=0x716572||t[6]!=id||t[7]>1)return PKT_HEADER;
 if(r[0]!=0x20009||r[2]!=20||r[3]||r[4]!=0x716572||r[5]!=12||
    r[6]!=0x2367736d||r[7]!=4||r[8]!=id)return PKT_ACK;
 uint32_t bytes=t[10];
 if(!bytes||bytes>0x6f8-44||(bytes&3)||t[2]!=28+bytes||t[5]!=20+bytes)return PKT_SIZE;
 size_t end=11+bytes/4,next=(end+1)&~(size_t)1;
 if(next>words)return PKT_SHORT;
 struct cx_fields f={0};
 for(size_t j=11;j<end;){
  if(end-j<2)return PKT_KVP;
  uint32_t key=t[j],len=t[j+1];j+=2;
  if(!len||len>4*(end-j))return PKT_KVP;
  if(t[7]==0 && (t[8]==0x78637772 || t[8]==0x786d7772) && !t[9]){
   if(len!=4)return PKT_KVP;
   unsigned bit;
   switch(key){
   case 0x78616d: bit=1;f.limit=t[j];break;
   case 0x6e657773: bit=2;f.enable=t[j];if(f.enable>1)return PKT_KVP;break;
   case 0x6c766c76: bit=4;f.level=t[j];if(f.level==UINT32_MAX)return PKT_KVP;break;
   default:return PKT_KVP;
   }
   if(f.seen&bit)return PKT_KVP;
   f.seen|=bit;
  }
  j+=(len+3)/4;
 }
 *out=f;*used=next;return PKT_OK;
}

