/* UI SIGILL fallback. No library calls or half arithmetic inside signal context. */
typedef unsigned __int128 U128;
typedef __int128 I128;
enum uiop {ADD,SUB,MUL,DIV,MINN,MAXN,MINH,ABD,NEGPROD,FMAH,FMSH,
           ABSH,NEGH,EQZ,GTZ,GEZ,LTZ,UINT_H,SINT_H,H_INT,H_UN,RSE,RSS};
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
static uint16_t rs_est(unsigned x,uint32_t*f){
    if(!x){*f|=2;return 0x7c00;}
    if(x==0x7c00)return 0;
    int e=x>>10;unsigned mant=x&1023;
    if(!e){e=1;while(mant<1024){mant<<=1;e--;}}
    mant|=1024;
    unsigned factor=(2*(mant>>3)+1)*((e&1)?1:2);
    unsigned r=256;
    for(unsigned bit=128;bit;bit>>=1){
        unsigned t=2*(r+bit)-1;
        if(factor*t*t<(1u<<28))r+=bit;
    }
    return (((44-e)/2)<<10)|((r-256)<<2);
}
static uint16_t lane_h(enum uiop op,uint16_t a,uint16_t b,uint16_t c,uint32_t*f){
    unsigned x=a&32767,y=b&32767,s=a&32768,t=b&32768;
    if(op==ABSH)return x;
    if(op==NEGH)return a^32768;
    if(op==UINT_H || op==SINT_H){
        int k=op==SINT_H?(int16_t)a:(int)a;
        return rounded_h(k<0?32768:0,k<0?-k:k,0,f);
    }
    if(op==H_INT||op==H_UN){
        bool u=op==H_UN;
        uint64_t z=units(a),q=z>>24,r=z&0xffffff;
        if(u)q+=r>0x800000||(r==0x800000&&(q&1));
        if(x>31744){*f|=1;return 0;}
        unsigned lim=u?(s?0:65535):(s?32768:32767);
        if(q>lim){*f|=1;q=lim;}else if(r)*f|=16;
        return s?-q:q;
    }
    if(op>=EQZ&&op<=LTZ){
        if(x>31744){if(op!=EQZ||!(a&512))*f|=1;return 0;}
        return -(op==EQZ?!x:op==GTZ?(!s&&x):op==GEZ?(!s||!x):(s&&x));
    }
    if(op==RSE){
        if(x>31744)return quiet_h(a,f);
        if(s&&x)return bad_h(f);
        return s|rs_est(x,f);
    }
    if(op==ABD)return lane_h(SUB,a,b,0,f)&32767;
    if(op==NEGPROD)return lane_h(MUL,a,b,0,f)^32768;
    if(op==SUB&&y<=31744){b^=32768;t^=32768;}
    if(op==FMSH||op==RSS){a^=32768;s^=32768;}
    bool fused=op==FMAH||op==FMSH||op==RSS;
    if(op==RSS)c=0x4200;
    unsigned z=fused?(c&32767):0;
    bool invalid=(x==31744&&!y)||(y==31744&&!x);
    if(z>31744&&!(c&512))return quiet_h(c,f);
    if(x>31744&&!(a&512))return quiet_h(a,f);
    if(y>31744&&!(b&512))return quiet_h(b,f);
    if(z>31744)return invalid?bad_h(f):c;
    if(x>31744||y>31744){
        if((op==MINN||op==MAXN)&&(x<=31744||y<=31744))return x>31744?b:a;
        return x>31744?a:b;
    }
    if(op==MINN||op==MAXN||op==MINH){
        int l=s?-(int)x-1:(int)x,r=t?-(int)y-1:(int)y;
        return (op==MAXN?l>r:l<r)?a:b;
    }
    unsigned sign=s^t;
    if(op==DIV){
        if((!x&&!y)||(x==31744&&y==31744))return bad_h(f);
        if(x==31744)return sign|31744;
        if(!y){*f|=2;return sign|31744;}
        if(!x||y==31744)return sign;
        uint64_t n=units(a),d=units(b);int p=16;
        while(n<d){n<<=1;p++;}
        while(n>=d*2){d<<=1;p--;}
        n<<=16;
        return rounded_h(sign,(n/d)|((n%d)!=0),p,f);
    }
    if(op==ADD||op==SUB){
        if(x==31744&&y==31744&&sign)return bad_h(f);
        if(x==31744||y==31744)return (x==31744?a:b);
        int64_t l=units(a),r=units(b),v=(s?-l:l)+(t?-r:r);
        return rounded_h(v<0?32768:v?0:s&t,v<0?-v:v,24,f);
    }
    if(invalid)return op==RSS?0x3e00:bad_h(f);
    if(x==31744||y==31744){
        if(z==31744&&((c^sign)&32768))return bad_h(f);
        return (sign)|31744;
    }
    if(z==31744)return c;
    I128 p=(I128)units(a)*units(b);
    if(!fused)return rounded_h(sign,p,48,f);
    I128 add=(I128)units(c)<<24,v=(sign?-p:p)+((c&32768)?-add:add);
    return rounded_h(v<0?32768:v?0:sign&c,v<0?-v:v,48+(op==RSS),f);
}
#include "ui-decode.h"
