; MK3 3DO port: process context switching (replaces the Win95 port's x86
; routines in the exe's 'code' section).  Semantics follow those routines:
;
;   context_switch(resume, save): save current regs + return address in *save,
;                                 then resume *resume
;   context_kill_switch(resume):  resume *resume without saving
;   context_init_main(save):      save current regs, return normally
;   context_jump(ctx):            start ctx->c_wakeup on ctx's fresh stack
;
; CONTEXT (mksony.h, 12 words):
;   [0] c_wakeup  -> resume pc          [1] c_stackptr -> sp
;   [2] c_frameptr-> r11                [3..9]         -> r4-r10
; r10 is the APCS stack limit; process stacks run with sl=0 (no checking),
; the main context keeps the OS value.
	AREA	|rt_ctx|, CODE, READONLY
	EXPORT	context_switch
	EXPORT	context_kill_switch
	EXPORT	context_init_main
	EXPORT	context_jump
	IMPORT	rt_process_returned

context_switch
	STR	lr, [r1, #0]
	STR	sp, [r1, #4]
	STR	r11, [r1, #8]
	ADD	r2, r1, #12
	STMIA	r2, {r4-r10}
resume_r0
	ADD	r2, r0, #12
	LDMIA	r2, {r4-r10}
	LDR	r11, [r0, #8]
	LDR	sp, [r0, #4]
	LDR	r3, [r0, #0]
	LDR	lr, =rt_process_returned
	MOV	r0, #0
	MOV	pc, r3

context_kill_switch
	B	resume_r0

context_init_main
	STR	lr, [r0, #0]
	STR	sp, [r0, #4]
	STR	r11, [r0, #8]
	ADD	r2, r0, #12
	STMIA	r2, {r4-r10}
	MOV	r0, #0
	MOV	pc, lr

context_jump
	LDR	sp, [r0, #4]
	LDR	r11, [r0, #8]
	MOV	r10, #0
	LDR	r3, [r0, #0]
	LDR	lr, =rt_process_returned
	MOV	pc, r3

	END
