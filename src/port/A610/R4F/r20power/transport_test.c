
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
typedef uintptr_t vm_offset_t;
struct block {const char *name;unsigned addr,len;vm_offset_t base;};
static uint32_t mem[0x7000/4],ipc[4],sent[12][14],count,bad;
static void need(struct block *b){b->base=(uintptr_t)(b->addr==0x045f0000?mem:ipc);}
#define hakios_barrier() ((void)0)
static void hakios_tl(const char *fmt,...){(void)fmt;}
#define printf(...) ((void)0)
static void sleep_us(int us){(void)us;}
static uint32_t rd(uintptr_t a){return *(uint32_t*)a;}
static void wr(uintptr_t a,uint32_t v){
 *(uint32_t*)a=v;
 if(a!=(uintptr_t)&ipc[2])return;
 uint32_t *t=mem+128,*r=mem+576;
 assert(count<12);
 for(int i=0;i<14;i++)sent[count][i]=t[2+((t[0]+4*i)%0x6f8)/4];
 uint32_t ack[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,sent[count][6]+bad,0};
 count++;t[0]=t[1];memcpy(r+2+r[1]/4,ack,40);r[1]+=40;
}
struct gta_ring { vm_offset_t base; uint32_t len, at; };
static struct gta_ring gta_tx, gta_rx;
static uint32_t gta_msg;
static uint32_t
gta_word(struct gta_ring q, uint32_t off)
{
	return rd(q.base + 8 + (q.at + off) % q.len);
}

static bool
gta_rpm_channels(vm_offset_t base, struct gta_ring *tx, struct gta_ring *rx)
{
	vm_offset_t toc = base + 0x6f00;
	if (!base || rd(toc) != 0x67727430) {
		return false;
	}
	uint32_t count = rd(toc+4), seen = 0;
	if (count > 20) {
		return false;
	}
	uint32_t lo = 0, hi = 0;
	for (unsigned i = 0; i < count; i++) {
		vm_offset_t ent = toc + 8 + 12*i;
		uint32_t id = rd(ent), off = rd(ent+4), len = rd(ent+8);
		uint32_t bit = id == 0x61703272 ? 1 : id == 0x72326170 ? 2 : 0;
		if (!bit) {
			continue;
		}
		if ((seen & bit) || (off & 3) || (len & 7) || len < 64 ||
		    off > 0x6ef8 || len > 0x6ef8 - off ||
		    (seen && off < hi && off + 8 + len > lo)) {
			return false;
		}
		lo = off;
		hi = off + 8 + len;
		uint32_t tail = rd(base+off), head = rd(base+off+4);
		printf("sm6115: RPM %s offset=%#x size=%#x tail=%#x head=%#x\n",
		    bit == 1 ? "tx" : "rx", off, len, tail, head);
		if (head >= len || tail >= len || ((tail | head) & 7)) {
			return false;
		}
		if (head != tail) {
			return false;
		}
		struct gta_ring *q = bit == 1 ? tx : rx;
		q->base = base+off;
		q->len = len;
		q->at = head;
		seen |= bit;
	}
	return seen == 3;
}

static bool
gta_ack(struct gta_ring rx, uint32_t msg)
{
	/* Exactly one unfragmented RPM req response with only the msg# KVP.
	 * An error KVP, mismatched sequence or another channel is not ours. */
	return gta_word(rx,0) == 0x20009 && gta_word(rx,8) == 20 &&
	    !gta_word(rx,12) && gta_word(rx,16) == 0x716572 && gta_word(rx,20) == 12 &&
	    gta_word(rx,24) == 0x2367736d && gta_word(rx,28) == 4 && gta_word(rx,32) == msg;
}

