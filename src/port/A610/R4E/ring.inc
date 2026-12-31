struct gta_ring { vm_offset_t base; uint32_t len, at; };
static struct gta_ring gta_tx, gta_rx;
static uint32_t gta_msg;
static uint32_t
gta_word(struct gta_ring q, uint32_t off)
{
	return rd(q.base + 8 + (q.at + off) % q.len);
}

static bool
gta_rpm_channels(vm_offset_t base)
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
		struct gta_ring *q = bit == 1 ? &gta_tx : &gta_rx;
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

static bool
gta_cold_or_owned(struct gta_ring tx, struct gta_ring rx)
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
		bool open = false, mm = false;
		for (q.at = 0; q.at+8 <= end; q.at += 8) {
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

/* Validate the firmware transcript first, followed only by balanced
 * request/release pairs made by previous kernels in this loader session.
 * Stop when the original channel opens would have been overwritten. */
static bool
gta_handoff(struct gta_ring tx, struct gta_ring rx)
{
    if (gta_msg) return gta_cold_or_owned(tx,rx);
    if (tx.len != 0x6f8 || rx.len != 0x6f8 || tx.at >= tx.len || rx.at >= rx.len ||
        tx.at < 0x5d8 || (tx.at-0x5d8)%112) return false;
    unsigned n=(tx.at-0x5d8)/56;
    if (rx.at != 0x368+n*40) return false;
    tx.at=0x5d8; rx.at=0x368;
    for(unsigned i=0;i<n;i++){
        uint32_t expected[]={0x10009,0,40,0,0x716572,32,21+i,0,
            0x69786d6d,1,12,0x7a484b,4,(i&1)?0:39786};
        for(unsigned j=0;j<14;j++)
            if(gta_word(tx,j*4)!=expected[j]) return false;
        if(!gta_ack(rx,21+i))return false;
        tx.at+=56;rx.at+=40;
    }
    tx.at=0x5d8;rx.at=0x368;
    if(!gta_cold_or_owned(tx,rx))return false;
    gta_msg+=n;
    return true;
}
