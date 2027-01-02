/* SPDX-License-Identifier: GPL-3.0-only */
/* Position-independent indirect import thunks for libdarling-m68k.dylib. */
/* Avoids lazy stub-binder references rejected by the 10.5 PowerPC dyld. */
	.text
	.align 2
	.private_extern _darling_imp_fprintf
	.globl _darling_imp_fprintf
_darling_imp_fprintf:
	mflr r0
	bcl 20, 31, Lpb_fprintf
Lpb_fprintf:
	mflr r12
	mtlr r0
	addis r12, r12, ha16(Lword_fprintf - Lpb_fprintf)
	lwz r12, lo16(Lword_fprintf - Lpb_fprintf)(r12)
	mtctr r12
	bctr

	.align 2
	.private_extern _darling_imp_getenv
	.globl _darling_imp_getenv
_darling_imp_getenv:
	mflr r0
	bcl 20, 31, Lpb_getenv
Lpb_getenv:
	mflr r12
	mtlr r0
	addis r12, r12, ha16(Lword_getenv - Lpb_getenv)
	lwz r12, lo16(Lword_getenv - Lpb_getenv)(r12)
	mtctr r12
	bctr

	.align 2
	.private_extern _darling_imp_localtime_r
	.globl _darling_imp_localtime_r
_darling_imp_localtime_r:
	mflr r0
	bcl 20, 31, Lpb_localtime_r
Lpb_localtime_r:
	mflr r12
	mtlr r0
	addis r12, r12, ha16(Lword_localtime_r - Lpb_localtime_r)
	lwz r12, lo16(Lword_localtime_r - Lpb_localtime_r)(r12)
	mtctr r12
	bctr

	.align 2
	.private_extern _darling_imp_strtoul
	.globl _darling_imp_strtoul
_darling_imp_strtoul:
	mflr r0
	bcl 20, 31, Lpb_strtoul
Lpb_strtoul:
	mflr r12
	mtlr r0
	addis r12, r12, ha16(Lword_strtoul - Lpb_strtoul)
	lwz r12, lo16(Lword_strtoul - Lpb_strtoul)(r12)
	mtctr r12
	bctr

	.align 2
	.private_extern _darling_imp_time
	.globl _darling_imp_time
_darling_imp_time:
	mflr r0
	bcl 20, 31, Lpb_time
Lpb_time:
	mflr r12
	mtlr r0
	addis r12, r12, ha16(Lword_time - Lpb_time)
	lwz r12, lo16(Lword_time - Lpb_time)(r12)
	mtctr r12
	bctr

	.data
	.align 2
Lword_fprintf:
	.long _fprintf
Lword_getenv:
	.long _getenv
Lword_localtime_r:
	.long _localtime_r
Lword_strtoul:
	.long _strtoul
Lword_time:
	.long _time
