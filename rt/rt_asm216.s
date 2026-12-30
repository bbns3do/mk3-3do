; MK3 3DO port v216: small hot routines in assembly.
;
; int rt216_same(const void *a, const void *b, u32 bytes)
;   1 when the two buffers are equal. Word-aligned buffers and sizes are
;   compared four words per step with LDM; anything unaligned falls back to
;   a byte loop (the C version used memcmp there; the answer is the same).

        AREA    |C$$code|, CODE, READONLY
        EXPORT  rt216_same

rt216_same
        ORR     r3, r0, r1
        ORR     r3, r3, r2
        TST     r3, #3
        BNE     bytes
        STMFD   sp!, {r4-r8, lr}
w16     SUBS    r2, r2, #16
        BLT     w4
        LDMIA   r0!, {r3-r6}
        LDMIA   r1!, {r7, r8, r12, lr}
        CMP     r3, r7
        CMPEQ   r4, r8
        CMPEQ   r5, r12
        CMPEQ   r6, lr
        BEQ     w16
        MOV     r0, #0
        LDMFD   sp!, {r4-r8, pc}
w4      ADDS    r2, r2, #16
        BEQ     yes
w4l     LDR     r3, [r0], #4
        LDR     r12, [r1], #4
        CMP     r3, r12
        BNE     no
        SUBS    r2, r2, #4
        BNE     w4l
yes     MOV     r0, #1
        LDMFD   sp!, {r4-r8, pc}
no      MOV     r0, #0
        LDMFD   sp!, {r4-r8, pc}

bytes   CMP     r2, #0
        BEQ     bsame
bl1     LDRB    r3, [r0], #1
        LDRB    r12, [r1], #1
        CMP     r3, r12
        MOVNE   r0, #0
        MOVNE   pc, lr
        SUBS    r2, r2, #1
        BNE     bl1
bsame   MOV     r0, #1
        MOV     pc, lr


; ---------------------------------------------------------------------------
; Palettes. Clut (rt_gpu.c, offsets checked there): c 0, n 4 (high half),
; used 8, fsrc 16; 24 bytes; NCLUT 128. rt216_ptab: 0 cluts, 4 clut_ids.

        EXPORT  rt216_find_clut
        EXPORT  rt216_build_plut
        IMPORT  rt216_ptab
        IMPORT  build_plut_c

; Clut *rt216_find_clut(u_short id): the palette record for a game palette id,
; or 0. The last hit is remembered (slots never move).
rt216_find_clut
        MOV     r0, r0, LSL #16
        MOV     r0, r0, LSR #16
        LDR     r3, plast
        LDMIA   r3, {r1, r2}            ; last id, last record
        CMP     r0, r1
        BNE     fprobe
        CMP     r2, #0
        LDRNEB  r1, [r2, #8]            ; still in use
        CMPNE   r1, #0
        MOVNE   r0, r2
        MOVNE   pc, lr
fprobe  STMFD   sp!, {r4-r6, lr}
        LDR     r12, ptab
        LDMIA   r12, {r4, r5}           ; cluts, clut_ids
        EOR     r1, r0, r0, LSR #10
        AND     r1, r1, #127            ; clut_slot(id)
        MOV     lr, #128
floop   ADD     r2, r1, r1, LSL #1
        ADD     r2, r4, r2, LSL #3      ; &cluts[s]
        LDRB    r12, [r2, #8]
        CMP     r12, #0
        BEQ     fnone                   ; an empty slot ends the probe
        ADD     r12, r5, r1, LSL #1
        LDRB    r6, [r12]
        LDRB    r12, [r12, #1]
        ORR     r12, r12, r6, LSL #8    ; clut_ids[s]
        CMP     r12, r0
        STMEQIA r3, {r0, r2}
        MOVEQ   r0, r2
        LDMEQFD sp!, {r4-r6, pc}
        ADD     r1, r1, #1
        AND     r1, r1, #127
        SUBS    lr, lr, #1
        BNE     floop
fnone   MOV     r0, #0
        LDMFD   sp!, {r4-r6, pc}

; void rt216_build_plut(u16 *pl, const u8 *rep, Clut *cl, int zero_rep0)
; pl[0] = 0; pl[i] = the 3DO colour of palette entry rep[i] (red and blue
; swapped, no STP; 1 when that leaves 0), or 0 when the entry is missing or
; colour 0, or rep[i] is 0 and zero_rep0. Two entries a word store. A fading
; palette (fsrc) or an unaligned pl goes to the C.
rt216_build_plut
        TST     r0, #3
        BNE     pc_c
        CMP     r2, #0
        LDRNE   r12, [r2, #16]
        CMPNE   r12, #0
        BNE     pc_c
        STMFD   sp!, {r4-r9, lr}
        MOV     r5, #0                  ; n (0: no palette, every entry 0)
        CMP     r2, #0
        LDRNE   r4, [r2]
        LDRNE   r5, [r2, #4]
        MOVNE   r5, r5, LSR #16
        MOV     r6, #1
        MOV     r7, #0                  ; pl[0]
bloop   LDRB    r9, [r1, r6]
        CMP     r9, r5
        BHS     bzero
        CMP     r3, #0
        BEQ     bnz
        CMP     r9, #0
        BEQ     bzero
bnz     ADD     lr, r4, r9, LSL #1
        LDRB    r12, [lr]
        LDRB    lr, [lr, #1]
        ORRS    r12, lr, r12, LSL #8    ; the PlayStation colour
        BEQ     bzero
        AND     lr, r12, #0x3e0
        AND     r9, r12, #0x1f
        ORR     lr, lr, r9, LSL #10
        MOV     r9, r12, LSR #10
        AND     r9, r9, #0x1f
        ORRS    lr, lr, r9
        MOVEQ   lr, #1
        B       bput
bzero   MOV     lr, #0
bput    TST     r6, #1
        MOVEQ   r7, lr
        ORRNE   r7, lr, r7, LSL #16     ; big-endian: the even entry is the high half
        ADDNE   r9, r0, r6, LSL #1
        STRNE   r7, [r9, #-2]
        ADD     r6, r6, #1
        CMP     r6, #32
        BLT     bloop
        LDMFD   sp!, {r4-r9, pc}
pc_c    B       build_plut_c

ptab    DCD     rt216_ptab
plast   DCD     find_last

        AREA    |C$$data|, DATA
find_last
        DCD     0xffffffff              ; last id
        DCD     0                       ; last record
        END
