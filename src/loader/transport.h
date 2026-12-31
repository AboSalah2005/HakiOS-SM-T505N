/* One request at a time. An abort is a request, not proof of DMA completion. */
static int queued, draining;
static uint64_t timeouts, cancels, faults, shorts;
#define PENDING (-2)
static int64_t pump(unsigned ep, uint64_t limit)
{
    uint32_t msg = UsbDeviceEventNoEvent;
    usb_device_event_data d = {0};
    uint64_t size = sizeof(d);
    if (EFI_ERROR(USB->handle_event(&msg, &size, &d))) {
        faults++;
        return PENDING;
    }
    if (msg == UsbDeviceEventDeviceStateChange) {
        usb_connected = d.device_state == UsbDeviceStateConnected;
        if (!usb_connected) {
            queued = draining = 0;
            download_to_ramdisk = download_ramdisk_append = 0;
            return -1;
        }
        return PENDING;
    }
    if (msg != UsbDeviceEventTransferNotification ||
        d.transfer.status == UsbDeviceTransferStatusActive) return PENDING;
    unsigned actual = d.transfer.endpoint_index;
    if (actual != USB_EP_IN && actual != USB_EP_OUT) return PENDING;
    if (d.transfer.data_buffer && d.transfer.data_buffer !=
        (actual == USB_EP_IN ? usb_tx_buf : usb_rx_buf)) return PENDING;
    if (draining) {
        if (actual == (unsigned)draining) draining = 0;
        return PENDING;
    }
    if (actual != ep) return PENDING;
    if (d.transfer.status != UsbDeviceTransferStatusCompleteOK ||
        d.transfer.bytes_completed > limit) {
        faults++;
        return -1;
    }
    return (int64_t)d.transfer.bytes_completed;
}

/* Only data transfers have a deadline. Idle command reception is asynchronous. */
static int64_t bulk(unsigned ep, uint64_t n, void *buf)
{
    if (!usb_connected || draining || queued || n > USB_CHUNK) return -1;
    if (EFI_ERROR(USB->send(ep, n, buf))) { faults++; return -1; }
    uint64_t start = READ_SYSREG(CNTVCT_EL0), freq = READ_SYSREG(CNTFRQ_EL0);
    static uint64_t last;
    for (;;) {
        int64_t got = pump(ep, n);
        if (got != PENDING) {
            if (got >= 0 && ep == USB_EP_IN && (uint64_t)got != n) {
                shorts++;
                return -1;
            }
            return got;
        }
        uint64_t now = READ_SYSREG(CNTVCT_EL0);
        if (now - start >= 3 * freq) {
            timeouts++;
            draining = ep;
            if (USB->abort_xfer && !EFI_ERROR(USB->abort_xfer(ep))) cancels++;
            else faults++;
            return -1;
        }
        if (now - last >= freq) { wdt_pet(); last = now; }
        /* The loader also services XNU disk requests on this core. */
        if (running_live && block_enabled) block_poll();
    }
}

static int64_t next_command(void)
{
    if (!usb_connected || draining) return pump(0xff, 0);
    if (!queued) {
        if (EFI_ERROR(USB->send(USB_EP_OUT, 511, usb_rx_buf))) {
            faults++;
            return pump(0xff, 0);
        }
        queued = 1;
    }
    int64_t n = pump(USB_EP_OUT, 511);
    if (n != PENDING) queued = 0;
    return n;
}

static int64_t usb_tx(const uint8_t *data, uint64_t len)
{
    if (draining || len > USB_CHUNK) return -1;
    if (data != usb_tx_buf) memcpy(usb_tx_buf, data, len);
    return bulk(USB_EP_IN, len, usb_tx_buf);
}
