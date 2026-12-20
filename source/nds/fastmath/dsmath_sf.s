@ libgcc's single precision add / subtract / multiply and int <-> float conversions, reached through -Wl,--wrap (Makefile.game, FASTMATH=1).
@ Bit exact with libgcc, round to nearest even: anything unusual goes to libgcc itself (__real_*). The tests + cycle counts are ds/perf/sfbench (sfmath.nds, build_sf.ps1).
@ Saved over libgcc: its push / pop of r4, r5, lr, its separate unpack and normalise stages, and its checks of cases already ruled out here.
@ Touches only r0-r3, r12 (the AAPCS scratch registers). In: r0, r1. Out: r0.
@ ARMv4T variant (DSM_ARMV4T defined, e.g. `.set DSM_ARMV4T, 1` ahead of this file or --defsym DSM_ARMV4T=1: the ARM7 copy, ds-ports-core/arm7/source/math): the ARM7 has
@ no clz (DSM_CLZ: a five-step binary search, about 13 cycles, uses r12) and no ITCM (HOT_SECTION: .text, which on the ARM7 is its IWRAM). Without it the code is the ARM9's, unchanged.
        .syntax unified
        .arm
        .macro  HOT_SECTION
        .ifdef  DSM_ARMV4T
        .section .text.dsmSf, "ax", %progbits
        .else
        .section .itcm.text.dsmSf, "ax", %progbits
        .endif
        .endm

@ \rd = count of leading zeros of \rm (32 for 0). ARMv4T: \rd and \rm must differ, \rm is kept, r12 and the flags are not.
        .macro  DSM_CLZ rd, rm
        .ifdef  DSM_ARMV4T
        mov     r12, \rm
        mov     \rd, #0
        cmp     r12, #0x10000
        movlo   r12, r12, lsl #16
        addlo   \rd, \rd, #16
        cmp     r12, #0x1000000
        movlo   r12, r12, lsl #8
        addlo   \rd, \rd, #8
        cmp     r12, #0x10000000
        movlo   r12, r12, lsl #4
        addlo   \rd, \rd, #4
        cmp     r12, #0x40000000
        movlo   r12, r12, lsl #2
        addlo   \rd, \rd, #2
        cmp     r12, #0x80000000
        addlo   \rd, \rd, #1
        cmp     r12, #0
        addeq   \rd, \rd, #1
        .else
        clz     \rd, \rm
        .endif
        .endm

        HOT_SECTION
        .align  2

        .macro  FUNC name
        .global \name
        .type   \name, %function
\name:
        .endm

@ \m has its top bit at bit 31, its low bits say how to round (bit 7 = half, bits 6-0 = anything below it). \base = sign | (exponent - 1) << 23: the mantissa's top bit adds the 1. Uses r1.
@ A rounding carry runs into the exponent, which is the right answer, up to and including infinity.
        .macro  ROUND_RET m, base
        movs    r1, \m, lsl #25         @ C = half bit, Z = nothing below it
        add     r0, \base, \m, lsr #8
        bxcc    lr
        add     r0, r0, #1
        biceq   r0, r0, #1              @ exactly half: to even
        bx      lr
        .endm

@ \res = the result with its bits in place, r2 = the fraction of its last place left over.
        .macro  ROUND2_RET res
        cmp     r2, #0x80000000         @ C = half or more, Z = exactly half
        adc     r0, \res, #0
        biceq   r0, r0, #1
        bx      lr
        .endm

@ Not wrapped in the games: this fmul ties libgcc (same design; libgcc is quicker on x * 1 and x * 0) and libgcc's f2iz / f2uiz are as quick. They stay here for sfmath.nds, which sets DSM_SF_ALL.
        .ifdef DSM_SF_ALL
