/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// One function per case: it loads x0-x17, x19-x28 and NZCV from a struct insn_state (insn-test.c), fills a
// 256-byte area at SP and the 128-byte red zone below SP from it, runs the one instruction under test, and stores
// everything back, so that the C side can compare the whole state with what the instruction should have done.
// The instruction's address is exported as _site_<name>.

	.arch armv8.4-a
	.text

#define STATE_NZCV 248
#define STATE_STACK 256
#define STATE_REDZONE 512
#define AREA 256

.macro ENTER
	stp x29, x30, [sp, #-16]!
	mov x29, sp
	stp x19, x20, [sp, #-16]!
	stp x21, x22, [sp, #-16]!
	stp x23, x24, [sp, #-16]!
	stp x25, x26, [sp, #-16]!
	stp x27, x28, [sp, #-16]!
	sub sp, sp, #(AREA + 16)
	str x0, [sp, #AREA]
	add x1, x0, #STATE_STACK
	mov x2, sp
	mov x3, #AREA
1:	ldr x4, [x1], #8
	str x4, [x2], #8
	subs x3, x3, #8
	b.ne 1b
	add x1, x0, #STATE_REDZONE
	sub x2, sp, #128
	mov x3, #128
2:	ldr x4, [x1], #8
	str x4, [x2], #8
	subs x3, x3, #8
	b.ne 2b
	ldr x1, [x0, #STATE_NZCV]
	msr nzcv, x1
	ldp x1, x2, [x0, #8]
	ldp x3, x4, [x0, #24]
	ldp x5, x6, [x0, #40]
	ldp x7, x8, [x0, #56]
	ldp x9, x10, [x0, #72]
	ldp x11, x12, [x0, #88]
	ldp x13, x14, [x0, #104]
	ldp x15, x16, [x0, #120]
	ldr x17, [x0, #136]
	ldp x19, x20, [x0, #152]
	ldp x21, x22, [x0, #168]
	ldp x23, x24, [x0, #184]
	ldp x25, x26, [x0, #200]
	ldp x27, x28, [x0, #216]
	ldr x0, [x0]
.endm

.macro LEAVE
	str x1, [sp, #(AREA + 8)]
	ldr x1, [sp, #AREA]
	str x0, [x1]
	mrs x0, nzcv
	str x0, [x1, #STATE_NZCV]
	stp x2, x3, [x1, #16]
	stp x4, x5, [x1, #32]
	stp x6, x7, [x1, #48]
	stp x8, x9, [x1, #64]
	stp x10, x11, [x1, #80]
	stp x12, x13, [x1, #96]
	stp x14, x15, [x1, #112]
	stp x16, x17, [x1, #128]
	stp x19, x20, [x1, #152]
	stp x21, x22, [x1, #168]
	stp x23, x24, [x1, #184]
	stp x25, x26, [x1, #200]
	stp x27, x28, [x1, #216]
	ldr x0, [sp, #(AREA + 8)]
	str x0, [x1, #8]
	sub x2, sp, #128
	add x3, x1, #STATE_REDZONE
	mov x4, #128
3:	ldr x5, [x2], #8
	str x5, [x3], #8
	subs x4, x4, #8
	b.ne 3b
	mov x2, sp
	add x3, x1, #STATE_STACK
	mov x4, #AREA
4:	ldr x5, [x2], #8
	str x5, [x3], #8
	subs x4, x4, #8
	b.ne 4b
	add sp, sp, #(AREA + 16)
	ldp x27, x28, [sp], #16
	ldp x25, x26, [sp], #16
	ldp x23, x24, [sp], #16
	ldp x21, x22, [sp], #16
	ldp x19, x20, [sp], #16
	ldp x29, x30, [sp], #16
	ret
.endm

.macro CASE name, insn:vararg
	.globl _case_\name
	.globl _site_\name
	.p2align 4
_case_\name:
	ENTER
_site_\name:
	\insn
	LEAVE
.endm

// FEAT_LRCPC
CASE ldaprb_w0_x1,        ldaprb w0, [x1]
CASE ldaprh_w5_x7,        ldaprh w5, [x7]
CASE ldapr_w9_x9,         ldapr w9, [x9]
CASE ldapr_x20_x2,        ldapr x20, [x2]
CASE ldapr_x17_sp,        ldapr x17, [sp]
CASE ldaprb_wzr_x3,       ldaprb wzr, [x3]
CASE ldaprh_w16_sp,       ldaprh w16, [sp]

// FEAT_LRCPC2 loads
CASE ldapurb_w4_x3_m5,    ldapurb w4, [x3, #-5]
CASE ldapurb_w4_x3_255,   ldapurb w4, [x3, #255]
CASE ldapurh_w10_x10_m2,  ldapurh w10, [x10, #-2]
CASE ldapur_w11_x12_4,    ldapur w11, [x12, #4]
CASE ldapur_x13_x14_m256, ldapur x13, [x14, #-256]
CASE ldapur_x15_sp_16,    ldapur x15, [sp, #16]
CASE ldapur_x15_sp_m8,    ldapur x15, [sp, #-8]
CASE ldapur_w0_x1_0,      ldapur w0, [x1]
CASE ldapursb_w2_x3_1,    ldapursb w2, [x3, #1]
CASE ldapursb_x2_x3_m1,   ldapursb x2, [x3, #-1]
CASE ldapursb_x6_x6_3,    ldapursb x6, [x6, #3]
CASE ldapursh_w7_x8_m2,   ldapursh w7, [x8, #-2]
CASE ldapursh_x9_sp_2,    ldapursh x9, [sp, #2]
CASE ldapursw_x10_x11_4,  ldapursw x10, [x11, #4]
CASE ldapursw_x12_x12_m4, ldapursw x12, [x12, #-4]
CASE ldapursb_w24_x25_0,  ldapursb w24, [x25]
CASE ldapur_xzr_x3_8,     ldapur xzr, [x3, #8]
CASE ldapurb_wzr_sp_m16,  ldapurb wzr, [sp, #-16]
CASE ldapur_x16_x17_m16,  ldapur x16, [x17, #-16]
CASE ldapur_w17_sp_m128,  ldapur w17, [sp, #-128]

// FEAT_LRCPC2 stores
CASE stlurb_w0_x1_1,      stlurb w0, [x1, #1]
CASE stlurh_w2_x3_m2,     stlurh w2, [x3, #-2]
CASE stlur_w4_x5_8,       stlur w4, [x5, #8]
CASE stlur_x6_x7_m256,    stlur x6, [x7, #-256]
CASE stlur_x8_sp_24,      stlur x8, [sp, #24]
CASE stlur_x9_sp_m8,      stlur x9, [sp, #-8]
CASE stlur_xzr_x10_8,     stlur xzr, [x10, #8]
CASE stlur_x3_x3_8,       stlur x3, [x3, #8]
CASE stlur_w16_x17_4,     stlur w16, [x17, #4]
CASE stlurb_w17_x16_m1,   stlurb w17, [x16, #-1]
CASE stlur_x11_x12_0,     stlur x11, [x12]
CASE stlurh_wzr_sp_m2,    stlurh wzr, [sp, #-2]
CASE stlur_w9_x9_m4,      stlur w9, [x9, #-4]

// sites that only the threads test runs, so that its threads fault on them together
CASE mt_ldapurb_w4_x3_m5, ldapurb w4, [x3, #-5]
CASE mt_ldaprh_w5_x7,     ldaprh w5, [x7]
CASE mt_stlur_x6_x7_8,    stlur x6, [x7, #8]
CASE mt_ldapursw_x1_sp_m4, ldapursw x1, [sp, #-4]
