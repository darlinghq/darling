/* Copyright (C) 2026 Lubos Dolezel
 *
 * libswiftCallKit holds no code: it re-exports CallKit. Binaries built with the Swift module reference this marker so that the
 * library stays linked. */

	.section __TEXT,__const
	.globl "__swift_FORCE_LOAD_$_swiftCallKit"
"__swift_FORCE_LOAD_$_swiftCallKit":
	.long 0