@ ---- a * b. To libgcc: any zero, denormal, infinity or NaN, and an exponent that could leave the normal range.
FUNC __wrap___aeabi_fmul
        mov     r12, #0xff
        ands    r2, r12, r0, lsr #23
        andsne  r3, r12, r1, lsr #23
        teqne   r2, r12
        teqne   r3, r12
        beq     __real___aeabi_fmul
        add     r2, r2, r3
        sub     r2, r2, #128            @ E - 1, E = ea + eb - 127
        cmp     r2, #252                @ (unsigned: too small wraps)
        bhi     __real___aeabi_fmul
        eor     r12, r0, r1
        mov     r3, #0x08000000
        mov     r0, r0, lsl #9
        orr     r0, r3, r0, lsr #5
        mov     r1, r1, lsl #9
        orr     r1, r3, r1, lsr #5
        umull   r3, r1, r0, r1          @ r1:r3 in [2^54, 2^56)
        and     r0, r12, #0x80000000
        cmp     r1, #0x00800000
        movcc   r1, r1, lsl #1
        orrcc   r1, r1, r3, lsr #31
        movcc   r3, r3, lsl #1
        orr     r0, r0, r1
        adc     r2, r2, #0
        cmp     r3, #0x80000000
        adc     r0, r0, r2, lsl #23
        biceq   r0, r0, #1
        bx      lr

        .endif

@ ---- a + b, a - b. r0 keeps its encoded form and b's mantissa is added to it where it stands: the exponent only needs touching when the sum leaves it. To libgcc (add commutes): a zero or denormal,
@ infinity, NaN, equal magnitudes (x - x, x + x), a larger exponent outside 26-253 (below: a cancelling result could be denormal; above: a carry could pass infinity) and a difference of 25.
FUNC __wrap___aeabi_fsub
        eor     r1, r1, #0x80000000
FUNC __wrap___aeabi_fadd
        movs    r2, r0, lsl #1
        movsne  r3, r1, lsl #1
        teqne   r2, r3
        mvnsne  r12, r2, asr #24
        mvnsne  r12, r3, asr #24
        beq     .Lfadd_special
        mov     r2, r2, lsr #24
        rsbs    r3, r2, r3, lsr #24     @ eb - ea
        addgt   r2, r2, r3              @ the larger exponent to r0, r2
        eorgt   r1, r0, r1
        eorgt   r0, r1, r0
        eorgt   r1, r0, r1
        rsblt   r3, r3, #0              @ r3 = the difference
        cmp     r3, #24
        bhi     .Lfadd_far
        sub     r12, r2, #26
        cmp     r12, #227
        bhi     __real___aeabi_fadd
        teq     r0, r1
        bmi     .Lfadd_sub
        cmp     r3, #0
        beq     .Lfadd_near
        add     r3, r3, #8
        mov     r1, r1, lsl #8
        orr     r1, r1, #0x80000000
        rsb     r12, r3, #32
        mov     r2, r1, lsl r12         @ what b loses
        add     r12, r0, r1, lsr r3
        eor     r3, r12, r0
        movs    r3, r3, lsr #23
        bne     .Lfadd_carry
        ROUND2_RET r12
.Lfadd_carry:                           @ a's mantissa overflowed: the exponent has its new value, the mantissa goes down one
        mov     r3, r12, lsr #23
        mov     r12, r12, lsl #9
        movs    r12, r12, lsr #10
        mov     r2, r2, rrx             @ (b's low 8 bits are 0, so r2's bit 0 is too: nothing is lost)
        orr     r12, r12, r3, lsl #23
        ROUND2_RET r12
.Lfadd_special:                         @ the common ones of a zero operand here, the rest in libgcc
        movs    r2, r0, lsl #1
        bne     1f
        movs    r3, r1, lsl #1          @ 0 + b
        beq     __real___aeabi_fadd
        cmp     r3, #0xff000000
        bhs     __real___aeabi_fadd
        mov     r0, r1
        bx      lr
1:      movs    r3, r1, lsl #1          @ a + 0
        bne     __real___aeabi_fadd
        cmp     r2, #0xff000000
        bhs     __real___aeabi_fadd
        bx      lr
.Lfadd_far:
        cmp     r3, #25
        bxhi    lr                      @ b is under a quarter of a's last place: a
        b       __real___aeabi_fadd
