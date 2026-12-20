@ libgcc's float compares (__aeabi_fcmpeq / lt / le / gt / ge), reached through -Wl,--wrap (Makefile.game, FASTMATH=1): an integer test on the bits, in ITCM.
@ libgcc's route is wrapper -> shared compare core -> flags -> result, and on PD it is the largest single float cost. Bit exact with libgcc (tools: scratch test ROM, not kept in the tree): any NaN gives 0, +0 == -0, denormals compare by value.
@ In: r0 = a, r1 = b. Out: r0 = 0 or 1. Touches only r0-r3, r12 (the AAPCS scratch registers).
        .syntax unified
        .arm
        .ifdef  DSM_ARMV4T                 @ (the ARM7 copy, ds-ports-core/arm7/source/math: no ITCM, .text is its IWRAM)
        .section .text.dsmFcmp, "ax", %progbits
        .else
        .section .itcm.text.dsmFcmp, "ax", %progbits
        .endif
        .align  2

@ r2 = a << 1, r3 = b << 1 (the sign gone). Unordered -> \nan. Both zero (+0, -0 in any mix) -> \zero.
        .macro  FCMP_ENTRY nan, zero
        mov     r2, r0, lsl #1
        mov     r3, r1, lsl #1
        cmp     r2, #0xff000000
        bhi     \nan
        cmp     r3, #0xff000000
        bhi     \nan
        orrs    r12, r2, r3
        beq     \zero
        .endm

.Lret0: mov     r0, #0
        bx      lr
.Lret1: mov     r0, #1
        bx      lr

        .global __wrap___aeabi_fcmpeq
        .type   __wrap___aeabi_fcmpeq, %function
__wrap___aeabi_fcmpeq:
        FCMP_ENTRY .Lret0, .Lret1
        cmp     r0, r1
        moveq   r0, #1
        movne   r0, #0
        bx      lr

@ a < b. Signs differ: a is the negative one. Same sign: by the bits, the order reversed when negative.
        .global __wrap___aeabi_fcmplt
        .type   __wrap___aeabi_fcmplt, %function
__wrap___aeabi_fcmplt:
        FCMP_ENTRY .Lret0, .Lret0
.Llt:   teq     r0, r1
        bmi     1f
        cmp     r2, r3
        movlo   r2, #1
        movhs   r2, #0
        movhi   r3, #1
        movls   r3, #0
        cmp     r0, #0
        movpl   r0, r2
        movmi   r0, r3
        bx      lr
1:      mov     r0, r0, lsr #31
        bx      lr

@ a <= b
        .global __wrap___aeabi_fcmple
        .type   __wrap___aeabi_fcmple, %function
__wrap___aeabi_fcmple:
        FCMP_ENTRY .Lret0, .Lret1
.Lle:   teq     r0, r1
        bmi     2f
        cmp     r2, r3
        movls   r2, #1
        movhi   r2, #0
        movhs   r3, #1
        movlo   r3, #0
        cmp     r0, #0
        movpl   r0, r2
        movmi   r0, r3
        bx      lr
2:      mov     r0, r0, lsr #31
        bx      lr

@ a > b. Signs differ: b is the negative one. Same sign: by the bits, the order reversed when negative.
        .global __wrap___aeabi_fcmpgt
        .type   __wrap___aeabi_fcmpgt, %function
__wrap___aeabi_fcmpgt:
        FCMP_ENTRY .Lret0, .Lret0
        teq     r0, r1
        bmi     3f
        cmp     r2, r3
        movhi   r2, #1
        movls   r2, #0
        movlo   r3, #1
        movhs   r3, #0
        cmp     r0, #0
        movpl   r0, r2
        movmi   r0, r3
        bx      lr
3:      mov     r0, r1, lsr #31
        bx      lr

@ a >= b
        .global __wrap___aeabi_fcmpge
        .type   __wrap___aeabi_fcmpge, %function
__wrap___aeabi_fcmpge:
        FCMP_ENTRY .Lret0, .Lret1
        teq     r0, r1
        bmi     3b
        cmp     r2, r3
        movhs   r2, #1
        movlo   r2, #0
        movls   r3, #1
        movhi   r3, #0
        cmp     r0, #0
        movpl   r0, r2
        movmi   r0, r3
        bx      lr
