/* HakiOS R24D RAM volume. No writes. All storage requests stay in the
 * extent of the read-back snapshot. The resident sidecar is hidden from md0.
 * Index, data and metadata are immutable after digest verification at mount.
 * A caller may read any byte range. Only verified target pages are returned. */
#include "dims.h"
#define H24_P 16384U
static uint32_t h24_get(const uint8_t *b) {
 uint32_t v;
 memcpy(&v,b,sizeof(v));
 return v;
}
static int h24_attach(const uint8_t *b, size_t len) {
 const uint8_t expected[32]=H24_SHA;
 if(!b || len!=H24_SIDE || !h24_hash(b,len,expected)) return EIO;
 if(h24_get(b)!=0 || h24_get(b+H24_N*36)!=H24_STREAM) return EIO;
 const uint8_t *m=b+H24_INDEX+H24_STREAM;
 uint32_t last=0;
 for(size_t i=0;i<H24_META;i++){
  uint32_t pos=h24_get(m+4100*i);
  if((i && pos<=last) || pos%4096 || pos>=H24_FIRST+(H24_TOTAL-H24_END)) return EIO;
  last=pos;
 }
 return 0;
}
static void h24_meta(const uint8_t *b,uint64_t pos,uint8_t *out,size_t len) {
 const uint8_t *m=b+H24_INDEX+H24_STREAM;
 while(len){
  size_t lo=0,hi=H24_META,skip=pos%4096,n=4096-skip;
  if(n>len)n=len;
  while(lo<hi){
   size_t mid=lo+(hi-lo)/2;
   if(h24_get(m+mid*4100)<pos-skip)lo=mid+1;else hi=mid;
  }
  if(lo<H24_META && h24_get(m+lo*4100)==pos-skip)
   memcpy(out,m+lo*4100+4+skip,n);
  else memset(out,0,n);
  pos+=n;out+=n;len-=n;
 }
}
static int h24_read(const uint8_t *b,void *ctx,uint64_t off,void *buf,size_t len){
 if(!b || off>H24_TOTAL || len>H24_TOTAL-off || (!buf && len))return EINVAL;
 uint8_t *out=buf;
 int err=0;
 size_t buffered=0;
 uint8_t *tmp=NULL;
 struct libdeflate_decompressor *dec=NULL;
 while(len){
  if(off<H24_FIRST || off>=H24_END){
   size_t n=len;
   if(off<H24_FIRST && n>H24_FIRST-off)n=H24_FIRST-off;
   h24_meta(b,off<H24_FIRST?off:off-H24_END+H24_FIRST,out,n);
   out+=n;off+=n;len-=n;
   continue;
  }
  if(!tmp){
   tmp=h24_alloc(2*H24_P);
   if(!tmp){err=ENOMEM;break;}
  }
  uint64_t rel=off-H24_FIRST;
  size_t skip=rel%H24_P,n=H24_P-skip;
  if(n>len)n=len;
  uint8_t *page=(n==H24_P)?out:tmp;
  const uint8_t *ix=b+(rel/H24_P)*36;
  uint32_t left=h24_get(ix),right=h24_get(ix+36);
  if(right<left || right>H24_STREAM){err=EIO;break;}
  if(!buffered){
   size_t fetch=H24_P;
   if(page==out){
    fetch=len<131072?len:131072;
    if(fetch>H24_END-off)fetch=H24_END-off;
    fetch-=fetch%H24_P;
   }
   err=h24_source(ctx,H24_SOURCE+rel-skip,page,fetch);
   if(err)break;
   buffered=fetch;
  }
  buffered-=H24_P;
  if(right!=left){
   if(!dec)dec=libdeflate_alloc_decompressor();
   if(!dec){err=ENOMEM;break;}
   size_t got=0;
   uint8_t *mask=tmp+H24_P;
   if(libdeflate_zlib_decompress(dec,b+H24_INDEX+left,right-left,mask,H24_P,&got)!=0 || got!=H24_P){err=EIO;break;}
   for(unsigned j=0;j<H24_P;j++)page[j]^=mask[j];
  }
  if(!h24_hash(page,H24_P,ix+4)){err=EIO;break;}
  if(page!=out)memcpy(out,page+skip,n);
  out+=n;off+=n;len-=n;
 }
 if(dec)libdeflate_free_decompressor(dec);
 if(tmp)h24_free(tmp,2*H24_P);
 if(err && len)memset(out,0,len);
 return err;
}
