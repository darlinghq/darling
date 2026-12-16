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

// Cases for groups-test.c. Each case function takes a struct gstate (see groups-test.c for the layout), loads
// x0-x17, x19-x28, NZCV, FPCR, FPSR and all 32 SIMD&FP registers from it, runs the instruction(s) under test and
// stores the same state back. The caller's FPCR is put back afterwards and FPSR is cleared.
//
// The stress and timing loops at the end take ordinary arguments.

	.arch armv8.6-a+crypto+sha3+fp16+lse+rdm+dotprod+bf16+i8mm
	.text

#define S_NZCV 248
#define S_FPCR 256
#define S_FPSR 264
#define S_V 272

.macro ENTER
	stp x29, x30, [sp, #-16]!
	mov x29, sp
	stp x19, x20, [sp, #-16]!
	stp x21, x22, [sp, #-16]!
	stp x23, x24, [sp, #-16]!
	stp x25, x26, [sp, #-16]!
	stp x27, x28, [sp, #-16]!
	stp d8, d9, [sp, #-16]!
	stp d10, d11, [sp, #-16]!
	stp d12, d13, [sp, #-16]!
	stp d14, d15, [sp, #-16]!
	mrs x1, fpcr
	stp x0, x1, [sp, #-16]!
	ldr x1, [x0, #S_FPCR]
	msr fpcr, x1
	ldr x1, [x0, #S_FPSR]
	msr fpsr, x1
	add x1, x0, #S_V
	ldp q0, q1, [x1], #32
	ldp q2, q3, [x1], #32
	ldp q4, q5, [x1], #32
	ldp q6, q7, [x1], #32
	ldp q8, q9, [x1], #32
	ldp q10, q11, [x1], #32
	ldp q12, q13, [x1], #32
	ldp q14, q15, [x1], #32
	ldp q16, q17, [x1], #32
	ldp q18, q19, [x1], #32
	ldp q20, q21, [x1], #32
	ldp q22, q23, [x1], #32
	ldp q24, q25, [x1], #32
	ldp q26, q27, [x1], #32
	ldp q28, q29, [x1], #32
	ldp q30, q31, [x1], #32
	ldr x1, [x0, #S_NZCV]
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
	stp x0, x1, [sp, #-16]!
	ldr x0, [sp, #16]
	ldr x1, [sp]
	str x1, [x0]
	ldr x1, [sp, #8]
	str x1, [x0, #8]
	add sp, sp, #16
	stp x2, x3, [x0, #16]
	stp x4, x5, [x0, #32]
	stp x6, x7, [x0, #48]
	stp x8, x9, [x0, #64]
	stp x10, x11, [x0, #80]
	stp x12, x13, [x0, #96]
	stp x14, x15, [x0, #112]
	stp x16, x17, [x0, #128]
	str x19, [x0, #152]
	stp x20, x21, [x0, #160]
	stp x22, x23, [x0, #176]
	stp x24, x25, [x0, #192]
	stp x26, x27, [x0, #208]
	str x28, [x0, #224]
	mrs x1, nzcv
	str x1, [x0, #S_NZCV]
	mrs x1, fpsr
	str x1, [x0, #S_FPSR]
	mrs x1, fpcr
	str x1, [x0, #S_FPCR]
	add x1, x0, #S_V
	stp q0, q1, [x1], #32
	stp q2, q3, [x1], #32
	stp q4, q5, [x1], #32
	stp q6, q7, [x1], #32
	stp q8, q9, [x1], #32
	stp q10, q11, [x1], #32
	stp q12, q13, [x1], #32
	stp q14, q15, [x1], #32
	stp q16, q17, [x1], #32
	stp q18, q19, [x1], #32
	stp q20, q21, [x1], #32
	stp q22, q23, [x1], #32
	stp q24, q25, [x1], #32
	stp q26, q27, [x1], #32
	stp q28, q29, [x1], #32
	stp q30, q31, [x1], #32
	ldp x0, x1, [sp], #16
	msr fpcr, x1
	msr fpsr, xzr
	ldp d14, d15, [sp], #16
	ldp d12, d13, [sp], #16
	ldp d10, d11, [sp], #16
	ldp d8, d9, [sp], #16
	ldp x27, x28, [sp], #16
	ldp x25, x26, [sp], #16
	ldp x23, x24, [sp], #16
	ldp x21, x22, [sp], #16
	ldp x19, x20, [sp], #16
	ldp x29, x30, [sp], #16
	ret
.endm

// one instruction at _site_<name>
.macro CASE name, insn:vararg
	.globl _case_\name
	.p2align 2
_case_\name:
	ENTER
	.globl _site_\name
_site_\name:
	\insn
	LEAVE
.endm

// FEAT_FP16 (FADD and FCVTZS/SCVTF are emulated on every fault, FNEG is patched)
CASE fadd_h, fadd h0, h1, h2
CASE fadd_4h, fadd v3.4h, v4.4h, v5.4h
CASE fneg_h, fneg h6, h7
CASE fcvtzs_w_h, fcvtzs w0, h1
CASE scvtf_h_w, scvtf h2, w3
// FEAT_JSCVT, FEAT_FRINTTS, FEAT_FCMA, FEAT_BF16
CASE fjcvtzs, fjcvtzs w4, d5
CASE frint32z_d, frint32z d6, d7
CASE frint32x_s, frint32x s8, s9
CASE frint64z_d, frint64z d10, d11
CASE fcadd_90, fcadd v12.4s, v13.4s, v14.4s, #90
CASE fcmla_0, fcmla v15.4s, v16.4s, v17.4s, #0
CASE bfcvt, bfcvt h18, s19
CASE bfmlalb, bfmlalb v20.4s, v21.8h, v22.8h
// FEAT_AES (emulated), FEAT_SHA1 (SHA1H is patched)
CASE aese, aese v23.16b, v24.16b
CASE sha1h, sha1h s25, s26
// FEAT_DotProd, FEAT_RDM (patched, through stubs that use SIMD scratch registers)
CASE sdot, sdot v27.4s, v28.16b, v29.16b
CASE sqrdmlah, sqrdmlah v30.8h, v31.8h, v0.8h
// FEAT_LSE (patched to exclusive loops)
CASE casal_x, casal x5, x6, [x7]
CASE ldaddal_w, ldaddal w8, w9, [x10]
CASE caspal, caspal x12, x13, x14, x15, [x16]
// FEAT_PAuth (non-hint forms)
CASE pacia, pacia x1, x2
CASE pacga, pacga x3, x4, x5
CASE ldraa, ldraa x6, [x7, #16]
CASE xpaci, xpaci x8

// AES-128 encryption of one block: v0 the block, v1-v11 the round keys
	.globl _case_aes128
	.p2align 2
_case_aes128:
	ENTER
	aese v0.16b, v1.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v2.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v3.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v4.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v5.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v6.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v7.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v8.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v9.16b
	aesmc v0.16b, v0.16b
	aese v0.16b, v10.16b
	eor v0.16b, v0.16b, v11.16b
	LEAVE

// AES-128 decryption of one block: v0 the block, v1-v11 the round keys of the encryption (v12-v20 get the
// InvMixColumns of round keys 1-9)
	.globl _case_aes128_dec
	.p2align 2
_case_aes128_dec:
	ENTER
	aesimc v12.16b, v2.16b
	aesimc v13.16b, v3.16b
	aesimc v14.16b, v4.16b
	aesimc v15.16b, v5.16b
	aesimc v16.16b, v6.16b
	aesimc v17.16b, v7.16b
	aesimc v18.16b, v8.16b
	aesimc v19.16b, v9.16b
	aesimc v20.16b, v10.16b
	aesd v0.16b, v11.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v20.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v19.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v18.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v17.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v16.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v15.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v14.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v13.16b
	aesimc v0.16b, v0.16b
	aesd v0.16b, v12.16b
	eor v0.16b, v0.16b, v1.16b
	LEAVE

// SHA-256 of one 64-byte block: v0, v1 the hash value (a-d, e-h), v2-v5 the message words W0-W15, v8, v9 a copy
// of v0, v1, v16-v31 the round constants. v6 and v7 are scratch.
.macro SHA256_QUAD wq, w1, w2, w3, k, sched
	add v6.4s, \wq\().4s, \k\().4s
	.if \sched
	sha256su0 \wq\().4s, \w1\().4s
	sha256su1 \wq\().4s, \w2\().4s, \w3\().4s
	.endif
	mov v7.16b, v0.16b
	sha256h q0, q1, v6.4s
	sha256h2 q1, q7, v6.4s
.endm

	.globl _case_sha256
	.p2align 2
_case_sha256:
	ENTER
	SHA256_QUAD v2, v3, v4, v5, v16, 1
	SHA256_QUAD v3, v4, v5, v2, v17, 1
	SHA256_QUAD v4, v5, v2, v3, v18, 1
	SHA256_QUAD v5, v2, v3, v4, v19, 1
	SHA256_QUAD v2, v3, v4, v5, v20, 1
	SHA256_QUAD v3, v4, v5, v2, v21, 1
	SHA256_QUAD v4, v5, v2, v3, v22, 1
	SHA256_QUAD v5, v2, v3, v4, v23, 1
	SHA256_QUAD v2, v3, v4, v5, v24, 1
	SHA256_QUAD v3, v4, v5, v2, v25, 1
	SHA256_QUAD v4, v5, v2, v3, v26, 1
	SHA256_QUAD v5, v2, v3, v4, v27, 1
	SHA256_QUAD v2, v3, v4, v5, v28, 0
	SHA256_QUAD v3, v4, v5, v2, v29, 0
	SHA256_QUAD v4, v5, v2, v3, v30, 0
	SHA256_QUAD v5, v2, v3, v4, v31, 0
	add v0.4s, v0.4s, v8.4s
	add v1.4s, v1.4s, v9.4s
	LEAVE

// ---- LSE stress loops ------------------------------------------------------------------------------------------

// void stress_ldaddal(uint64_t* counter, long n): *counter += 1, n times
	.globl _stress_ldaddal
	.p2align 2
_stress_ldaddal:
	mov x2, #1
1:	ldaddal x2, x3, [x0]
	subs x1, x1, #1
	b.ne 1b
	ret

// void stress_casal(uint64_t* counter, long n): *counter += 1 by compare-and-swap, n times
	.globl _stress_casal
	.p2align 2
_stress_casal:
	ldr x2, [x0]
1:	add x3, x2, #1
	mov x4, x2
	casal x4, x3, [x0]
	cmp x4, x2
	mov x2, x4
	b.ne 1b
	add x2, x2, #1
	subs x1, x1, #1
	b.ne 1b
	ret

// void stress_swpal(uint32_t* lock, uint64_t* counter, long n): a SWPAL spinlock around a plain increment
	.globl _stress_swpal
	.p2align 2
_stress_swpal:
	mov w3, #1
1:	swpal w3, w4, [x0]
	cbnz w4, 1b
	ldr x5, [x1]
	add x5, x5, #1
	str x5, [x1]
	stlr wzr, [x0]
	subs x2, x2, #1
	b.ne 1b
	ret

// void stress_caspal(uint64_t pair[2], long n): adds 1 to both halves at once, n times
	.globl _stress_caspal
	.p2align 2
_stress_caspal:
	ldp x2, x3, [x0]
1:	add x4, x2, #1
	add x5, x3, #1
	mov x6, x2
	mov x7, x3
	caspal x2, x3, x4, x5, [x0]
	cmp x2, x6
	ccmp x3, x7, #0, eq
	b.ne 1b
	add x2, x2, #1
	add x3, x3, #1
	subs x1, x1, #1
	b.ne 1b
	ret

// long stress_casp_read(uint64_t pair[2], long n): reads the pair n times with a CASP whose compare fails (the
// halves are never all ones); returns how many reads saw two different halves
	.globl _stress_casp_read
	.p2align 2
_stress_casp_read:
	mov x8, #0
1:	mov x2, #-1
	mov x3, #-1
	mov x4, #-1
	mov x5, #-1
	casp x2, x3, x4, x5, [x0]
	cmp x2, x3
	cinc x8, x8, ne
	subs x1, x1, #1
	b.ne 1b
	mov x0, x8
	ret

// ---- timing loops ----------------------------------------------------------------------------------------------

// void bench_fadd_h(long n): n FADD (half), an entry that is emulated on every fault
	.globl _bench_fadd_h
	.p2align 2
_bench_fadd_h:
	movi v0.2d, #0
	movi v1.2d, #0
1:	fadd h0, h0, h1
	subs x0, x0, #1
	b.ne 1b
	ret

// void bench_fadd_s(long n): the same loop with FADD (single), which the host has
	.globl _bench_fadd_s
	.p2align 2
_bench_fadd_s:
	movi v0.2d, #0
	movi v1.2d, #0
1:	fadd s0, s0, s1
	subs x0, x0, #1
	b.ne 1b
	ret

// void bench_sdot(long n): n SDOT, an entry that is patched to a stub
	.globl _bench_sdot
	.p2align 2
_bench_sdot:
	movi v0.2d, #0
	movi v1.2d, #0
	movi v2.2d, #0
1:	sdot v0.4s, v1.16b, v2.16b
	subs x0, x0, #1
	b.ne 1b
	ret
