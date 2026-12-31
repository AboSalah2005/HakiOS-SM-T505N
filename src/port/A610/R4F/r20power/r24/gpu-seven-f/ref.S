.text
.global ref
ref:
 ldr w3,[x1]
 msr fpsr,x3
 msr fpcr,xzr
 ldp q0,q1,[x0]
 ldp q2,q3,[x0,#32]
 ldp q4,q5,[x0,#64]
 cbnz w2,1f
 fadd h0,h4,h0
 b 3f
1: cmp w2,#1
 b.ne 2f
 fadd h0,h5,h2
 b 3f
2: fadd h1,h1,h3
3: stp q0,q1,[x0]
 mrs x3,fpsr
 str w3,[x1]
 ret
.section .note.GNU-stack,"",%progbits
