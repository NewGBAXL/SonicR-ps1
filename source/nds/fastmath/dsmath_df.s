@ libgcc's double precision: compares, int <-> double, add / subtract, multiply, divide, reached through -Wl,--wrap (Makefile.game, FASTMATH=1).
@ Bit exact with libgcc, round to nearest even: anything unusual goes to libgcc itself (__real_*). Main RAM, like libgcc's own: doubles are rare in the games. Tests + cycle counts: ds/perf/sfbench (sfmath.nds).
@ A double is r1:r0 (b: r3:r2).
        .syntax unified
        .arm
        .section .text.dsmDf, "ax", %progbits
        .align  2

        .macro  DFUNC name
        .global \name
        .type   \name, %function
\name:
        .endm

@ ---- compares. The core leaves the answer in Z and C (a < b: C clear; equal: Z, C set; a > b or unordered: C set, Z clear) and keeps r0-r3: __aeabi_cdcmp* are this and return.
        .macro  DCMP_FLAGS al, ah, bl, bh
        mov     r12, \ah, lsl #1
        cmp     r12, #0xffe00000
        cmpeq   \al, #0
        movls   r12, \bh, lsl #1
        cmpls   r12, #0xffe00000
        cmpeq   \bl, #0
        bhi     .Ldc_nan\@
        orr     r12, \ah, \bh
        mov     r12, r12, lsl #1
        orr     r12, r12, \al
        orrs    r12, r12, \bl
        beq     .Ldc_eq\@               @ +0, -0 in any mix: equal
        orrs    r12, \ah, \bh
        bmi     .Ldc_neg\@
        cmp     \ah, \bh
        cmpeq   \al, \bl
        b       .Ldc_end\@
.Ldc_neg\@:                             @ a negative in there: the bits compare the other way (and signs that differ come out right too)
        cmp     \bh, \ah
        cmpeq   \bl, \al
        b       .Ldc_end\@
.Ldc_eq\@:
        cmp     r12, r12
        b       .Ldc_end\@
.Ldc_nan\@:
        mov     r12, #1
        cmp     r12, #0
.Ldc_end\@:
        .endm

DFUNC __wrap___aeabi_cdcmpeq
DFUNC __wrap___aeabi_cdcmple
        DCMP_FLAGS r0, r1, r2, r3
        bx      lr
DFUNC __wrap___aeabi_cdrcmple
        DCMP_FLAGS r2, r3, r0, r1
        bx      lr
DFUNC __wrap___aeabi_dcmpeq
        DCMP_FLAGS r0, r1, r2, r3
        moveq   r0, #1
        movne   r0, #0
        bx      lr
DFUNC __wrap___aeabi_dcmplt
        DCMP_FLAGS r0, r1, r2, r3
        movcc   r0, #1
        movcs   r0, #0
        bx      lr
DFUNC __wrap___aeabi_dcmple
        DCMP_FLAGS r0, r1, r2, r3
        movls   r0, #1
        movhi   r0, #0
        bx      lr
DFUNC __wrap___aeabi_dcmpgt
        DCMP_FLAGS r2, r3, r0, r1
        movcc   r0, #1
        movcs   r0, #0
        bx      lr
DFUNC __wrap___aeabi_dcmpge
        DCMP_FLAGS r2, r3, r0, r1
        movls   r0, #1
        movhi   r0, #0
        bx      lr

@ ---- int -> double: always exact
DFUNC __wrap___aeabi_i2d
        ands    r3, r0, #0x80000000
        rsbmi   r0, r0, #0
        b       1f
DFUNC __wrap___aeabi_ui2d
        mov     r3, #0
1:      clz     r2, r0
        cmp     r2, #32
        moveq   r1, #0
        bxeq    lr
        mov     r0, r0, lsl r2
        add     r3, r3, #0x40000000
        add     r3, r3, #0x01d00000     @ (exponent - 1 of 2^31 = 1053) << 20
        sub     r3, r3, r2, lsl #20
        add     r1, r3, r0, lsr #11
        mov     r0, r0, lsl #21
        bx      lr

@ ---- long -> double
DFUNC __wrap___aeabi_l2d
        ands    r3, r1, #0x80000000
        bpl     1f
        rsbs    r0, r0, #0
        rsc     r1, r1, #0
        b       1f
DFUNC __wrap___aeabi_ul2d
        mov     r3, #0