.Lfadd_sub:
        cmp     r3, #2
        blo     .Lfadd_near
        add     r3, r3, #8
        mov     r1, r1, lsl #8
        orr     r1, r1, #0x80000000
        rsb     r12, r3, #32
        mov     r2, r1, lsl r12
        mov     r1, r1, lsr r3
        rsbs    r2, r2, #0
        sbc     r12, r0, r1
        eor     r3, r12, r0
        movs    r3, r3, lsr #23
        bne     .Lfadd_borrow
        ROUND2_RET r12
.Lfadd_borrow:                          @ the exponent went down one. With a difference of 2 or more the mantissa needs exactly one place back
        mov     r3, r12, lsr #23
        mov     r3, r3, lsl #23
        movs    r2, r2, lsl #1
        mov     r12, r12, lsl #10
        mov     r12, r12, lsr #9
        adc     r12, r12, r3
        ROUND2_RET r12
.Lfadd_near:                            @ difference 0 (either sign) or 1 (subtracting): can cancel any number of bits
        cmp     r3, #0
        bne     1f
        mov     r2, r0, lsl #1
        cmp     r2, r1, lsl #1
        movlo   r2, r0
        movlo   r0, r1
        movlo   r1, r2
1:      mov     r12, r3
        mov     r3, r0, lsr #23
        mov     r3, r3, lsl #23
        sub     r3, r3, #0x00800000     @ sign | (ea - 1) << 23
        teq     r0, r1
        mov     r0, r0, lsl #9
        mov     r0, r0, lsr #2
        orr     r0, r0, #0x40000000     @ top bit at 30, 7 bits below the last place
        mov     r1, r1, lsl #9
        mov     r1, r1, lsr #2
        orr     r1, r1, #0x40000000
        mov     r1, r1, lsr r12         @ (0 or 1 place: nothing lost)
        bmi     2f
        add     r0, r0, r1
        add     r3, r3, #0x00800000     @ two mantissas of the same exponent: always one place up
        ROUND_RET r0, r3
2:      sub     r0, r0, r1
        DSM_CLZ r1, r0                  @ (never 32: equal magnitudes went to libgcc)
        mov     r0, r0, lsl r1
        add     r3, r3, #0x00800000
        sub     r3, r3, r1, lsl #23
        ROUND_RET r0, r3

@ ---- int -> float
FUNC __wrap___aeabi_i2f
        ands    r3, r0, #0x80000000
        rsbmi   r0, r0, #0
        b       .Li2f_common
FUNC __wrap___aeabi_ui2f
        mov     r3, #0
.Li2f_common:
        DSM_CLZ r2, r0
        cmp     r2, #32
        bxeq    lr
        mov     r0, r0, lsl r2
        rsb     r2, r2, #157            @ exponent - 1: 2^31 has exponent 158
        add     r3, r3, r2, lsl #23
        ROUND_RET r0, r3

@ The rare ones (a few call sites each): main RAM, to keep ITCM.
        .section .text.dsmSfCold, "ax", %progbits
        .align  2

FUNC __wrap___aeabi_frsub
        eor     r0, r0, #0x80000000
        b       __wrap___aeabi_fadd

@ ---- long -> float. Above 32 bits the low word only matters as "anything below the half bit".
FUNC __wrap___aeabi_l2f
        ands    r3, r1, #0x80000000
        bpl     1f
        rsbs    r0, r0, #0
        rsc     r1, r1, #0
        b       1f
FUNC __wrap___aeabi_ul2f
        mov     r3, #0
1:      teq     r1, #0
        beq     .Li2f_common
        DSM_CLZ r2, r1
        rsb     r12, r2, #32
        mov     r1, r1, lsl r2
        orr     r1, r1, r0, lsr r12     @ (r2 = 0: a shift of 32 gives 0)
        movs    r0, r0, lsl r2
        orrne   r1, r1, #1              @ the rest as a sticky bit: r1's low 7 bits are all below the half bit
        rsb     r2, r2, #189            @ exponent - 1: 2^63 has exponent 190
        add     r3, r3, r2, lsl #23
        mov     r0, r1                  @ (ROUND_RET uses r1)
        ROUND_RET r0, r3

