/* Integer-only binary16 operations for the RenderBox inner loops. */
typedef unsigned __int128 U128;
typedef __int128 I128;
enum uiop { ADD, MUL, DIV, FMAH };
static uint64_t units(uint16_t h){
    unsigned e=(h>>10)&31;
    return e ? (uint64_t)(1024+(h&1023))<<(e-1) : h&1023;
}
static uint16_t rounded_h(unsigned sign,U128 n,int scale,uint32_t *f){
    if(!n)return sign;
    uint64_t hi=n>>64;
    int top=hi?127-__builtin_clzll(hi):63-__builtin_clzll((uint64_t)n);
    int e=top-scale, shift=e< -14?scale-24:top-10;
    U128 q;
    if(shift>0){
        U128 mid=(U128)1<<(shift-1), rem=n&((mid<<1)-1);
        q=n>>shift;
        if(rem)*f|=e< -14?24:16;
        q+=rem>mid||(rem==mid&&(q&1));
    }else q=n<<(-shift);
    unsigned val=(e< -14?0:(e+14)*1024)+(unsigned)q;
    if(val>=0x7c00){*f|=20;val=0x7c00;}
    return sign|val;
}
static uint16_t bad_h(uint32_t*f){*f|=1;return 0x7e00;}
static uint16_t quiet_h(uint16_t a,uint32_t*f){
    if(!(a&512))*f|=1;
    return a|512;
}
static uint16_t baseline_lane(enum uiop op,uint16_t a,uint16_t b,uint16_t c,uint32_t*f){
    unsigned x=a&32767,y=b&32767,s=a&32768,t=b&32768;
    bool fused=op==FMAH;
    unsigned z=fused?(c&32767):0;
    bool invalid=(x==31744&&!y)||(y==31744&&!x);
    if(z>31744&&!(c&512))return quiet_h(c,f);
    if(x>31744&&!(a&512))return quiet_h(a,f);
    if(y>31744&&!(b&512))return quiet_h(b,f);
    if(z>31744)return invalid?bad_h(f):c;
    if(x>31744||y>31744){
        
        return x>31744?a:b;
    }
    unsigned sign=s^t;
    if(op==DIV){
        if((!x&&!y)||(x==31744&&y==31744))return bad_h(f);
        if(x==31744)return sign|31744;
        if(!y){*f|=2;return sign|31744;}
        if(!x||y==31744)return sign;
        uint64_t n=units(a),d=units(b);int p=16;
        /* Both nonzero and at most 40 bits. Normalize with one correction. */
        int delta=__builtin_clzll(n)-__builtin_clzll(d);
        if(delta>0)n<<=delta;else d<<=-delta;
        p+=delta;
        if(n<d){n<<=1;p++;}
        n<<=16;
        return rounded_h(sign,(n/d)|((n%d)!=0),p,f);
    }
    if(op==ADD){
        if(x==31744&&y==31744&&sign)return bad_h(f);
        if(x==31744||y==31744)return (x==31744?a:b);
        int64_t l=units(a),r=units(b),v=(s?-l:l)+(t?-r:r);
        return rounded_h(v<0?32768:v?0:s&t,v<0?-v:v,24,f);
    }
    if(invalid)return bad_h(f);
    if(x==31744||y==31744){
        if(z==31744&&((c^sign)&32768))return bad_h(f);
        return (sign)|31744;
    }
    if(z==31744)return c;
    I128 p=(I128)units(a)*units(b);
    if(!fused)return rounded_h(sign,p,48,f);
    I128 add=(I128)units(c)<<24,v=(sign?-p:p)+((c&32768)?-add:add);
    return rounded_h(v<0?32768:v?0:sign&c,v<0?-v:v,48,f);
}
static uint16_t rounded_small(unsigned sign,uint64_t n,int scale,uint32_t *f){
    if(!n)return sign;
    int top=63-__builtin_clzll(n);
    int e=top-scale, shift=e< -14?scale-24:top-10;
    uint64_t q;
    if(shift>0){
        uint64_t mid=(uint64_t)1<<(shift-1), rem=n&((mid<<1)-1);
        q=n>>shift;
        if(rem)*f|=e< -14?24:16;
        q+=rem>mid||(rem==mid&&(q&1));
    }else q=n<<(-shift);
    unsigned val=(e< -14?0:(e+14)*1024)+(unsigned)q;
    if(val>=0x7c00){*f|=20;val=0x7c00;}
    return sign|val;
}

/* Arithmetic on finite binary16 values with the original NaN and flag path. */
static uint16_t lane_h(enum uiop op,uint16_t a,uint16_t b,uint16_t c,uint32_t*f){
    unsigned aa=a&32767,bb=b&32767,cc=c&32767;
    if(aa<0x7c00 && bb<0x7c00){
        if(op==MUL){
            if(!aa || !bb)return (a^b)&0x8000;
            if(aa==0x3c00)return b^(a&0x8000);
            if(bb==0x3c00)return a^(b&0x8000);
        }else if(op==ADD){
            if(!aa)return bb?b:(a&b&0x8000);
            if(!bb)return a;
        }else if(op==FMAH && cc<0x7c00 && (!aa||!bb)){
            return cc?c:((a^b)&c&0x8000);
        }else if(op==DIV && bb==0x3c00)return a^(b&0x8000);
    }
    /* All finite sums fit in 41 bits. Products fit when the combined
     * encoded exponent is <= 43 (at most 22+42 bits, unsigned).
     * Use a signed sum for FMA only when both terms have headroom. */
    if(aa>=0x7c00 || bb>=0x7c00 || op==DIV)
        return baseline_lane(op,a,b,c,f);
    unsigned es=(aa>>10)+(bb>>10);
    if(op==MUL && es<=43)
        return rounded_small((a^b)&32768,units(a)*units(b),48,f);
    if(op==MUL || (op==FMAH && (cc>0x7400 || es>41)))
        return baseline_lane(op,a,b,c,f);
    int64_t x=units(a),y=units(b);
    if(a&32768)x=-x;
    if(b&32768)y=-y;
    int64_t v;
    unsigned zero;
    if(op==ADD){v=x+y;zero=a&b;}
    else {
        v=x*y;zero=a^b;
        if(op==FMAH){
            int64_t z=units(c)<<24;
            v+=(c&32768)?-z:z;
            zero&=c;
        }
    }
    return rounded_small(v<0?32768:v?0:(zero&32768),v<0?-v:v,op==ADD?24:48,f);
}