#include "intact.h"
#include "vote.h"
#include "replay.h"
static bool
gta_cold_or_owned(struct gta_ring tx, struct gta_ring rx, uint32_t tx_overwritten, unsigned pairs)
{
	if (tx.len != 0x6f8 || rx.len != 0x6f8 || tx.at >= tx.len || rx.at >= rx.len) {
		return false;
	}
	struct gta_ring last = tx;
	last.at = (tx.at + tx.len - 56) % tx.len;
	struct gta_ring response = rx;
	response.at = (rx.at + rx.len - 40) % rx.len;
	uint32_t msg = gta_word(last,24);
	if (gta_word(last,0) != 0x10009 || gta_word(last,8) != 40 ||
	    gta_word(last,12) || gta_word(last,16) != 0x716572 || gta_word(last,20) != 32 ||
	    !msg || !gta_ack(response,msg)) {
		printf("sm6115: incompatible RPM handoff tx=%#x/%u rx=%#x/%u\n",
		    gta_word(last,0), gta_word(last,8), gta_word(response,0), gta_word(response,8));
		return false;
	}
	if (gta_msg) {
		return gta_msg == msg;
	}
	/* Only inherit this known boot handoff. Check both OPENs and
	 * the actual MM clock resource. Do not replace a prior rate. */
	if (tx.at != 0x5d8 || rx.at != 0x368 || msg != 20) {
		return false;
	}
	for (unsigned side = 0; side < 2; side++) {
		struct gta_ring q = side ? rx : tx;
		uint32_t end = q.at, id = (side+1) << 16;
		/* Only a verified, complete history of our own request/release
         * packets may have displaced the initial TX OPEN. RX must still
         * contain its firmware OPEN. Inspect all surviving firmware words
         * for CLOSE and the original clock assignment. */
        /* After wrap the MM assignment can be gone. Only inherit a zero-rate
         * state backed by every acknowledged request from 21 onwards.
         * These messages say nothing about CX, GX or other power votes. */
        bool released = pairs>=8 && pairs<=10 && tx_overwritten==0x5d8+112*pairs-0x6f8;
        bool open = !side && tx_overwritten != 0, mm = !side && released;
		for (q.at = side ? 0 : tx_overwritten; q.at+8 <= end; q.at += 8) {
			uint32_t word = gta_word(q,0);
			if (word == (id|2) && q.at+24 <= end && gta_word(q,8)==0x5f6d7072 &&
			    gta_word(q,12)==0x75716572 && gta_word(q,16)==0x73747365) {
				open = true;
			}
			if (word == (id|3)) {
				open = false;
			}
			if (!side && q.at+56 <= end && word == (id|9) && gta_word(q,16)==0x716572 &&
			    gta_word(q,28)==0 && gta_word(q,32)==0x69786d6d && gta_word(q,36)==1) {
				if (gta_word(q,44)==0x7a484b) {
					return false;
				}
				mm = gta_word(q,44)==0x78616d;
			}
		}
		if (!open || (!side && !mm)) {
			return false;
		}
	}
	gta_msg = msg;
	return true;
}

/* RX is the epoch anchor: reject wrapped RX and histories for which
 * even one firmware request/ack or an XNU transaction is missing.
 * Do not change either queue on validation failure. */
static bool
gta_handoff(struct gta_ring tx, struct gta_ring rx)
{
    if (gta_msg) return gta_cold_or_owned(tx,rx,0,0);
    if (tx.len != 0x6f8 || rx.len != 0x6f8 || tx.at >= tx.len ||
        rx.at >= rx.len || rx.at < 0x368 || (rx.at-0x368)%80) return false;
    unsigned n=(rx.at-0x368)/40;
    unsigned total=0x5d8+56*n;
    if (tx.at != total%tx.len || n*56+56>tx.len) return false;
    unsigned overwritten=total>=tx.len ? total-tx.len : 0;
    if(overwritten && (n<6 || overwritten>0x5d8-56)) return false;
    tx.at=0x5d8; rx.at=0x368;
    unsigned skipped=0;
    for(unsigned i=0;i<n;i++){
        /* One balanced GPU transaction may follow the first MMRT pair.
         * Never skip an unmatched, truncated or reordered message. */
        if(!skipped && (i==0 || i==2 || i==4) && gta_word(tx,32)==GPU_RWCX){
            if(!gpu_replay_at(tx,rx,n-i,i,&skipped)||!skipped)return false;
            tx.at=(tx.at+56*skipped)%tx.len;
            rx.at+=40*skipped;
            i+=skipped-1;
            continue;
        }
        uint32_t expected[]={0x10009,0,40,0,0x716572,32,21+i,0,
            0x69786d6d,1,12,0x7a484b,4,(i&1)?0:39786};
        for(unsigned j=0;j<14;j++)
            if(gta_word(tx,j*4)!=expected[j]) return false;
        if(!gta_ack(rx,21+i))return false;
        tx.at=(tx.at+56)%tx.len;rx.at+=40;
    }
    tx.at=0x5d8;rx.at=0x368;
    if(!gta_cold_or_owned(tx,rx,overwritten,n/2))return false;
    /* Read surviving firmware resource IDs only, before the new MM vote. */
    unsigned seen=0,cx=0;
    for(tx.at=overwritten;tx.at+56<=0x5d8;tx.at+=8){
        if(gta_word(tx,0)!=0x10009 || gta_word(tx,16)!=0x716572 || gta_word(tx,28)!=0)continue;
        seen++;
        if(gta_word(tx,32)==0x78637772 && gta_word(tx,36)==0){
            cx++;
            hakios_tl("r8cx: msg=%u key=%x size=%u val=%x\n",gta_word(tx,24),gta_word(tx,44),gta_word(tx,48),gta_word(tx,52));
        }
    }
    hakios_tl("r8cx: seen=%u cx=%u overwritten=%u\n",seen,cx,overwritten);
    gta_supply.valid=false;
    bool captured=!skipped && gta_capture_votes(gta_tx,gta_rx,overwritten,n);
    hakios_tl("r11: cold CX capture=%u overwritten=%u inherited=%u\n",captured,overwritten,n);
    if(n>=16)hakios_tl("r11b: verified display pairs=%u last=%u\n",n/2,gta_msg+n);
    gta_msg+=n;
    return true;
}
static struct block rpm = { "rpm msg ram", 0x045f0000, 0x7000 };

