; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Lubos Dolezel
; The entries that the thunks of cfm_records.c share. An import of the program comes to cfm_records_import_entry with its index in r11,
; and a call into the program to cfm_records_callback with the address of the transition vector of the routine of the program in r12. The
; parameter registers r3 to r10 and f1 to f13 are kept in a struct cfm_records_frame (cfm_records.h), cfm_records_enter(frame) changes the
; ones that are windows and gives the code to call, which is called with them and with sixteen words of the stack parameters after the
; eighth word; what it returned (r3, r4, f1) goes into the frame, where cfm_records_leave(frame) changes it, and is returned.
; The frame is 304 bytes: 24 of linkage, 96 of parameter area, then the struct at 120: gpr 120, index 152, vector 156, fpr 160, result 264,
; f1 272, event 280; the link register is at 296. AltiVec parameters are not kept. The text is plain (no quote marks in comments).
	.text
	.globl _cfm_records_import_entry
_cfm_records_import_entry:
	li r12, 0
	b Lcommon
	.globl _cfm_records_callback
_cfm_records_callback:
	li r11, 0
Lcommon:
	mflr r0
	stw r0, 8(r1)
	stwu r1, -304(r1)
	stw r0, 296(r1)
	stw r3, 120(r1)
	stw r4, 124(r1)
	stw r5, 128(r1)
	stw r6, 132(r1)
	stw r7, 136(r1)
	stw r8, 140(r1)
	stw r9, 144(r1)
	stw r10, 148(r1)
	stw r11, 152(r1)
	stw r12, 156(r1)
	stfd f1, 160(r1)
	stfd f2, 168(r1)
	stfd f3, 176(r1)
	stfd f4, 184(r1)
	stfd f5, 192(r1)
	stfd f6, 200(r1)
	stfd f7, 208(r1)
	stfd f8, 216(r1)
	stfd f9, 224(r1)
	stfd f10, 232(r1)
	stfd f11, 240(r1)
	stfd f12, 248(r1)
	stfd f13, 256(r1)
	; the parameters after the eighth word are at 56(r1) of the frame of the caller, 360(r1) now
	li r0, 16
	mtctr r0
	addi r11, r1, 356
	addi r12, r1, 52
Lcopy:
	lwzu r0, 4(r11)
	stwu r0, 4(r12)
	bdnz Lcopy
	addi r3, r1, 120
	bl _cfm_records_enter
	mtctr r3
	; a routine of the program takes its own table of contents from its vector
	lwz r12, 156(r1)
	cmpwi r12, 0
	beq Lload
	lwz r2, 4(r12)
Lload:
	lwz r3, 120(r1)
	lwz r4, 124(r1)
	lwz r5, 128(r1)
	lwz r6, 132(r1)
	lwz r7, 136(r1)
	lwz r8, 140(r1)
	lwz r9, 144(r1)
	lwz r10, 148(r1)
	lfd f1, 160(r1)
	lfd f2, 168(r1)
	lfd f3, 176(r1)
	lfd f4, 184(r1)
	lfd f5, 192(r1)
	lfd f6, 200(r1)
	lfd f7, 208(r1)
	lfd f8, 216(r1)
	lfd f9, 224(r1)
	lfd f10, 232(r1)
	lfd f11, 240(r1)
	lfd f12, 248(r1)
	lfd f13, 256(r1)
	bctrl
	stw r3, 264(r1)
	stw r4, 268(r1)
	stfd f1, 272(r1)
	addi r3, r1, 120
	bl _cfm_records_leave
	lwz r3, 264(r1)
	lwz r4, 268(r1)
	lfd f1, 272(r1)
	lwz r0, 296(r1)
	addi r1, r1, 304
	mtlr r0
	blr
