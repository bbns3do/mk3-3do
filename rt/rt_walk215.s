; MK3 3DO port v216: the object walk's per-object front end in assembly.
;
; OBJECT *dol215_walk(OBJECT *o, DOL215 *k)
;   Follows olink from o. For each object it adds the velocities (when the
;   game is not paused), works out the screen position (16-bit wrap, as the C
;   does), and drops objects outside the visible band or on a tick with no
;   drawing. On a native scenery list it also culls off-screen blocks and draws
;   stage tiles with rt168_tile. It returns the next object that still needs
;   the C path, with its position in k->x/k->y and k->pre saying which native
;   checks are already done; or 0 at the end of the list.
;
; DOL215 (built by display_object_lists, offsets checked in mkobj.c):
;   0 x   4 y   8 wx   12 wy   16 mode   20 anims1   24 anims2
;   28 &cdb->ot_ptr   32 &cdb->primcnt   36 &rt122[14]   40 pre
; mode: 1 add velocities, 2 skip drawing, 4 native cull, 8 stage tiles
; pre:  1 cull done, 2 tile check done
;
; OBJECT offsets: olink 0, oxvel 0x0c, oyvel 0x10, oxpos 0x14, oypos 0x18,
; oflags2 0x24, t_width 0x2e, t_height 0x30, opal 0x40, oscale 0x48,
; oflags 0x4c, osag 0x50, oheap 0x54.
;
; r10 (sl) and r11 (fp) are left alone for the C calls.

        AREA    |C$$code|, CODE, READONLY
        EXPORT  dol215_walk
        IMPORT  rt168_tile

dol215_walk
        STMFD   sp!, {r4-r9, lr}
        MOV     r4, r0
        MOV     r5, r1
        LDR     r6, [r5, #16]           ; mode
        LDR     r7, [r5, #8]            ; world x
        LDR     r8, [r5, #12]           ; world y
loop
        LDR     r4, [r4]                ; olink
        CMP     r4, #0
        BEQ     finish
        ADD     r12, r4, #0x0c
        LDMIA   r12, {r0-r3}            ; xvel yvel xpos ypos
        TST     r6, #1
        ADDNE   r2, r2, r0
        ADDNE   r3, r3, r1
        ADDNE   r12, r4, #0x14
        STMNEIA r12, {r2, r3}
        TST     r6, #2                  ; nothing drawn this tick
        BNE     loop
        LDR     lr, [r4, #0x24]         ; oflags2 (low half)
        MOV     r2, r2, ASR #16
        MOV     r3, r3, ASR #16
        TST     lr, #1                  ; M_NOSCROLL
        SUBEQ   r2, r2, r7
        SUBEQ   r3, r3, r8
        BEQ     scrolled
        TST     lr, #0x1000             ; M_YLOCK
        SUBNE   r3, r3, r8
scrolled
        MOV     r3, r3, LSL #16
        MOV     r3, r3, ASR #16
        ADD     r0, r3, #249            ; y > -250 && y < 512
        CMP     r0, #760
        BHI     loop
        MOV     r2, r2, LSL #16
        MOV     r2, r2, ASR #16
        STMIA   r5, {r2, r3}            ; k->x, k->y
        TST     r6, #4
        BEQ     give0
        TST     lr, #0x22               ; M_MULTIPART|M_INVISO
        BNE     give0
        LDR     r9, [r4, #0x4c]         ; oflags:ovcache
        TST     r9, #0x20000            ; M_BOX_POLY
        BNE     give0
        LDR     r1, [r4, #0x48]         ; oscale: both halves 0x100
        SUB     r1, r1, #0x01000000
        CMP     r1, #0x100
        BNE     give0
        CMP     r2, #320
        BGE     cull
        CMP     r3, #240
        BGE     cull
        LDR     r1, [r4, #0x2c]         ; t_width is the low half
        MOV     r1, r1, LSL #16
        ADDS    r0, r2, r1, LSR #16
        BLE     cull
        LDR     r1, [r4, #0x30]         ; t_height is the high half
        ADDS    r0, r3, r1, LSR #16
        BLE     cull
        TST     r6, #8
        MOVEQ   r12, #1
        BEQ     give
        LDR     r12, [r4, #0x54]        ; oheap
        LDR     r0, [r5, #20]
        CMP     r12, r0
        LDRNE   r0, [r5, #24]
        CMPNE   r12, r0
        MOVNE   r12, #3
        BNE     give
        ; rt168_tile(ot, oheap+osag, x, y, flip, t_width, t_height, opal)
        SUB     sp, sp, #16
        MOV     r0, r9, LSR #20
        AND     r0, r0, #3              ; (oflags & (M_FLIPH|M_FLIPV)) >> 4
        LDR     r9, [r4, #0x30]
        MOV     r9, r9, LSR #16         ; t_height
        LDR     lr, [r4, #0x40]
        MOV     lr, lr, LSR #16         ; opal
        LDR     r1, [r4, #0x2c]
        MOV     r1, r1, LSL #16
        MOV     r1, r1, LSR #16         ; t_width
        STMIA   sp, {r0, r1, r9, lr}    ; STM stores in register order: flip w h pal
        LDR     r1, [r4, #0x50]
        ADD     r1, r12, r1
        LDR     r0, [r5, #28]
        LDR     r0, [r0]
        BL      rt168_tile
        ADD     sp, sp, #16
        CMP     r0, #0
        MOVEQ   r12, #3
        BEQ     give
        LDR     r1, [r5, #32]
        LDR     r0, [r1]
        ADD     r0, r0, #1
        STR     r0, [r1]
        B       loop
cull
        LDR     r1, [r5, #36]
        LDR     r0, [r1]
        ADD     r0, r0, #1
        STR     r0, [r1]
        LDR     r1, [r5, #32]
        LDR     r0, [r1]
        ADD     r0, r0, #1
        STR     r0, [r1]
        B       loop
give0
        MOV     r12, #0
give
        STR     r12, [r5, #40]
        MOV     r0, r4
        LDMFD   sp!, {r4-r9, pc}
finish
        MOV     r0, #0
        LDMFD   sp!, {r4-r9, pc}
        END