static struct gpu_transaction gpu_tx;
static bool gpu_in_progress;
static bool
gta_send_active(uint32_t type,uint32_t resource,uint32_t key,uint32_t value)
{
	
	static struct block apcs = { "apcs ipc", 0x0f111000, 0x1000 };
	if(gpu_tx.uncertain)return false;
    bool display=type==0x69786d6d && resource==1 && key==0x7a484b && (!value||value==39786);
    if(!display && (type!=GPU_RWCX||resource||!gpu_in_progress||
       (key!=GPU_SWEN&&key!=GPU_VLVL)||(key==GPU_SWEN?value>1:value>64)))return false;
    if(display && (gpu_in_progress || gpu_tx.held))return false;
    need(&rpm);
	if (!gta_rpm_channels(rpm.base,&gta_tx,&gta_rx) || !gta_handoff(gta_tx,gta_rx)) {
		return false;
	}
	need(&apcs);
	if (!apcs.base || rd(gta_tx.base) != gta_tx.at || rd(gta_rx.base+4) != gta_rx.at ||
	    rd(gta_tx.base+4) != gta_tx.at || rd(gta_rx.base) != gta_rx.at) {
		return false;
	}
	/* qcom_glink_native, smd-rpm and icc-rpm-clocks: active MMAXI 1. */
	uint32_t packet[] = { 0x10009, 0, 40, 0, 0x716572, 32, ++gta_msg, 0,
	    type, resource, 12, key, 4, value };
	for (unsigned i = 0; i < sizeof(packet)/sizeof(packet[0]); i++) {
		wr(gta_tx.base+8+(gta_tx.at+4*i)%gta_tx.len, packet[i]);
	}
	hakios_barrier();
	uint32_t next = (gta_tx.at+sizeof(packet))%gta_tx.len;
	wr(gta_tx.base+4, next);
	hakios_barrier();
	wr(apcs.base+8, 1);
	unsigned n;
	for (n=0; n<500 && rd(gta_rx.base+4)==gta_rx.at; n++) {
		sleep_us(100);
	}
	hakios_barrier();
	uint32_t head = rd(gta_rx.base+4);
	bool ok = head == (gta_rx.at+40)%gta_rx.len && gta_ack(gta_rx,gta_msg) &&
	    rd(gta_tx.base)==next;
	if(display)hakios_tl("sm6115: MMRT %u kHz msg=%u consumed=%u rx=%#x ack=%u\n",
	    value, gta_msg, rd(gta_tx.base)==next, head, ok);
	if(!display){
        gta_supply.valid=false;
        hakios_tl("r20gpu: CX msg=%u key=%x value=%u ack=%u\n",gta_msg,key,value,ok);
    }
    if (ok) {
		hakios_barrier();
        if(display && gta_supply.valid){
            struct cx_exchange x={0};
            for(unsigned j=0;j<14;j++)x.tx[j]=gta_word(gta_tx,j*4);
            for(unsigned j=0;j<10;j++)x.rx[j]=gta_word(gta_rx,j*4);
            wr(gta_rx.base,head);
            hakios_barrier();
            (void)history_display(&gta_supply,(uint64_t)gta_tx.base,&x,true,
                rd(gta_rx.base)==head && rd(gta_rx.base+4)==head &&
                rd(gta_tx.base)==next && rd(gta_tx.base+4)==next);
        }else wr(gta_rx.base,head);
    }else{
        gta_supply.valid=false;
	}
	return ok;
}