1:      teq     r1, #0
        moveq   r2, #0
        beq     2f
        clz     r2, r1
        rsb     r12, r2, #32
        mov     r1, r1, lsl r2
        orr     r1, r1, r0, lsr r12     @ (r2 = 0: a shift of 32 gives 0)
        mov     r0, r0, lsl r2
        add     r3, r3, #0x40000000
        add     r3, r3, #0x03d00000     @ (exponent - 1 of 2^63 = 1085) << 20
        sub     r3, r3, r2, lsl #20
        mov     r2, r0, lsl #21         @ what does not fit
        mov     r0, r0, lsr #11
        orr     r0, r0, r1, lsl #21
        add     r1, r3, r1, lsr #11
        cmp     r2, #0x80000000
        bxcc    lr
        adds    r0, r0, #1
        adc     r1, r1, #0
        cmp     r2, #0x80000000
        biceq   r0, r0, #1
        bx      lr
2:      clz     r2, r0                  @ high word 0: the int case
        cmp     r2, #32
        moveq   r1, #0
        bxeq    lr
        mov     r0, r0, lsl r2
        add     r3, r3, #0x40000000
        add     r3, r3, #0x01d00000
        sub     r3, r3, r2, lsl #20
        add     r1, r3, r0, lsr #11
        mov     r0, r0, lsl #21
        bx      lr

@ ---- double -> int, long, toward zero. To libgcc: what does not fit, infinity, NaN, and for unsigned anything negative.
@ d2iz, d2uiz, dmul lose to libgcc's (its fixes are a few instructions shorter; dmul has the same structure and a shorter set up). Not wrapped; here for sfmath.nds, which sets DSM_SF_ALL.
        .ifdef DSM_SF_ALL
DFUNC __wrap___aeabi_d2iz
        mov     r2, r1, lsl #1
        mov     r2, r2, lsr #21
        rsb     r2, r2, #0x400
        adds    r2, r2, #0x1e           @ 1054 - exponent
        ble     __real___aeabi_d2iz
        cmp     r2, #31
        movhi   r0, #0                  @ |a| < 1
        bxhi    lr
        mov     r3, r1, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r0, lsr #21
        mov     r0, r3, lsr r2
        cmp     r1, #0
        rsbmi   r0, r0, #0
        bx      lr

DFUNC __wrap___aeabi_d2uiz
        cmp     r1, #0
        bmi     __real___aeabi_d2uiz
        mov     r2, r1, lsl #1
        mov     r2, r2, lsr #21
        rsb     r2, r2, #0x400
        adds    r2, r2, #0x1e
        bmi     __real___aeabi_d2uiz
        cmp     r2, #31
        movhi   r0, #0
        bxhi    lr
        mov     r3, r1, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r0, lsr #21
        mov     r0, r3, lsr r2
        bx      lr

        .endif

        .macro  D2L_SHIFT                @ r3:r0 >> r2, 0 <= r2 < 64 -> r1:r0. Register shifts of 32 or more give 0; a negative count reads as a big one.
        rsb     r1, r2, #32
        mov     r0, r0, lsr r2
        orr     r0, r0, r3, lsl r1
        sub     r1, r2, #32
        orr     r0, r0, r3, lsr r1
        mov     r1, r3, lsr r2
        .endm

DFUNC __wrap___aeabi_d2lz
        mov     r2, r1, lsl #1
        mov     r2, r2, lsr #21
        rsb     r2, r2, #0x400
        adds    r2, r2, #0x3e           @ 1086 - exponent
        ble     __real___aeabi_d2lz
        cmp     r2, #63
        bhi     .Ld2l_zero
        mov     r12, r1
        mov     r3, r1, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r0, lsr #21
        mov     r0, r0, lsl #11
        D2L_SHIFT
        cmp     r12, #0
        bxpl    lr
        rsbs    r0, r0, #0
        rsc     r1, r1, #0
        bx      lr
.Ld2l_zero:
        mov     r0, #0
        mov     r1, #0
        bx      lr

DFUNC __wrap___aeabi_d2ulz
        cmp     r1, #0
        bmi     __real___aeabi_d2ulz
        mov     r2, r1, lsl #1
        mov     r2, r2, lsr #21
        rsb     r2, r2, #0x400
        adds    r2, r2, #0x3e
        bmi     __real___aeabi_d2ulz
        cmp     r2, #63
        bhi     .Ld2l_zero
        mov     r3, r1, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r0, lsr #21
        mov     r0, r0, lsl #11
        D2L_SHIFT
        bx      lr

