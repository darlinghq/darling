/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of dyld_stub_binder alone (linked with the binder block cut out of libsystem.s): the resolver stub clobbers
 * x0-x16, x17 and q0-q7, so every register the binder must give back is checked after the jump to the target. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

void *libsystem_fast_stub_entry;
uint64_t in_regs[26], got_regs[26]; /* x0-x8 at words 0-8, 9 pad, q0-q7 at words 10-25 */
uint64_t seen[2], sp_ok, hit;
extern void run(void);

__asm__(
	".text\n.p2align 2\n"
	"_resolver:\n"
	"	adrp x9, _seen@PAGE\n	add x9, x9, _seen@PAGEOFF\n	stp x0, x1, [x9]\n"
	"	adrp x0, _target@PAGE\n	add x0, x0, _target@PAGEOFF\n"
	"	.irp n,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n	mov x\\n, #0x5a5a\n	.endr\n"
	"	.irp n,0,1,2,3,4,5,6,7\n	movi v\\n\\().16b, #0xee\n	.endr\n"
	"	ret\n"
	".p2align 2\n"
	"_target:\n"
	"	adrp x9, _got_regs@PAGE\n	add x9, x9, _got_regs@PAGEOFF\n"
	"	stp x0, x1, [x9]\n	stp x2, x3, [x9, #16]\n	stp x4, x5, [x9, #32]\n	stp x6, x7, [x9, #48]\n	str x8, [x9, #64]\n"
	"	stp q0, q1, [x9, #80]\n	stp q2, q3, [x9, #112]\n	stp q4, q5, [x9, #144]\n	stp q6, q7, [x9, #176]\n"
	"	adrp x9, _hit@PAGE\n	mov x10, #1\n	str x10, [x9, _hit@PAGEOFF]\n"
	"	ret\n"
	".p2align 2\n"
	".globl _run\n_run:\n"
	"	stp x29, x30, [sp, #-32]!\n	str x19, [sp, #16]\n	mov x19, sp\n"
	"	adrp x9, _in_regs@PAGE\n	add x9, x9, _in_regs@PAGEOFF\n"
	"	ldp q0, q1, [x9, #80]\n	ldp q2, q3, [x9, #112]\n	ldp q4, q5, [x9, #144]\n	ldp q6, q7, [x9, #176]\n"
	"	ldp x0, x1, [x9]\n	ldp x2, x3, [x9, #16]\n	ldp x4, x5, [x9, #32]\n	ldp x6, x7, [x9, #48]\n	ldr x8, [x9, #64]\n"
	"	mov x16, #0x1111\n	mov x17, #0x2222\n	stp x16, x17, [sp, #-16]!\n"
	"	adr x30, 1f\n	b dyld_stub_binder\n"
	"1:	cmp sp, x19\n	cset x9, eq\n	adrp x10, _sp_ok@PAGE\n	str x9, [x10, _sp_ok@PAGEOFF]\n"
	"	ldr x19, [sp, #16]\n	ldp x29, x30, [sp], #32\n	ret\n");
extern char resolver[] __asm__("_resolver");

int main(void)
{
	libsystem_fast_stub_entry = resolver;
	for (int i = 0; i < 26; i++) in_regs[i] = 0x0102030405060708ull * (uint64_t)(i + 1) + (uint64_t)i;
	run();
	int bad = 0;
	if (!hit) { puts("the target was not jumped to"); bad = 1; }
	if (seen[0] != 0x2222 || seen[1] != 0x1111) { printf("resolver got cache %llx offset %llx\n", (unsigned long long)seen[0], (unsigned long long)seen[1]); bad = 1; }
	if (!sp_ok) { puts("sp was not restored"); bad = 1; }
	for (int i = 0; i < 26; i++) {
		if (i == 9) continue;
		if (got_regs[i] != in_regs[i]) { printf("%s%d not restored\n", i < 9 ? "x" : "q-word ", i < 9 ? i : i - 10); bad = 1; }
	}
	puts(bad ? "FAIL" : "binder ok");
	return bad;
}
