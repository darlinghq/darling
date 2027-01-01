# SPDX-License-Identifier: GPL-3.0-only
# Appended to the i386 classic test guests (library and programs). A guest that finds a bound or slid value wrong calls _classic_report BEFORE it
# uses the value: 4(%esp) = a text in which each '@' is replaced by 8 hex digits (the first by 8(%esp), the second by 12(%esp)). It writes the line
# and ends the guest with status 0, so that the run fails with a line of its own and the crash never comes. Raw syscalls only: it must not depend
# on a binding, a relocation or a stub, since those are what the defect may break. Addresses of the texts are taken from the pc.
.text
_classic_report:
	mov 4(%esp), %esi
	mov 8(%esp), %eax
	mov 12(%esp), %edx
	sub $160, %esp
	mov %esp, %edi
	mov %esp, %ebx
Lcr_next:
	movzbl (%esi), %ecx
	inc %esi
	test %ecx, %ecx
	jz Lcr_done
	cmp $64, %ecx
	jne Lcr_copy
	mov $8, %ebp
Lcr_hex:
	rol $4, %eax
	mov %eax, %ecx
	and $15, %ecx
	add $48, %ecx
	cmp $57, %ecx
	jle Lcr_dig
	add $39, %ecx
Lcr_dig:
	mov %cl, (%edi)
	inc %edi
	dec %ebp
	jnz Lcr_hex
	mov %edx, %eax
	jmp Lcr_next
Lcr_copy:
	mov %cl, (%edi)
	inc %edi
	jmp Lcr_next
Lcr_done:
	sub %ebx, %edi
	push %edi
	push %ebx
	push $1
	push %eax
	mov $4, %eax
	int $0x80
	push $0
	push %eax
	mov $1, %eax
	int $0x80
	hlt