@ ---- a + b, a - b. As in single precision: r1:r0 keeps its encoded form and b's mantissa is added to it where it stands. To libgcc (add commutes): a zero, denormal, infinity or NaN,
@ a larger exponent outside 3-2044, exponents 0 apart, or 1 apart and subtracting (these can cancel any number of bits), and a difference of 53 or 54. Over 54: a.
DFUNC __wrap___aeabi_drsub
        eor     r1, r1, #0x80000000
        b       __wrap___aeabi_dadd
DFUNC __wrap___aeabi_dsub
        eor     r3, r3, #0x80000000
DFUNC __wrap___aeabi_dadd
        push    {r4, r5, r6}
        mov     r4, r1, lsl #1
        mov     r4, r4, lsr #21         @ ea
        mov     r5, r3, lsl #1
        mov     r5, r5, lsr #21         @ eb
        subs    r6, r4, r5
        bmi     .Ldadd_swap
.Ldadd_ordered:                         @ r6 = the difference, r4 = the larger exponent
        subs    r12, r5, #1             @ smaller exponent 0: C clear
        cmpcs   r4, #3
        rsbcs   r12, r4, #0x800
        cmpcs   r12, #4                 @ larger exponent over 2044 (which covers 2047)
        bcc     .Ldadd_libgcc
        cmp     r6, #52
        bhi     .Ldadd_far
        teq     r1, r3
        bmi     .Ldadd_sub
        cmp     r6, #0
        beq     .Ldadd_libgcc
        mov     r3, r3, lsl #12
        mov     r3, r3, lsr #12
        orr     r3, r3, #0x00100000     @ b's mantissa, r3:r2
        cmp     r6, #32
        bhs     1f
        rsb     r12, r6, #32
        mov     r5, r2, lsl r12         @ r5 = the fraction of a's last place: nothing goes below this word
        mov     r2, r2, lsr r6
        orr     r2, r2, r3, lsl r12
        mov     r3, r3, lsr r6
        b       2f
1:      rsb     r12, r6, #64            @ (a shift of 32 gives 0)
        sub     r6, r6, #32
        mov     r4, r2, lsl r12         @ below the fraction word: only whether it is 0
        mov     r5, r2, lsr r6
        orr     r5, r5, r3, lsl r12
        cmp     r4, #0
        orrne   r5, r5, #1
        mov     r2, r3, lsr r6
        mov     r3, #0
2:      mov     r4, r1
        adds    r0, r0, r2
        adc     r1, r1, r3
        eor     r12, r1, r4
        movs    r12, r12, lsr #20
        bne     .Ldadd_carry
.Ldadd_round:
        cmp     r5, #0x80000000
        bcc     .Ldadd_done
        adds    r0, r0, #1
        adc     r1, r1, #0
        cmp     r5, #0x80000000
        biceq   r0, r0, #1
.Ldadd_done:
        pop     {r4, r5, r6}
        bx      lr
.Ldadd_carry:                           @ a's mantissa overflowed: the exponent has its new value, the mantissa goes down one
        mov     r12, r1, lsr #20
        mov     r1, r1, lsl #12
        movs    r1, r1, lsr #13
        movs    r0, r0, rrx
        and     r4, r5, #1
        mov     r5, r5, rrx
        orr     r5, r5, r4
        orr     r1, r1, r12, lsl #20
        b       .Ldadd_round
.Ldadd_sub:
        cmp     r6, #2
        blo     .Ldadd_libgcc
        mov     r3, r3, lsl #12
        mov     r3, r3, lsr #12
        orr     r3, r3, #0x00100000
        cmp     r6, #32
        bhs     1f
        rsb     r12, r6, #32
        mov     r5, r2, lsl r12
        mov     r2, r2, lsr r6
        orr     r2, r2, r3, lsl r12
        mov     r3, r3, lsr r6
        b       2f
1:      rsb     r12, r6, #64
        sub     r6, r6, #32
        mov     r4, r2, lsl r12
        mov     r5, r2, lsr r6
        orr     r5, r5, r3, lsl r12
        cmp     r4, #0
        orrne   r5, r5, #1
        mov     r2, r3, lsr r6
        mov     r3, #0
2:      mov     r4, r1
        rsbs    r5, r5, #0
        sbcs    r0, r0, r2
        sbc     r1, r1, r3
        eor     r12, r1, r4
        movs    r12, r12, lsr #20
        beq     .Ldadd_round
        mov     r12, r1, lsr #20        @ the exponent went down one. With a difference of 2 or more the mantissa needs exactly one place back
        movs    r5, r5, lsl #1
        adcs    r0, r0, r0
        mov     r1, r1, lsl #13
        mov     r1, r1, lsr #12
        adc     r1, r1, r12, lsl #20
        b       .Ldadd_round
