| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture report1: it calls a trap and then ends on something nothing handles, a line-F word (a 68040 CPUSHA,
| which the default 68030 does not have) or, built with UNSERVED=1, a trap without a routine (_SlotManager). The registers hold
| values that run.sh looks for in the report.
	.include "report1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	move.l #0xCAFEF00D,d3
	move.l #0x12345678,a3
	.ifne UNSERVED
	.word _SlotManager
	.else
	.word 0xF4F8
	.endif
	.word 0x4E71
