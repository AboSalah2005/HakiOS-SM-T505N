/* NT36523: caller passes event bytes after SPI command and dummy bytes.
 * Include after the HakiOS input API. Call from a single serialized worker.
 * Width/height are controller limits, before any panel rotation. */
#include <stdint.h>
/* Active 924x2000 centered in 1200x2000. Clamp side margins to nearest edge. */
static void nt_post(unsigned type,unsigned finger,unsigned x,unsigned y){
    unsigned vx=x<=138?0:x>=1061?923:x-138;
    hakios_touch_post(type,finger,(vx*65535+461)/923,(y*65535+999)/1999);
}
struct nt_frame { uint16_t mask, x[10], y[10]; };
static int nt_events(struct nt_frame *old, const uint8_t *p, unsigned len,
                     unsigned width, unsigned height)
{
    if (!p || !old || len != 65 || !width || !height || width > 4096 || height > 4096)
        return -1;
    unsigned sum = 0, recovery = 1, handshake = 1;
    for (unsigned i = 0; i < 65; i++) {
        sum += p[i];
        if (i < 6) {
            recovery &= p[i] == 0xfd || p[i] == 0xfe;
            handshake &= p[i] == 0x77;
        }
    }
    if (recovery || handshake) return -2;
    if (sum & 255) return -3;
    struct nt_frame next = {0};
    for (unsigned i = 0; i < 60; i += 6) {
        unsigned id = p[i] >> 3, state = p[i] & 7;
        if (!id || id > 10 || (state != 1 && state != 2)) continue;
        --id;
        unsigned x = (p[i+1] << 4) | (p[i+3] >> 4);
        unsigned y = (p[i+2] << 4) | (p[i+3] & 15);
        if ((next.mask & (1u << id)) || x > width || y > height) return -4;
        next.mask |= 1u << id;
        next.x[id] = x == width ? width - 1 : x;
        next.y[id] = y == height ? height - 1 : y;
    }
    for (unsigned i = 0; i < 10; i++)
        if ((old->mask & ~next.mask) & (1u << i))
            nt_post(HAKIOS_TOUCH_UP, i, old->x[i], old->y[i]);
    for (unsigned i = 0; i < 10; i++) {
        if (!(next.mask & (1u << i))) continue;
        if (!(old->mask & (1u << i)))
            nt_post(HAKIOS_TOUCH_DOWN, i, next.x[i], next.y[i]);
        else if (old->x[i] != next.x[i] || old->y[i] != next.y[i])
            nt_post(HAKIOS_TOUCH_MOVE, i, next.x[i], next.y[i]);
    }
    *old = next;
    return 0;
}
