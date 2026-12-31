static bool
gta_submit(vm_offset_t intf)
{
	if (gta_phase == GTA_MAPPED) {
		if (!gta_display_clocks()) {
			gta_phase = GTA_BLOCKED;
			return false;
		}
		gta_phase = GTA_READY;
	}
	if (gta_phase != GTA_READY && gta_phase != GTA_LIVE) {
		return false;
	}
    if (gta_phase == GTA_LIVE && rd(gta_ctl + 0x18)) {
        /* Another commit may still be completing. Do not write or reset it. */
        for (unsigned n=0;n<170 && rd(gta_ctl+0x18);n++) sleep_us(100);
        if (rd(gta_ctl+0x18)) return false;
    }
    if (rd(gta_ctl + 0x18) || (rd(gcc.base + 0x17020) & CBCR_OFF) ||
	    (rd(gcc.base + 0x17064) & CBCR_OFF)) {
		gta_phase = GTA_BLOCKED;
		return false;
	}
	bool full = gta_phase != GTA_LIVE;
    uint32_t last = rd(intf+0xac);
    if (!gta_commit(full ? 0 : 1)) {
		gta_phase = GTA_BLOCKED;
		return false;
	}
    if(full)last=rd(intf + 0xac);
	for (unsigned n = 0; n < 380; n++) {
		uint32_t delta = rd(intf + 0xac) - last;
		if (delta && delta < 0x80000000u && !(rd(gta_ctl+0x30) & 1) &&
		    !rd(gta_ctl+0x18) && rd(intf) == 1) {
			gta_phase = GTA_LIVE;
			return true;
		}
		sleep_us(100);
	}
	gta_phase = GTA_BLOCKED;
	return false;
}

