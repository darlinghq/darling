; Copyright (C) 2026 Lubos Dolezel
;
; The vector registers for altivec.c, which is G3 code itself. A set of them is 528 bytes at a multiple of 16: v0 to v31,
; then the VSCR in the last word of a vector (struct vectors).

.text

; void vec_load(const struct vectors* set)
.globl _vec_load
.align 2
_vec_load:
	li r4, 512
	lvx v0, r3, r4
	mtvscr v0
	li r4, 0
	lvx v0, r3, r4
	li r4, 16
	lvx v1, r3, r4
	li r4, 32
	lvx v2, r3, r4
	li r4, 48
	lvx v3, r3, r4
	li r4, 64
	lvx v4, r3, r4
	li r4, 80
	lvx v5, r3, r4
	li r4, 96
	lvx v6, r3, r4
	li r4, 112
	lvx v7, r3, r4
	li r4, 128
	lvx v8, r3, r4
	li r4, 144
	lvx v9, r3, r4
	li r4, 160
	lvx v10, r3, r4
	li r4, 176
	lvx v11, r3, r4
	li r4, 192
	lvx v12, r3, r4
	li r4, 208
	lvx v13, r3, r4
	li r4, 224
	lvx v14, r3, r4
	li r4, 240
	lvx v15, r3, r4
	li r4, 256
	lvx v16, r3, r4
	li r4, 272
	lvx v17, r3, r4
	li r4, 288
	lvx v18, r3, r4
	li r4, 304
	lvx v19, r3, r4
	li r4, 320
	lvx v20, r3, r4
	li r4, 336
	lvx v21, r3, r4
	li r4, 352
	lvx v22, r3, r4
	li r4, 368
	lvx v23, r3, r4
	li r4, 384
	lvx v24, r3, r4
	li r4, 400
	lvx v25, r3, r4
	li r4, 416
	lvx v26, r3, r4
	li r4, 432
	lvx v27, r3, r4
	li r4, 448
	lvx v28, r3, r4
	li r4, 464
	lvx v29, r3, r4
	li r4, 480
	lvx v30, r3, r4
	li r4, 496
	lvx v31, r3, r4
	blr

; void vec_store(struct vectors* set)
.globl _vec_store
.align 2
_vec_store:
	li r4, 0
	stvx v0, r3, r4
	li r4, 16
	stvx v1, r3, r4
	li r4, 32
	stvx v2, r3, r4
	li r4, 48
	stvx v3, r3, r4
	li r4, 64
	stvx v4, r3, r4
	li r4, 80
	stvx v5, r3, r4
	li r4, 96
	stvx v6, r3, r4
	li r4, 112
	stvx v7, r3, r4
	li r4, 128
	stvx v8, r3, r4
	li r4, 144
	stvx v9, r3, r4
	li r4, 160
	stvx v10, r3, r4
	li r4, 176
	stvx v11, r3, r4
	li r4, 192
	stvx v12, r3, r4
	li r4, 208
	stvx v13, r3, r4
	li r4, 224
	stvx v14, r3, r4
	li r4, 240
	stvx v15, r3, r4
	li r4, 256
	stvx v16, r3, r4
	li r4, 272
	stvx v17, r3, r4
	li r4, 288
	stvx v18, r3, r4
	li r4, 304
	stvx v19, r3, r4
	li r4, 320
	stvx v20, r3, r4
	li r4, 336
	stvx v21, r3, r4
	li r4, 352
	stvx v22, r3, r4
	li r4, 368
	stvx v23, r3, r4
	li r4, 384
	stvx v24, r3, r4
	li r4, 400
	stvx v25, r3, r4
	li r4, 416
	stvx v26, r3, r4
	li r4, 432
	stvx v27, r3, r4
	li r4, 448
	stvx v28, r3, r4
	li r4, 464
	stvx v29, r3, r4
	li r4, 480
	stvx v30, r3, r4
	li r4, 496
	stvx v31, r3, r4
	mfvscr v0
	li r4, 512
	stvx v0, r3, r4
	lvx v0, 0, r3
	blr

; void vec_spin(const struct vectors* before, const volatile int* go_on, struct vectors* after)
; loads the registers, waits in a loop without any call until *go_on is not 0, and stores them
.globl _vec_spin
.align 2
_vec_spin:
	mflr r0
	stw r0, 8(r1)
	stwu r1, -64(r1)
	mr r6, r4
	bl _vec_load
Lwait:
	lwz r0, 0(r6)
	cmpwi r0, 0
	beq Lwait
	mr r3, r5
	bl _vec_store
	addi r1, r1, 64
	lwz r0, 8(r1)
	mtlr r0
	blr

; unsigned int vrsave_get(void), void vrsave_set(unsigned int)
.globl _vrsave_get
.align 2
_vrsave_get:
	mfspr r3, 256
	blr
.globl _vrsave_set
.align 2
_vrsave_set:
	mtspr 256, r3
	blr

; unsigned int stack_pointer(void)
.globl _stack_pointer
.align 2
_stack_pointer:
	mr r3, r1
	blr

.subsections_via_symbols
