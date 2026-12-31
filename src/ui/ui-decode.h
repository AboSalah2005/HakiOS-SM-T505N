/* Decode only binary16 forms seen in 24B119. Snapshot all inputs before writeback. */
static bool ui_step(uint32_t w,uint32_t fpcr,uint32_t*f,U128*v,uint64_t*g){
    if(!sb_fcvt_fpcr_supported(fpcr&~(1u<<24))||(fpcr&7))return false;
    unsigned d=w&31,n=w>>5&31,m=w>>16&31,lanes=1,q=w>>30&1;
    uint32_t u=w&0xfffffc00;
    U128 a=v[n],b=v[m],c=v[d],out=0;
    enum uiop op;
    switch(u){
    case 0x1ee2c000:case 0x1e63c000:
        if(!sb_fcvt_fpcr_supported(fpcr))return false;
        v[d]=u==0x1ee2c000?sb_h_to_d(a,f):sb_d_to_h(a,f);return true;
    case 0x1ee60000:case 0x1ef80000:{
        if(d==29||d==30)return false;
        uint16_t h=a;
        uint32_t r=h;
        if(u==0x1ef80000){
            if((h&32767)>=31744){
                *f|=1;r=(h&1023)?0:(h&32768)?0x80000000:0x7fffffff;
            }else{
                uint64_t k=units(h);
                if(k&0xffffff)*f|=16;
                r=k>>24;if(h&32768)r=-r;
            }
        }
        if(d!=31)g[d]=r;
        return true;
    }
    case 0x1ee70000:case 0x1ee20000:case 0x1ee30000:case 0x9ee30000:{
        if(n==29||n==30)return false;
        uint64_t k=n==31?0:g[n];
        if(u==0x1ee70000){v[d]=(uint16_t)k;return true;}
        if(!(w>>31))k=(uint32_t)k;
        bool neg=u==0x1ee20000&&(k>>31);
        v[d]=rounded_h(neg?32768:0,neg?(uint32_t)-k:k,0,f);return true;
    }
    case 0x1ee0c000:op=ABSH;break;
    case 0x1ee14000:op=NEGH;break;
    case 0x5e30d800:op=ADD;b=a>>16;break;
    case 0x5e79d800:op=SINT_H;break;
    case 0x7e79d800:op=UINT_H;break;
    default:
        switch(w&0xffe0fc00){
        case 0x1ee00800:op=MUL;break;
        case 0x1ee01800:op=DIV;break;
        case 0x1ee02800:op=ADD;break;
        case 0x1ee03800:op=SUB;break;
        case 0x1ee06800:op=MAXN;break;
        case 0x1ee07800:op=MINN;break;
        case 0x1ee08800:op=NEGPROD;break;
        default:
            if((w&0xffe00000)==0x1fc00000){
                op=w&32768?FMSH:FMAH;c=v[w>>10&31];break;
            }
            lanes=q?8:4;
            switch(u&0xbfffffff){
            case 0x2e79d800:op=UINT_H;break;
            case 0x0ef9b800:op=H_INT;break;
            case 0x2e79a800:op=H_UN;break;
            case 0x0ef8d800:op=EQZ;break;
            case 0x0ef8c800:op=GTZ;break;
            case 0x2ef8c800:op=GEZ;break;
            case 0x0ef8e800:op=LTZ;break;
            case 0x2ef9d800:op=RSE;break;
            default:
                switch(w&0xbfe0fc00){
                case 0x2e401c00:op=MUL;break;
                case 0x0e401400:op=ADD;break;
                case 0x0ec01400:op=SUB;break;
                case 0x2ec01400:op=ABD;break;
                case 0x2e403c00:op=DIV;break;
                case 0x0e400c00:op=FMAH;break;
                case 0x0ec00c00:op=FMSH;break;
                case 0x0e400400:op=MAXN;break;
                case 0x0ec00400:op=MINN;break;
                case 0x0ec03400:op=MINH;break;
                case 0x0ec03c00:op=RSS;break;
                default:
                    if((w&0xffc0f400)==0x5f009000){op=MUL;lanes=1;}
                    else switch(w&0xbfc0f400){
                        case 0x0f009000:op=MUL;break;
                        case 0x0f001000:op=FMAH;break;
                        case 0x0f005000:op=FMSH;break;
                        default:return false;
                    }
                    unsigned index=((w>>20)&3)|((w>>9)&4);
                    b=(uint16_t)(v[m&15]>>(index*16))*((~(U128)0)/65535);
                }
            }
        }
    }
    for(unsigned i=0;i<lanes;i++){
        unsigned j=16*i;
        out|=(U128)lane_h(op,a>>j,b>>j,c>>j,f)<<j;
    }
    v[d]=out;return true;
}
