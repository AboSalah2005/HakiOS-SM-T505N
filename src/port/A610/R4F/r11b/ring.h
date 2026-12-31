struct gta_ring { vm_offset_t base; uint32_t len, at; };
static struct gta_ring gta_tx, gta_rx;
static uint32_t gta_msg;
static uint32_t
gta_word(struct gta_ring q, uint32_t off)
{
	return rd(q.base + 8 + (q.at + off) % q.len);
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

#include "capture.h"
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
    for(unsigned i=0;i<n;i++){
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
    bool captured=gta_capture_votes(gta_tx,gta_rx,overwritten,n);
    hakios_tl("r11: cold CX capture=%u overwritten=%u inherited=%u\n",captured,overwritten,n);
    if(n>=16)hakios_tl("r11b: verified display pairs=%u last=%u\n",n/2,gta_msg+n);
    gta_msg+=n;
    return true;
}
