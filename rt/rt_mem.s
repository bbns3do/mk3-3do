; MK3 3DO port: word-wise memcpy (the library one copies bytes, and the floor
; code copies ~27 KB from unaligned sources every frame)
        AREA    |C$$code|, CODE, READONLY
        EXPORT  memcpy
memcpy
        STMFD   sp!, {r0, r4-r11, lr}
        CMP     r2, #8
        BLT     tail
dalign  TST     r0, #3
        BEQ     daligned
        LDRB    r3, [r1], #1
        STRB    r3, [r0], #1
        SUB     r2, r2, #1
        B       dalign
daligned
        ANDS    r12, r1, #3
        BNE     misal
al32    CMP     r2, #32
        BLT     al4
        LDMIA   r1!, {r3-r9, lr}
        STMIA   r0!, {r3-r9, lr}
        SUB     r2, r2, #32
        B       al32
al4     CMP     r2, #4
        BLT     tail
        LDR     r3, [r1], #4
        STR     r3, [r0], #4
        SUB     r2, r2, #4
        B       al4
misal                                   ; big-endian: next word = (w0 << 8k) | (w1 >> (32-8k))
        BIC     r1, r1, #3
        MOV     r12, r12, LSL #3
        RSB     lr, r12, #32
        LDR     r3, [r1], #4
m16     CMP     r2, #16
        BLT     mloop
        LDMIA   r1!, {r4-r7}
        MOV     r8, r3, LSL r12
        ORR     r8, r8, r4, LSR lr
        MOV     r9, r4, LSL r12
        ORR     r9, r9, r5, LSR lr
        MOV     r10, r5, LSL r12
        ORR     r10, r10, r6, LSR lr
        MOV     r11, r6, LSL r12
        ORR     r11, r11, r7, LSR lr
        STMIA   r0!, {r8-r11}
        MOV     r3, r7
        SUB     r2, r2, #16
        B       m16
mloop   CMP     r2, #4
        BLT     mdone
        LDR     r4, [r1], #4
        MOV     r5, r3, LSL r12
        ORR     r5, r5, r4, LSR lr
        STR     r5, [r0], #4
        MOV     r3, r4
        SUB     r2, r2, #4
        B       mloop
mdone   SUB     r1, r1, #4
        ADD     r1, r1, r12, LSR #3
tail    SUBS    r2, r2, #1
        LDRGEB  r3, [r1], #1
        STRGEB  r3, [r0], #1
        BGT     tail
        LDMFD   sp!, {r0, r4-r11, pc}

; void rt_conv8to16(u32 *dst, const u8 *src, int n, const u32 *lut)
; n 8-bit texels -> n 16-bit pixels (dst word aligned), two per word,
; first pixel in the high half (big-endian)
        EXPORT  rt_conv8to16
rt_conv8to16
        STMFD   sp!, {r4-r8, lr}
