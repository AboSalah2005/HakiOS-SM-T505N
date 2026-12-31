static inline int row_entry(unsigned long long pc, unsigned slide, unsigned word){
    return (pc == 0x184598c88ULL + slide && word == 0x1efa2320u) ||
           (pc == 0x184598f2cULL + slide && word == 0x1ee720a0u);
}
