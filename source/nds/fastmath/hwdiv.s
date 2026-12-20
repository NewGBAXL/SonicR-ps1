@ Sonic R DS: integer divides on the ARM9's hardware divider (REG_DIVCNT 0x04000280), in ITCM, with interrupts held off around the unit.
@ libgcc's divides are software loops (tens to hundreds of cycles); the unit takes 18 (32 / 32) or 34 (64 / 32) cycles. These are
@ wrapped over the compiler's __aeabi_* calls by the link flags of Makefile.blocksds (-Wl,--wrap=...): plain C code gets them without
@ including anything. Operand shapes the unit cannot do (a zero denominator, a 64 bit denominator, INT_MIN / -1) go to libgcc's
@ routine (__real_...), so the results are exactly libgcc's. __wrap___aeabi_uldivmod is the kit's (dsmath_wrap.s) unchanged.
@ Code that uses the unit directly (libnds div32 / sqrt32) is not protected against an interrupt handler using these: none does.
        .syntax unified
        .arm
        .section .itcm.text.hwdiv, "ax", %progbits
        .align 2

@ unsigned 64 / 64 where the numerator is under 2^63 and the denominator a positive 32 bit value (the kit's routine).
        .weak __wrap___aeabi_uldivmod      @ weak: the kit's dsmath_wrap.s (FASTMATH=all) has the same routine
        .type __wrap___aeabi_uldivmod, %function
__wrap___aeabi_uldivmod:
        orrs    r12, r3, r1, lsr #31
        bne     __real___aeabi_uldivmod
        cmp     r2, #0
        bmi     __real___aeabi_uldivmod
        beq     __real___aeabi_uldivmod
        mov     r12, #0x04000000
        orr     r12, r12, #0x280
        push    {r4, r5}
        mrs     r4, cpsr
        orr     r5, r4, #0x80
        msr     cpsr_c, r5
        mov     r3, #1
        strh    r3, [r12]               @ mode 1: 64 bit / 32 bit
        str     r0, [r12, #0x10]
        str     r1, [r12, #0x14]
        str     r2, [r12, #0x18]
1:      ldrh    r3, [r12]
        tst     r3, #0x8000
        bne     1b
        ldr     r0, [r12, #0x20]
        ldr     r1, [r12, #0x24]
        ldr     r2, [r12, #0x28]
        msr     cpsr_c, r4
        pop     {r4, r5}
        mov     r3, #0
        bx      lr

@ signed 64 / 64 where the denominator is a 32 bit value other than 0 and -1: quotient r1:r0, remainder r3:r2.
        .global __wrap___aeabi_ldivmod
        .type __wrap___aeabi_ldivmod, %function
__wrap___aeabi_ldivmod:
        cmp     r3, r2, asr #31         @ the denominator is its low word sign extended?
        bne     __real___aeabi_ldivmod
        cmp     r2, #0
        beq     __real___aeabi_ldivmod
        cmn     r2, #1
        beq     __real___aeabi_ldivmod  @ x / -1 overflows for INT64_MIN: libgcc
        mov     r12, #0x04000000
        orr     r12, r12, #0x280
        push    {r4, r5}
        mrs     r4, cpsr
        orr     r5, r4, #0x80
        msr     cpsr_c, r5
        mov     r3, #1
        strh    r3, [r12]
        str     r0, [r12, #0x10]
        str     r1, [r12, #0x14]
        str     r2, [r12, #0x18]
1:      ldrh    r3, [r12]
        tst     r3, #0x8000
        bne     1b
        ldr     r0, [r12, #0x20]
        ldr     r1, [r12, #0x24]
        ldr     r2, [r12, #0x28]
        msr     cpsr_c, r4
        pop     {r4, r5}
        mov     r3, r2, asr #31
        bx      lr

@ signed 32 / 32: quotient r0 (idiv), quotient r0 and remainder r1 (idivmod). Each entry sends the shapes the unit does not do to its own
@ libgcc routine (idivmod may call idiv inside libgcc: an entry must never fall back to the other one's real routine).
        .global __wrap___aeabi_idiv
        .type __wrap___aeabi_idiv, %function
__wrap___aeabi_idiv:
        cmp     r1, #0
        beq     __real___aeabi_idiv     @ divide by zero: libgcc's
        cmn     r1, #1
        beq     __real___aeabi_idiv     @ x / -1 (INT_MIN): libgcc's
        b       hw_sdiv

        .global __wrap___aeabi_idivmod
        .type __wrap___aeabi_idivmod, %function
__wrap___aeabi_idivmod:
        cmp     r1, #0
        beq     __real___aeabi_idivmod
        cmn     r1, #1
        beq     __real___aeabi_idivmod
hw_sdiv:
        mov     r12, #0x04000000
        orr     r12, r12, #0x280
        mrs     r2, cpsr
        orr     r3, r2, #0x80
        msr     cpsr_c, r3
        mov     r3, #0
        strh    r3, [r12]               @ mode 0: 32 bit / 32 bit
        str     r0, [r12, #0x10]
        str     r1, [r12, #0x18]
1:      ldrh    r3, [r12]
        tst     r3, #0x8000
        bne     1b
        ldr     r0, [r12, #0x20]
        ldr     r1, [r12, #0x28]
        msr     cpsr_c, r2
        bx      lr

@ unsigned 32 / 32 through the 64 / 32 mode (the numerator zero extended), when the denominator is under 2^31;
@ at or over 2^31 the quotient is 0 or 1.
        .global __wrap___aeabi_uidiv
        .type __wrap___aeabi_uidiv, %function
__wrap___aeabi_uidiv:
        cmp     r1, #0
        beq     __real___aeabi_uidiv
        b       hw_udiv

        .global __wrap___aeabi_uidivmod
        .type __wrap___aeabi_uidivmod, %function
__wrap___aeabi_uidivmod:
        cmp     r1, #0
        beq     __real___aeabi_uidivmod
hw_udiv:
        cmp     r1, #0
        bmi     2f
        mov     r12, #0x04000000
        orr     r12, r12, #0x280
        mrs     r2, cpsr
        orr     r3, r2, #0x80
        msr     cpsr_c, r3
        mov     r3, #1
        strh    r3, [r12]
        str     r0, [r12, #0x10]
        mov     r3, #0
        str     r3, [r12, #0x14]
        str     r1, [r12, #0x18]
1:      ldrh    r3, [r12]
        tst     r3, #0x8000
        bne     1b
        ldr     r0, [r12, #0x20]
        ldr     r1, [r12, #0x28]
        msr     cpsr_c, r2
        bx      lr
2:      cmp     r0, r1
        movlo   r1, r0
        movlo   r0, #0
        bxlo    lr
        sub     r1, r0, r1
        mov     r0, #1
        bx      lr