@ ---- __aeabi_cfcmp*: the answer in Z and C (a < b: C clear; equal: Z, C set; a > b or unordered: C set, Z clear). Keeps r0-r3.
        .macro  CFCMP a, b
        mov     r12, \a, lsl #1
        cmp     r12, #0xff000000
        movls   r12, \b, lsl #1
        cmpls   r12, #0xff000000
        bhi     .Lcf_nan
        orr     r12, \a, \b
        movs    r12, r12, lsl #1
        cmpeq   r12, r12                @ +0, -0 in any mix: equal
        bxeq    lr
        orrs    r12, \a, \b
        bmi     1f
        cmp     \a, \b
        bx      lr
1:      cmp     \b, \a                  @ a negative in there: the bits compare the other way (and signs that differ come out right too)
        bx      lr
        .endm
.Lcf_nan:
        mov     r12, #1
        cmp     r12, #0
        bx      lr
FUNC __wrap___aeabi_cfcmpeq
FUNC __wrap___aeabi_cfcmple
        CFCMP   r0, r1
FUNC __wrap___aeabi_cfrcmple
        CFCMP   r1, r0

@ ---- float -> long, toward zero. To libgcc: what does not fit, infinity, NaN, and for unsigned anything negative. A register shift of 32 or more gives 0 (a negative count reads as a big one),
@ which covers both word cases without a branch.
FUNC __wrap___aeabi_f2lz
        mov     r1, r0, lsl #1
        cmp     r1, #0x7f000000
        blo     .Lf2l_zero
        mov     r2, r1, lsr #24
        rsbs    r2, r2, #190
        ble     __real___aeabi_f2lz
        mov     r3, r0, lsl #8
        orr     r3, r3, #0x80000000
        rsb     r12, r2, #32
        mov     r1, r3, lsr r2
        mov     r12, r3, lsl r12
        sub     r2, r2, #32
        orr     r12, r12, r3, lsr r2
        cmp     r0, #0
        mov     r0, r12
        bxpl    lr
        rsbs    r0, r0, #0
        rsc     r1, r1, #0
        bx      lr
.Lf2l_zero:
        mov     r0, #0
        mov     r1, #0
        bx      lr
FUNC __wrap___aeabi_f2ulz
        cmp     r0, #0
        bmi     __real___aeabi_f2ulz
        mov     r1, r0, lsl #1
        cmp     r1, #0x7f000000
        blo     .Lf2l_zero
        mov     r2, r1, lsr #24
        rsbs    r2, r2, #190
        bmi     __real___aeabi_f2ulz
        mov     r3, r0, lsl #8
        orr     r3, r3, #0x80000000
        rsb     r12, r2, #32
        mov     r1, r3, lsr r2
        mov     r0, r3, lsl r12
        sub     r2, r2, #32
        orr     r0, r0, r3, lsr r2
        bx      lr

        HOT_SECTION
        .ifdef DSM_SF_ALL
@ ---- float -> int, toward zero. To libgcc: what does not fit, and infinity / NaN (it saturates, NaN gives 0).
FUNC __wrap___aeabi_f2iz
        mov     r1, r0, lsl #1
        cmp     r1, #0x7f000000
        movlo   r0, #0                  @ |a| < 1
        bxlo    lr
        mov     r2, r1, lsr #24
        rsbs    r2, r2, #158            @ 158 - exponent
        ble     __real___aeabi_f2iz
        mov     r3, r0, lsl #8
        orr     r3, r3, #0x80000000
        mov     r3, r3, lsr r2
        cmp     r0, #0
        rsbmi   r0, r3, #0
        movpl   r0, r3
        bx      lr

FUNC __wrap___aeabi_f2uiz
        cmp     r0, #0
        movmi   r0, #0                  @ (libgcc: any negative gives 0)
        bxmi    lr
        mov     r1, r0, lsl #1
        cmp     r1, #0x7f000000
        movlo   r0, #0
        bxlo    lr
        mov     r2, r1, lsr #24
        rsbs    r2, r2, #158
        bmi     __real___aeabi_f2uiz    @ too big, infinity, NaN
        mov     r3, r0, lsl #8
        orr     r3, r3, #0x80000000
        mov     r0, r3, lsr r2
        bx      lr
        .endif