.Ldadd_swap:
        mov     r12, r0
        mov     r0, r2
        mov     r2, r12
        mov     r12, r1
        mov     r1, r3
        mov     r3, r12
        mov     r12, r4
        mov     r4, r5
        mov     r5, r12
        rsb     r6, r6, #0
        b       .Ldadd_ordered
.Ldadd_far:
        cmp     r6, #54
        bhi     .Ldadd_done
.Ldadd_libgcc:
        pop     {r4, r5, r6}
        b       __real___aeabi_dadd

        .ifdef DSM_SF_ALL
@ ---- a * b. To libgcc: a zero, denormal, infinity or NaN, and an exponent that could leave the normal range.
DFUNC __wrap___aeabi_dmul
        push    {r4, r5, r6, r7}
        mov     r12, r1, lsl #1
        mov     r4, r3, lsl #1
        add     r5, r12, #0x00200000    @ exponents 2047, 0 wrap to below 1 << 22
        cmp     r5, #0x00400000
        addcs   r5, r4, #0x00200000
        cmpcs   r5, #0x00400000
        bcc     .Ldmul_libgcc
        mov     r12, r12, lsr #21
        add     r12, r12, r4, lsr #21
        subs    r12, r12, #1024         @ E - 1, E = ea + eb - 1023
        bmi     .Ldmul_libgcc
        rsb     r5, r12, #0x800
        cmp     r5, #4                  @ E - 1 up to 2044
        blt     .Ldmul_libgcc
        eor     r4, r1, r3
        and     r4, r4, #0x80000000
        orr     r7, r4, r12, lsl #20    @ sign | (E - 1) << 20
        mov     r1, r1, lsl #11
        orr     r1, r1, #0x80000000
        orr     r1, r1, r0, lsr #21
        mov     r0, r0, lsl #11
        mov     r3, r3, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r2, lsr #21
        mov     r2, r2, lsl #11
        umull   r4, r5, r0, r2
        mov     r6, #0
        umlal   r5, r6, r1, r2
        mov     r12, #0
        umlal   r5, r12, r0, r3
        adds    r6, r6, r12
        mov     r12, #0
        adc     r12, r12, #0
        umlal   r6, r12, r1, r3         @ r12:r6:r5:r4 in [2^126, 2^128)
        orrs    r4, r4, r5
        orrne   r6, r6, #1              @ (bit 0 of r6 is under the half bit whichever way it goes)
        cmp     r12, #0
        addmi   r7, r7, #0x00100000
        bmi     1f
        movs    r6, r6, lsl #1
        adc     r12, r12, r12
1:      mov     r0, r6, lsr #11
        orr     r0, r0, r12, lsl #21
        add     r1, r7, r12, lsr #11
        mov     r6, r6, lsl #21
        cmp     r6, #0x80000000
        bcc     2f
        adds    r0, r0, #1
        adc     r1, r1, #0
        cmp     r6, #0x80000000
        biceq   r0, r0, #1
2:      pop     {r4, r5, r6, r7}
        bx      lr
.Ldmul_libgcc:
        pop     {r4, r5, r6, r7}
        b       __real___aeabi_dmul

        .endif

@ ---- a / b. libgcc goes bit by bit. Here: a 32 bit reciprocal of b's top word (table, two Newton steps), then two 32 bit quotient digits, each estimated from it and corrected against the exact remainder,
@ which also makes the rounding exact. To libgcc: a zero, denormal, infinity or NaN, and an exponent that could leave the normal range.
        .macro  DDIV_DIGIT dst           @ r1:r0 = remainder (< r3:r2), r4 = the reciprocal. Digit = floor(remainder << 32 / b); the new remainder back in r1:r0.
        umull   r5, r6, r1, r4
        adds    r6, r6, r1
        mvncs   r6, #0                  @ r6 = the estimate
        umull   r5, r7, r2, r6
        umull   r8, r9, r3, r6
        adds    r8, r8, r7
        adc     r9, r9, #0              @ r9:r8:r5 = estimate * b
        rsbs    r5, r5, #0
        sbcs    r0, r0, r8
        sbc     r1, r1, r9              @ (r1 : r0 : r5, the top word only sign + a little) = (remainder << 32) - estimate * b
        @ words: r1 = top, r0 = middle, r5 = low
        cmp     r1, #0
        bpl     2f