cvq4     SUBS    r2, r2, #4
        BLT     cvq2
        LDRB    r4, [r1], #1
        LDRB    r5, [r1], #1
        LDRB    r6, [r1], #1
        LDRB    r7, [r1], #1
        LDR     r4, [r3, r4, LSL #2]
        LDR     r5, [r3, r5, LSL #2]
        LDR     r6, [r3, r6, LSL #2]
        LDR     r7, [r3, r7, LSL #2]
        ORR     r4, r5, r4, LSL #16
        ORR     r6, r7, r6, LSL #16
        STMIA   r0!, {r4, r6}
        B       cvq4
cvq2    ADDS    r2, r2, #4
        BEQ     cvdone
cvloop  LDRB    r4, [r1], #1
        LDR     r4, [r3, r4, LSL #2]
        MOV     r4, r4, LSL #16
        SUBS    r2, r2, #1
        LDRGTB  r5, [r1], #1
        LDRGT   r5, [r3, r5, LSL #2]
        ORRGT   r4, r4, r5
        SUBGT   r2, r2, #1
        STR     r4, [r0], #4
        CMP     r2, #0
        BGT     cvloop
cvdone   LDMFD   sp!, {r4-r8, pc}

; u32 rt_pack6(u32 *dst, const u8 *src, int groups)
; packs groups x 16 texels (8-bit, expected < 64) into 6-bit coded-cel words,
; MSB first; returns the OR of all texels
        EXPORT  rt_pack6
rt_pack6
        STMFD   sp!, {r4-r11, lr}
        MOV     lr, #0                  ; OR of texels
pk16    SUBS    r2, r2, #1
        BLT     pkdone
        LDRB    r3, [r1], #1
        LDRB    r4, [r1], #1
        LDRB    r5, [r1], #1
        LDRB    r6, [r1], #1
        LDRB    r7, [r1], #1
        LDRB    r8, [r1], #1
        ORR     lr, lr, r3
        ORR     lr, lr, r4
        ORR     lr, lr, r5
        ORR     lr, lr, r6
        ORR     lr, lr, r7
        ORR     lr, lr, r8
        MOV     r9, r3, LSL #26
        ORR     r9, r9, r4, LSL #20
        ORR     r9, r9, r5, LSL #14
        ORR     r9, r9, r6, LSL #8
        ORR     r9, r9, r7, LSL #2
        ORR     r9, r9, r8, LSR #4      ; word 0: t0..t4, top 2 bits of t5
        MOV     r10, r8, LSL #28        ; low 4 bits of t5
        LDRB    r3, [r1], #1
        LDRB    r4, [r1], #1
        LDRB    r5, [r1], #1
        LDRB    r6, [r1], #1
        LDRB    r7, [r1], #1
        ORR     lr, lr, r3
        ORR     lr, lr, r4
        ORR     lr, lr, r5
        ORR     lr, lr, r6
        ORR     lr, lr, r7
        ORR     r10, r10, r3, LSL #22
        ORR     r10, r10, r4, LSL #16
        ORR     r10, r10, r5, LSL #10
        ORR     r10, r10, r6, LSL #4
        ORR     r10, r10, r7, LSR #2    ; word 1: t6..t9, top 4 bits of t10
        MOV     r11, r7, LSL #30        ; low 2 bits of t10
        LDRB    r3, [r1], #1
        LDRB    r4, [r1], #1
        LDRB    r5, [r1], #1
        LDRB    r6, [r1], #1
        LDRB    r7, [r1], #1
        ORR     lr, lr, r3
        ORR     lr, lr, r4
        ORR     lr, lr, r5
        ORR     lr, lr, r6
        ORR     lr, lr, r7
        ORR     r11, r11, r3, LSL #24
        ORR     r11, r11, r4, LSL #18
        ORR     r11, r11, r5, LSL #12
        ORR     r11, r11, r6, LSL #6
        ORR     r11, r11, r7            ; word 2: t11..t15
        STMIA   r0!, {r9-r11}
        B       pk16
pkdone  MOV     r0, lr
        LDMFD   sp!, {r4-r11, pc}

; void rt_sums(const u32 *p, int words, u32 *out2)
; out2[0] = sum of words, out2[1] = rotate-xor mix (word aligned input)
        EXPORT  rt_sums
rt_sums
        STMFD   sp!, {r4-r11, lr}
        MOV     r12, #0
        LDR     lr, =0x9E3779B9
sm8     SUBS    r1, r1, #8
        BLT     sm1
        LDMIA   r0!, {r3-r10}
        ADD     r12, r12, r3
        EOR     lr, r3, lr, ROR #31
        ADD     r12, r12, r4
        EOR     lr, r4, lr, ROR #31
        ADD     r12, r12, r5
        EOR     lr, r5, lr, ROR #31
        ADD     r12, r12, r6
        EOR     lr, r6, lr, ROR #31
        ADD     r12, r12, r7
        EOR     lr, r7, lr, ROR #31
        ADD     r12, r12, r8
        EOR     lr, r8, lr, ROR #31
        ADD     r12, r12, r9
        EOR     lr, r9, lr, ROR #31
        ADD     r12, r12, r10
        EOR     lr, r10, lr, ROR #31
        B       sm8
sm1     ADDS    r1, r1, #8
        BEQ     smdone
sm1l    LDR     r3, [r0], #4
        ADD     r12, r12, r3
        EOR     lr, r3, lr, ROR #31
        SUBS    r1, r1, #1
        BGT     sm1l
smdone  STMIA   r2, {r12, lr}
        LDMFD   sp!, {r4-r11, pc}
        LTORG

; u8 *rt_unbetter(const u8 *src, u8 *dst, int srcBytes)
; the decoding loop of mksony.c unbetterSimpleRLE(): 6-bit values, four per
; three bytes, MSB first; value < 32: repeat the next value (value+1) times;
; else copy (value-31) values.  srcBytes counts values as the C code does.
; returns the new dst
        EXPORT  rt_unbetter
        MACRO
        NEXTV   $r
        SUBS    r4, r4, #1
        BLMI    ub_reload
        MOV     $r, r3, LSR #26
        MOV     r3, r3, LSL #6
        MEND
rt_unbetter
        STMFD   sp!, {r4-r7, lr}
        MOV     r3, #0                  ; value bits, left aligned
        MOV     r4, #0                  ; values left in r3
ub_loop CMP     r2, #0
        BLE     ub_done
        NEXTV   r5
        CMP     r5, #32
        BGE     ub_lit
        NEXTV   r6                      ; value to repeat
        SUB     r2, r2, #2
ub_rep  STRB    r6, [r1], #1
        SUBS    r5, r5, #1
        BGE     ub_rep
        B       ub_loop
ub_lit  SUB     r5, r5, #32
        SUB     r2, r2, r5
        SUB     r2, r2, #2
ub_cpy
        NEXTV   r6
        STRB    r6, [r1], #1
        SUBS    r5, r5, #1
        BGE     ub_cpy
        B       ub_loop
ub_done MOV     r0, r1
        LDMFD   sp!, {r4-r7, pc}
ub_reload                               ; r3 = next three bytes, r4 = 3 values after this one
        LDRB    r3, [r0], #1
        LDRB    r7, [r0], #1
        MOV     r3, r3, LSL #24
        ORR     r3, r3, r7, LSL #16
        LDRB    r7, [r0], #1
        ORR     r3, r3, r7, LSL #8
        MOV     r4, #3
        MOV     pc, lr

; int rt_pk8row(u8 *o, const u8 *src, int sw, const u8 *map)
; One row of a fighter frame (decoder bytes) -> 3DO packed cel row, 8-bit
; coded: texels go through map[] (palette index -> slot, 0 = transparent),
; then runs of 0 become transparent packets (a trailing one ends the row),
; runs of 3+ the same slot packed packets, the rest literal packets
; (at most 64 texels each).  Writes the row header (offset to the next row,
; words - 2) and pads to a word; returns the row's size in bytes.
        IMPORT  rt_pkline               ; u8[520] scratch row (rt_gpu.c)
        EXPORT  rt_pk8row
rt_pk8row
        STMFD   sp!, {r4-r11, lr}
        LDR     r5, =rt_pkline
        MOV     r9, r5
        ADD     r6, r5, r2              ; e = line + sw
pkmap   CMP     r9, r6
        BGE     pkmapped
        LDRB    r10, [r1], #1
        AND     r10, r10, #63
        LDRB    r10, [r3, r10]
        STRB    r10, [r9], #1
        B       pkmap
pkmapped
        ADD     r4, r0, #2              ; out
pktop   CMP     r5, r6
        BGE     pkeol
        LDRB    r7, [r5]
        CMP     r7, #0
        BNE     pknz
        MOV     r8, #1                  ; transparent run
pkz1    ADD     r9, r5, r8
        CMP     r9, r6
        BGE     pkeol                   ; reaches the end: end of row
        LDRB    r10, [r9]
        CMP     r10, #0
        BNE     pkzemit
        ADD     r8, r8, #1
        CMP     r8, #64
        BLT     pkz1
pkzemit ADD     r9, r5, r8
        CMP     r9, r6
        BGE     pkeol                   ; 64 transparent texels to the end
        SUB     r9, r8, #1
        ORR     r9, r9, #&80
        STRB    r9, [r4], #1
        ADD     r5, r5, r8
        B       pktop
pknz    MOV     r8, #1                  ; run of the same slot?
pkr1    ADD     r9, r5, r8
        CMP     r9, r6
        BGE     pkrdone
        LDRB    r10, [r9]
        CMP     r10, r7
        BNE     pkrdone
        ADD     r8, r8, #1
        CMP     r8, #64
        BLT     pkr1
pkrdone CMP     r8, #3
        BLT     pklit
        SUB     r9, r8, #1
        ORR     r9, r9, #&C0
        STRB    r9, [r4], #1
        STRB    r7, [r4], #1
        ADD     r5, r5, r8
        B       pktop
pklit   MOV     r8, #1                  ; literal: until 0, a run of 3, or 64
pkl1    ADD     r9, r5, r8
        CMP     r9, r6
        BGE     pklemit
        LDRB    r10, [r9]
        CMP     r10, #0
        BEQ     pklemit
        ADD     r11, r9, #2
        CMP     r11, r6
        BGE     pklnext
        LDRB    r12, [r9, #1]
        CMP     r12, r10
        BNE     pklnext
        LDRB    r12, [r9, #2]
        CMP     r12, r10
        BEQ     pklemit
pklnext ADD     r8, r8, #1
        CMP     r8, #64
        BLT     pkl1
pklemit SUB     r9, r8, #1
        ORR     r9, r9, #&40
        STRB    r9, [r4], #1
pkcopy  LDRB    r9, [r5], #1
        STRB    r9, [r4], #1
        SUBS    r8, r8, #1
        BNE     pkcopy
        B       pktop
pkeol   MOV     r9, #0
        STRB    r9, [r4], #1            ; end of row
        SUB     r9, r4, r0              ; bytes
        ADD     r9, r9, #3
        MOV     r9, r9, LSR #2          ; words
        CMP     r9, #2
        MOVLT   r9, #2
        ADD     r11, r0, r9, LSL #2
        MOV     r10, #0
pkpad   CMP     r4, r11
        STRLTB  r10, [r4], #1
        BLT     pkpad
        SUB     r10, r9, #2
        MOV     r12, r10, LSR #8
        STRB    r12, [r0]
        STRB    r10, [r0, #1]
        MOV     r0, r9, LSL #2
        LDMFD   sp!, {r4-r11, pc}
        LTORG
        END
