#pragma once
// Same nearest-neighbor sample centers as the SM6115 A2D job, 828:924 = 69:77.
// Six groups each consume 138 pixels. No loads from scanout, no SIMD state.
static inline unsigned ui_source_y(unsigned y) {return ((2u*y+1u)*112u)/250u;}
static inline bool ui_repeat(unsigned y,unsigned end) {
 return y+1<end && ui_source_y(y)==ui_source_y(y+1);
}
// A zero entry means unknown. Every valid color is opaque. No read from
// the device framebuffer, hash collision or assumption about surface ID.
static inline bool ui_flat(const uint32_t *src,uint32_t color){
 if((src[137]|0xff000000u)!=color || (src[69]|0xff000000u)!=color)return false;
 const uint64_t pair=color*0x100000001ULL;
 for(unsigned i=0;i<138;i+=2){
  uint64_t v;
  __builtin_memcpy(&v,src+i,8);
  if((v|0xff000000ff000000ULL)!=pair)return false;
 }
 return true;
}
// Device memory at x=138 is 8 modulo 16. Never coalesce copies into
// 128-bit accesses. Arm64 STR Xn only; host tests use memcpy.
static inline void ui_store_pair(uint32_t *p, uint64_t pair) {
#ifdef __aarch64__
 __asm__ volatile("str %x0, [%1]" :: "r"(pair), "r"(p) : "memory");
#else
 __builtin_memcpy(p,&pair,8);
#endif
}
template<bool twice>
static inline unsigned ui_emit(uint32_t *d,uint32_t *d2,const uint32_t *s,uint32_t mask,
 uint32_t *prev=NULL,bool trust=false){
 unsigned skipped=0;
 const uint64_t a=(uint64_t)mask*0x100000001ULL;
 for(unsigned g=0;g<6;g++){
  if(prev && mask==0xff000000u){
   uint32_t color=s[0]|mask;
   if(ui_flat(s,color)){
    const bool one=trust && prev[g]==color;
    const bool two=twice && trust && prev[g+6]==color;
    if(!one || (twice&&!two)){
     const uint64_t solid=color*0x100000001ULL;
     for(unsigned j=0;j<154;j+=2){
      if(!one)ui_store_pair(d+j,solid);
      if(twice&&!two)ui_store_pair(d2+j,solid);
     }
    }
    prev[g]=color;
    if(twice)prev[g+6]=color;
    skipped+=one+two;
    s+=138;d+=154;if(twice)d2+=154;
    continue;
   }
   prev[g]=0;
   if(twice)prev[g+6]=0;
  }
  uint64_t v;
  __builtin_memcpy(&v,s+0,8); v|=a; __builtin_memcpy(d+0,&v,8); if(twice)__builtin_memcpy(d2+0,&v,8);
  __builtin_memcpy(&v,s+2,8); v|=a; __builtin_memcpy(d+2,&v,8); if(twice)__builtin_memcpy(d2+2,&v,8);
  v=(uint64_t)s[4]*0x100000001ULL; v|=a; __builtin_memcpy(d+4,&v,8); if(twice)__builtin_memcpy(d2+4,&v,8);
  __builtin_memcpy(&v,s+5,8); v|=a; __builtin_memcpy(d+6,&v,8); if(twice)__builtin_memcpy(d2+6,&v,8);
  __builtin_memcpy(&v,s+7,8); v|=a; __builtin_memcpy(d+8,&v,8); if(twice)__builtin_memcpy(d2+8,&v,8);
  __builtin_memcpy(&v,s+9,8); v|=a; __builtin_memcpy(d+10,&v,8); if(twice)__builtin_memcpy(d2+10,&v,8);
  __builtin_memcpy(&v,s+11,8); v|=a; __builtin_memcpy(d+12,&v,8); if(twice)__builtin_memcpy(d2+12,&v,8);
  __builtin_memcpy(&v,s+12,8); v|=a; __builtin_memcpy(d+14,&v,8); if(twice)__builtin_memcpy(d2+14,&v,8);
  __builtin_memcpy(&v,s+14,8); v|=a; __builtin_memcpy(d+16,&v,8); if(twice)__builtin_memcpy(d2+16,&v,8);
  __builtin_memcpy(&v,s+16,8); v|=a; __builtin_memcpy(d+18,&v,8); if(twice)__builtin_memcpy(d2+18,&v,8);
  __builtin_memcpy(&v,s+18,8); v|=a; __builtin_memcpy(d+20,&v,8); if(twice)__builtin_memcpy(d2+20,&v,8);
  __builtin_memcpy(&v,s+20,8); v|=a; __builtin_memcpy(d+22,&v,8); if(twice)__builtin_memcpy(d2+22,&v,8);
  __builtin_memcpy(&v,s+21,8); v|=a; __builtin_memcpy(d+24,&v,8); if(twice)__builtin_memcpy(d2+24,&v,8);
  __builtin_memcpy(&v,s+23,8); v|=a; __builtin_memcpy(d+26,&v,8); if(twice)__builtin_memcpy(d2+26,&v,8);
  __builtin_memcpy(&v,s+25,8); v|=a; __builtin_memcpy(d+28,&v,8); if(twice)__builtin_memcpy(d2+28,&v,8);
  __builtin_memcpy(&v,s+27,8); v|=a; __builtin_memcpy(d+30,&v,8); if(twice)__builtin_memcpy(d2+30,&v,8);
  __builtin_memcpy(&v,s+29,8); v|=a; __builtin_memcpy(d+32,&v,8); if(twice)__builtin_memcpy(d2+32,&v,8);
  __builtin_memcpy(&v,s+30,8); v|=a; __builtin_memcpy(d+34,&v,8); if(twice)__builtin_memcpy(d2+34,&v,8);
  __builtin_memcpy(&v,s+32,8); v|=a; __builtin_memcpy(d+36,&v,8); if(twice)__builtin_memcpy(d2+36,&v,8);
  __builtin_memcpy(&v,s+34,8); v|=a; __builtin_memcpy(d+38,&v,8); if(twice)__builtin_memcpy(d2+38,&v,8);
  __builtin_memcpy(&v,s+36,8); v|=a; __builtin_memcpy(d+40,&v,8); if(twice)__builtin_memcpy(d2+40,&v,8);
  v=(uint64_t)s[38]*0x100000001ULL; v|=a; __builtin_memcpy(d+42,&v,8); if(twice)__builtin_memcpy(d2+42,&v,8);
  __builtin_memcpy(&v,s+39,8); v|=a; __builtin_memcpy(d+44,&v,8); if(twice)__builtin_memcpy(d2+44,&v,8);
  __builtin_memcpy(&v,s+41,8); v|=a; __builtin_memcpy(d+46,&v,8); if(twice)__builtin_memcpy(d2+46,&v,8);
  __builtin_memcpy(&v,s+43,8); v|=a; __builtin_memcpy(d+48,&v,8); if(twice)__builtin_memcpy(d2+48,&v,8);
  __builtin_memcpy(&v,s+45,8); v|=a; __builtin_memcpy(d+50,&v,8); if(twice)__builtin_memcpy(d2+50,&v,8);
  v=(uint64_t)s[47]*0x100000001ULL; v|=a; __builtin_memcpy(d+52,&v,8); if(twice)__builtin_memcpy(d2+52,&v,8);
  __builtin_memcpy(&v,s+48,8); v|=a; __builtin_memcpy(d+54,&v,8); if(twice)__builtin_memcpy(d2+54,&v,8);
  __builtin_memcpy(&v,s+50,8); v|=a; __builtin_memcpy(d+56,&v,8); if(twice)__builtin_memcpy(d2+56,&v,8);
  __builtin_memcpy(&v,s+52,8); v|=a; __builtin_memcpy(d+58,&v,8); if(twice)__builtin_memcpy(d2+58,&v,8);
  __builtin_memcpy(&v,s+54,8); v|=a; __builtin_memcpy(d+60,&v,8); if(twice)__builtin_memcpy(d2+60,&v,8);
  v=(uint64_t)s[56]*0x100000001ULL; v|=a; __builtin_memcpy(d+62,&v,8); if(twice)__builtin_memcpy(d2+62,&v,8);
  __builtin_memcpy(&v,s+57,8); v|=a; __builtin_memcpy(d+64,&v,8); if(twice)__builtin_memcpy(d2+64,&v,8);
  __builtin_memcpy(&v,s+59,8); v|=a; __builtin_memcpy(d+66,&v,8); if(twice)__builtin_memcpy(d2+66,&v,8);
  __builtin_memcpy(&v,s+61,8); v|=a; __builtin_memcpy(d+68,&v,8); if(twice)__builtin_memcpy(d2+68,&v,8);
  __builtin_memcpy(&v,s+63,8); v|=a; __builtin_memcpy(d+70,&v,8); if(twice)__builtin_memcpy(d2+70,&v,8);
  __builtin_memcpy(&v,s+64,8); v|=a; __builtin_memcpy(d+72,&v,8); if(twice)__builtin_memcpy(d2+72,&v,8);
  __builtin_memcpy(&v,s+66,8); v|=a; __builtin_memcpy(d+74,&v,8); if(twice)__builtin_memcpy(d2+74,&v,8);
  __builtin_memcpy(&v,s+68,8); v|=a; __builtin_memcpy(d+76,&v,8); if(twice)__builtin_memcpy(d2+76,&v,8);
  __builtin_memcpy(&v,s+70,8); v|=a; __builtin_memcpy(d+78,&v,8); if(twice)__builtin_memcpy(d2+78,&v,8);
  __builtin_memcpy(&v,s+72,8); v|=a; __builtin_memcpy(d+80,&v,8); if(twice)__builtin_memcpy(d2+80,&v,8);
  __builtin_memcpy(&v,s+73,8); v|=a; __builtin_memcpy(d+82,&v,8); if(twice)__builtin_memcpy(d2+82,&v,8);
  __builtin_memcpy(&v,s+75,8); v|=a; __builtin_memcpy(d+84,&v,8); if(twice)__builtin_memcpy(d2+84,&v,8);
  __builtin_memcpy(&v,s+77,8); v|=a; __builtin_memcpy(d+86,&v,8); if(twice)__builtin_memcpy(d2+86,&v,8);
  __builtin_memcpy(&v,s+79,8); v|=a; __builtin_memcpy(d+88,&v,8); if(twice)__builtin_memcpy(d2+88,&v,8);
  v=(uint64_t)s[81]*0x100000001ULL; v|=a; __builtin_memcpy(d+90,&v,8); if(twice)__builtin_memcpy(d2+90,&v,8);
  __builtin_memcpy(&v,s+82,8); v|=a; __builtin_memcpy(d+92,&v,8); if(twice)__builtin_memcpy(d2+92,&v,8);
  __builtin_memcpy(&v,s+84,8); v|=a; __builtin_memcpy(d+94,&v,8); if(twice)__builtin_memcpy(d2+94,&v,8);
  __builtin_memcpy(&v,s+86,8); v|=a; __builtin_memcpy(d+96,&v,8); if(twice)__builtin_memcpy(d2+96,&v,8);
  __builtin_memcpy(&v,s+88,8); v|=a; __builtin_memcpy(d+98,&v,8); if(twice)__builtin_memcpy(d2+98,&v,8);
  v=(uint64_t)s[90]*0x100000001ULL; v|=a; __builtin_memcpy(d+100,&v,8); if(twice)__builtin_memcpy(d2+100,&v,8);
  __builtin_memcpy(&v,s+91,8); v|=a; __builtin_memcpy(d+102,&v,8); if(twice)__builtin_memcpy(d2+102,&v,8);
  __builtin_memcpy(&v,s+93,8); v|=a; __builtin_memcpy(d+104,&v,8); if(twice)__builtin_memcpy(d2+104,&v,8);
  __builtin_memcpy(&v,s+95,8); v|=a; __builtin_memcpy(d+106,&v,8); if(twice)__builtin_memcpy(d2+106,&v,8);
  __builtin_memcpy(&v,s+97,8); v|=a; __builtin_memcpy(d+108,&v,8); if(twice)__builtin_memcpy(d2+108,&v,8);
  v=(uint64_t)s[99]*0x100000001ULL; v|=a; __builtin_memcpy(d+110,&v,8); if(twice)__builtin_memcpy(d2+110,&v,8);
  __builtin_memcpy(&v,s+100,8); v|=a; __builtin_memcpy(d+112,&v,8); if(twice)__builtin_memcpy(d2+112,&v,8);
  __builtin_memcpy(&v,s+102,8); v|=a; __builtin_memcpy(d+114,&v,8); if(twice)__builtin_memcpy(d2+114,&v,8);
  __builtin_memcpy(&v,s+104,8); v|=a; __builtin_memcpy(d+116,&v,8); if(twice)__builtin_memcpy(d2+116,&v,8);
  __builtin_memcpy(&v,s+106,8); v|=a; __builtin_memcpy(d+118,&v,8); if(twice)__builtin_memcpy(d2+118,&v,8);
  __builtin_memcpy(&v,s+107,8); v|=a; __builtin_memcpy(d+120,&v,8); if(twice)__builtin_memcpy(d2+120,&v,8);
  __builtin_memcpy(&v,s+109,8); v|=a; __builtin_memcpy(d+122,&v,8); if(twice)__builtin_memcpy(d2+122,&v,8);
  __builtin_memcpy(&v,s+111,8); v|=a; __builtin_memcpy(d+124,&v,8); if(twice)__builtin_memcpy(d2+124,&v,8);
  __builtin_memcpy(&v,s+113,8); v|=a; __builtin_memcpy(d+126,&v,8); if(twice)__builtin_memcpy(d2+126,&v,8);
  __builtin_memcpy(&v,s+115,8); v|=a; __builtin_memcpy(d+128,&v,8); if(twice)__builtin_memcpy(d2+128,&v,8);
  __builtin_memcpy(&v,s+116,8); v|=a; __builtin_memcpy(d+130,&v,8); if(twice)__builtin_memcpy(d2+130,&v,8);
  __builtin_memcpy(&v,s+118,8); v|=a; __builtin_memcpy(d+132,&v,8); if(twice)__builtin_memcpy(d2+132,&v,8);
  __builtin_memcpy(&v,s+120,8); v|=a; __builtin_memcpy(d+134,&v,8); if(twice)__builtin_memcpy(d2+134,&v,8);
  __builtin_memcpy(&v,s+122,8); v|=a; __builtin_memcpy(d+136,&v,8); if(twice)__builtin_memcpy(d2+136,&v,8);
  __builtin_memcpy(&v,s+124,8); v|=a; __builtin_memcpy(d+138,&v,8); if(twice)__builtin_memcpy(d2+138,&v,8);
  __builtin_memcpy(&v,s+125,8); v|=a; __builtin_memcpy(d+140,&v,8); if(twice)__builtin_memcpy(d2+140,&v,8);
  __builtin_memcpy(&v,s+127,8); v|=a; __builtin_memcpy(d+142,&v,8); if(twice)__builtin_memcpy(d2+142,&v,8);
  __builtin_memcpy(&v,s+129,8); v|=a; __builtin_memcpy(d+144,&v,8); if(twice)__builtin_memcpy(d2+144,&v,8);
  __builtin_memcpy(&v,s+131,8); v|=a; __builtin_memcpy(d+146,&v,8); if(twice)__builtin_memcpy(d2+146,&v,8);
  v=(uint64_t)s[133]*0x100000001ULL; v|=a; __builtin_memcpy(d+148,&v,8); if(twice)__builtin_memcpy(d2+148,&v,8);
  __builtin_memcpy(&v,s+134,8); v|=a; __builtin_memcpy(d+150,&v,8); if(twice)__builtin_memcpy(d2+150,&v,8);
  __builtin_memcpy(&v,s+136,8); v|=a; __builtin_memcpy(d+152,&v,8); if(twice)__builtin_memcpy(d2+152,&v,8);
  s+=138; d+=154; if(twice)d2+=154;
 }
 return skipped;
}
static inline bool ui_geometry(unsigned panelW,unsigned panelH,unsigned pitch,
 int sx,int sy,int sw,int sh,int left,int top,int right,int bottom,int cx0,int cx1,int y0,int y1){
 return panelW==1200&&panelH==2000&&pitch>=4800&&!(pitch&7)&&sx==0&&sy==0&&sw==828&&sh==1792&&
    left==138&&top==0&&right==1062&&bottom==2000&&cx0==138&&cx1==1062&&0<=y0&&y0<y1&&y1<=2000;
}