1:      sub     r6, r6, #1              @ too big: back down
        adds    r5, r5, r2
        adcs    r0, r0, r3
        adc     r1, r1, #0
        cmp     r1, #0
        bmi     1b
2:      teq     r1, #0
        bne     3f
        cmp     r0, r3
        cmpeq   r5, r2
        blo     4f
3:      add     r6, r6, #1              @ too small: up
        subs    r5, r5, r2
        sbcs    r0, r0, r3
        sbc     r1, r1, #0
        b       2b
4:      mov     r1, r0
        mov     r0, r5
        mov     \dst, r6
        .endm

DFUNC __wrap___aeabi_ddiv
        push    {r4, r5, r6, r7, r8, r9, r10, r11}
        mov     r4, r1, lsl #1
        mov     r5, r3, lsl #1
        add     r12, r4, #0x00200000    @ exponents 2047, 0 wrap to below 1 << 22
        cmp     r12, #0x00400000
        addcs   r12, r5, #0x00200000
        cmpcs   r12, #0x00400000
        bcc     .Lddiv_libgcc
        mov     r4, r4, lsr #21
        sub     r12, r4, r5, lsr #21
        add     r12, r12, #1020
        adds    r12, r12, #1            @ E - 2 (a >= b: E = ea - eb + 1023)
        bmi     .Lddiv_libgcc
        rsb     r5, r12, #0x800
        cmp     r5, #5                  @ E - 2 up to 2043
        blt     .Lddiv_libgcc
        add     r12, r12, #2            @ E
        eor     r4, r1, r3
        and     r4, r4, #0x80000000
        orr     r11, r4, r12, lsl #20   @ sign | E << 20
        mov     r1, r1, lsl #11
        orr     r1, r1, #0x80000000
        orr     r1, r1, r0, lsr #21
        mov     r0, r0, lsl #11
        mov     r3, r3, lsl #11
        orr     r3, r3, #0x80000000
        orr     r3, r3, r2, lsr #21
        mov     r2, r2, lsl #11
        cmp     r1, r3                  @ the first quotient bit: a >= b, else a twice as big and one exponent less
        cmpeq   r0, r2
        bhs     1f
        movs    r0, r0, lsl #1
        adc     r1, r1, r1              @ (the top bit drops off: the subtraction below takes it back)
        sub     r11, r11, #0x00100000
1:      subs    r0, r0, r2
        sbc     r1, r1, r3              @ remainder, < b
        @ reciprocal of r3: r4 = about 2^63 / r3
        mov     r4, r3, lsr #23
        sub     r4, r4, #256
        adr     r5, .Lddiv_tab
        ldrb    r4, [r5, r4]
        add     r4, r4, #128
        cmp     r4, #255
        movhi   r4, #255
        mov     r4, r4, lsl #24
        umull   r5, r6, r3, r4          @ (Q31 * Q31: r6 is near 2^31)
        rsb     r6, r6, #0
        umull   r5, r4, r6, r4
        mov     r4, r4, lsl #1
        orr     r4, r4, r5, lsr #31
        umull   r5, r6, r3, r4
        rsb     r6, r6, #0
        umull   r5, r4, r6, r4
        mov     r4, r4, lsl #1
        orr     r4, r4, r5, lsr #31
        mov     r4, r4, lsl #1          @ 2^64 / r3 - 2^32
        DDIV_DIGIT r10
        DDIV_DIGIT r12
        orrs    r0, r0, r1
        mov     r0, r12, lsr #12        @ r10:r12 = the 64 bits after the leading 1
        orr     r0, r0, r10, lsl #20
        add     r1, r11, r10, lsr #12
        mov     r12, r12, lsl #20
        orrne   r12, r12, #1            @ (flags from the remainder test)
        cmp     r12, #0x80000000
        bcc     2f
        adds    r0, r0, #1
        adc     r1, r1, #0
        cmp     r12, #0x80000000
        biceq   r0, r0, #1
2:      pop     {r4, r5, r6, r7, r8, r9, r10, r11}
        bx      lr
.Lddiv_libgcc:
        pop     {r4, r5, r6, r7, r8, r9, r10, r11}
        b       __real___aeabi_ddiv
.Lddiv_tab:                              @ 2^16 / (256 + i) - 128
        .set    i, 0
        .rept   256
        .byte   (65536 / (256 + i)) - 128
        .set    i, i + 1
        .endr
        .align  2