static bool gta_rate(uint32_t khz){
 return gta_send_active(0x69786d6d,1,0x7a484b,khz);
}
static bool gta_gpu_send(uint32_t key,uint32_t value){
 return gta_send_active(GPU_RWCX,0,key,value);
}
bool gta4l_gpu_reserve(void);
bool gta4l_gpu_release(void);
bool gta4l_gpu_reserve(void){
 if(gta_msg || gpu_in_progress || gpu_tx.held || gpu_tx.uncertain)return false;
 need(&rpm);
 if(!gta_rpm_channels(rpm.base,&gta_tx,&gta_rx) ||
    !gta_handoff(gta_tx,gta_rx))return false;
 struct cx_fields v=boot_rails.cx;
 bool known=gta_supply.valid && gta_supply.last==gta_msg &&
   gta_supply.epoch==(uint64_t)gta_tx.base && gta_supply.cx.kind==CX_VOTE &&
   rail_complete(v) && gta_supply.cx.vote.enabled==v.enable &&
   gta_supply.cx.vote.level==v.level;
 hakios_tl("r20gpu: active CX known=%u fields=%u enable=%u level=%u\n",known,v.seen,v.enable,v.level);
 if(!known || (gta_msg!=20 && gta_msg!=22 && gta_msg!=24))return false;
 gpu_in_progress=true;
 bool ok=gpu_take(&gpu_tx,v,gta_gpu_send);
 gpu_in_progress=false;
 return ok;
}
bool gta4l_gpu_release(void){
 if(gpu_in_progress || !gpu_tx.held || gpu_tx.uncertain)return false;
 gpu_in_progress=true;
 bool ok=gpu_drop(&gpu_tx,true,gta_gpu_send);
 gpu_in_progress=false;
 return ok;
}

static void setup(bool maxonly){
 memset(mem,0,sizeof(mem));count=bad=gta_msg=0;gpu_tx=(struct gpu_transaction){0};
 uint32_t toc[]={0x67727430,2,0x61703272,0x200,0x6f8,0x72326170,0x900,0x6f8};
 memcpy(mem+0x6f00/4,toc,sizeof(toc));
 uint32_t *t=mem+128,*r=mem+576;
 t[0]=t[1]=0x5d8;r[0]=r[1]=0x368;
 t[2]=0x10002;r[2]=0x20002;
 t[4]=r[4]=0x5f6d7072;t[5]=r[5]=0x75716572;t[6]=r[6]=0x73747365;
 unsigned a=2+(0x5d8-20*56)/4,b=2+(0x368-20*40)/4;
 for(unsigned i=1;i<=20;i++){
  uint32_t q[]={0x10009,0,40,0,0x716572,32,i,0,0x123,0,12,0x78616d,4,UINT32_MAX};
  if(i==1)q[8]=GPU_RWCX;
  if(!maxonly&&(i==2||i==3)){q[8]=GPU_RWCX;q[11]=i==2?GPU_SWEN:GPU_VLVL;q[13]=i==2?0:32;}
  if(i==20){q[8]=0x69786d6d;q[9]=1;}
  uint32_t ack[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,i,0};
  memcpy(t+a,q,56);memcpy(r+b,ack,40);a+=14;b+=10;
 }
}
int main(void){
 setup(true);assert(!gta4l_gpu_reserve()&&!count);
 assert(gta_rate(39786)&&gta_rate(0)&&count==2&&sent[0][6]==21);
 setup(false);assert(gta4l_gpu_reserve()&&count==2&&!gta_rate(39786));
 assert(gta4l_gpu_release()&&count==4&&sent[2][13]==32&&sent[3][13]==0);
 assert(gta_rate(39786)&&gta_rate(0)&&count==6);
 gta_msg=0;assert(gta_rate(39786)&&sent[6][6]==27);
 setup(false);assert(gta_rate(39786)&&gta_rate(0));
 gta_msg=0;assert(gta4l_gpu_reserve()&&count==4&&sent[2][6]==23);
 assert(gta4l_gpu_release()&&count==6);
 assert(gta_rate(39786)&&gta_rate(0)&&count==8);
 gta_msg=0;assert(gta_rate(39786)&&sent[8][6]==29);
 setup(true);assert(gta_rate(39786)&&gta_rate(0));
 gta_msg=0;assert(!gta4l_gpu_reserve()&&count==2);
 assert(gta_rate(39786)&&sent[2][6]==23);
 setup(false);assert(gta_rate(39786)&&gta_rate(0));
 mem[576+2+0x368/4+10+8]++;
 gta_msg=0;assert(!gta4l_gpu_reserve()&&count==2);
 setup(false);assert(gta_rate(39786)&&gta_rate(0)&&gta_rate(39786)&&gta_rate(0));
 gta_msg=0;assert(gta4l_gpu_reserve() && count==6 && sent[4][6]==25);
 assert(gta4l_gpu_release() && count==8);
 assert(gta_rate(39786)&&gta_rate(0));gta_msg=0;
 assert(gta_rate(39786)&&sent[10][6]==31);
 setup(false);bad=1;assert(!gta4l_gpu_reserve()&&count==1&&!gta_rate(39786));
 puts("PASS kernel GLINK transport, max-only fallback, MMRT, CX restore, RAM replay, bad ACK");
}
