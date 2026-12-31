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
