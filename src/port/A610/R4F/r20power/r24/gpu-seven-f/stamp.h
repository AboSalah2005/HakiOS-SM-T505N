#pragma once
/* A single serialized frame, no wrap or vote transition during submission.
 * The opening transaction history is immutable while producer and consumer
 * stay at the validated offsets. Re-read the complete transcript at frame
 * boundaries, and the live transaction and its ACK on each hardware gate. */
static inline int same_head(const volatile uint32_t *b,struct rpm_mark a){
 if(!b||a.last_ack<20||a.last_ack>21)return 0;
 const volatile uint32_t *t=b+0x200/4,*r=b+0x900/4;
 unsigned n=a.last_ack-20;
 if(a.tx!=0x5d8+56*n||a.rx!=0x368+40*n||
    t[0]!=a.tx||t[1]!=a.tx||r[0]!=a.rx||r[1]!=a.rx)return 0;
 const volatile uint32_t *p=t+2+a.tx/4-14;
 if(p[0]!=0x10009||p[2]!=40||p[3]||p[4]!=0x716572||p[5]!=32||p[6]!=a.last_ack)return 0;
 if(n&&(p[1]||p[7]||p[8]!=0x69786d6d||p[9]!=1||p[10]!=12||
        p[11]!=0x7a484b||p[12]!=4||p[13]!=39786))return 0;
 if(!mark_ack(r+2+a.rx/4-10,a.last_ack))return 0;
 __atomic_thread_fence(__ATOMIC_SEQ_CST);
 return t[0]==a.tx&&t[1]==a.tx&&r[0]==a.rx&&r[1]==a.rx&&b[0x6f00/4]==0x67727430;
}
