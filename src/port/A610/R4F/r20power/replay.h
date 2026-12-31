/* Validate complete, balanced GPU leases before reusing the MM channel
 * on a later RAM boot. Never treat this as a fresh CX snapshot. */
static bool gpu_replay_at(struct gta_ring tx,struct gta_ring rx,unsigned n,unsigned start,unsigned *used){
 *used=0;
 if(!n||gta_word(tx,32)!=GPU_RWCX)return true;
 uint32_t keys[2]={0},vals[2]={0};
 unsigned depth=0;
 bool restoring=false;
 for(unsigned i=0;i<n&&i<4;i++){
  uint32_t key=gta_word(tx,44),v=gta_word(tx,52);
  uint32_t want[]={0x10009,0,40,0,0x716572,32,21+start+i,0,GPU_RWCX,0,12,key,4,v};
  for(unsigned j=0;j<14;j++)if(gta_word(tx,4*j)!=want[j])return false;
  if(!gta_ack(rx,21+start+i))return false;
  if(!restoring&&((key==GPU_SWEN&&v==1)||(key==GPU_VLVL&&v==64))){
   if(depth>=2||(depth&&(keys[0]!=GPU_SWEN||key!=GPU_VLVL)))return false;
   keys[depth]=key;vals[depth++]=v;
  }else{
   restoring=true;
   if(!depth||keys[depth-1]!=key||v>=vals[depth-1])return false;
   if(!--depth){*used=i+1;return true;}
  }
  tx.at=(tx.at+56)%tx.len;rx.at+=40;
 }
 return false;
}
