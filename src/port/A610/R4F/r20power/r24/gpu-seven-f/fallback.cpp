#include <stdint.h>
#include <stddef.h>
#include "ui_row.h"
// CPU reference from the exact kernel running on the tablet. A full repaint
// has no dependency on previous solid cache entries after a partial transfer.
extern "C" void repaint(uint32_t *panel,const uint32_t *src,unsigned pitch) {
 for(unsigned y=0;y<2000;y++){
  uint32_t *d=panel+1200*y+138;
  const uint32_t *p=src+ui_source_y(y)*pitch;
  if(ui_repeat(y,2000)){
   ui_emit<true>(d,d+1200,p,0xff000000u);++y;
  }else ui_emit<false>(d,NULL,p,0xff000000u);
 }
}
