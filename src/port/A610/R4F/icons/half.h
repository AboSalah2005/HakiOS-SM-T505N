/* Scalar FMOV Hd,#imm8 only. VFPExpandImm into binary16. */
static inline bool gta_half_imm(uint32_t word, uint64_t dst[2])
{
    if ((word & 0xffe01fe0u) != 0x1ee01000u) return false;
    unsigned imm = (word >> 13) & 255;
    unsigned exponent = ((imm & 64) ? 12u : 16u) | ((imm >> 4) & 3);
    dst[0] = ((imm & 128) << 8) | (exponent << 10) | ((imm & 15) << 6);
    dst[1] = 0;
    return true;
}
/* FCMP Hn, #0. Quiet NaN is unordered, signaling NaN also raises IOC.
 * Decline enabled invalid traps instead of swallowing an exception. */
static inline bool gta_cmp_zero(uint16_t h, uint32_t fpcr, uint32_t *fpsr, uint32_t *flags)
{
    unsigned a = h & 0x7fffu;
    if (a > 0x7c00u) {
        if (!(a & 0x200u)) {
            if (fpcr & (1u<<8)) return false;
            *fpsr |= 1u;
        }
        *flags = 0x30000000u;
    } else if (a == 0 || (a < 1024 && (fpcr & (1u<<19)))) {
        *flags = 0x60000000u;
    } else {
        *flags = (h & 0x8000u) ? 0x80000000u : 0x20000000u;
    }
    return true;
}
