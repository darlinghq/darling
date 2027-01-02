/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mach-O functions that take a procedure pointer, which a PEF caller gives as the address of a transition vector
   (cfm_adapt.h). One row per function and library: CFM_ADAPT(CFM library, function, index of the parameter that holds the procedure
   pointer, what else it may hold). The index counts from 0 and is the one of cfm_callbacks.inc; tests/ppc-cfm/coverage
   reads this file too, so that a parameter with a row counts as covered. The index is also the register, r3 plus the index,
   which holds while every parameter before it is a word (a double or a 64-bit one before it would shift it), and it must be
   below CFM_BRIDGE_ARGS (cfm_adapt.c checks). A function with two such parameters is not served: it stays refused
   (cfm_resolve.h). */
CFM_ADAPT(StdCLib, qsort, 3, CFM_ADAPT_PLAIN)
CFM_ADAPT(StdCLib, bsearch, 4, CFM_ADAPT_PLAIN)
CFM_ADAPT(StdCLib, atexit, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(StdCLib, signal, 1, CFM_ADAPT_SIGNAL_VALUES)
CFM_ADAPT(CarbonLib, MPCreateTask, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(ThreadsLib, NewThread, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, NewThread, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(ThreadsLib, SetThreadScheduler, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(ThreadsLib, SetThreadSwitcher, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(ThreadsLib, SetThreadTerminator, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, SetThreadScheduler, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, SetThreadSwitcher, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, SetThreadTerminator, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, ATSFontApplyFunction, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, ATSFontFamilyApplyFunction, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, SetPortCustomXFerProc, 1, CFM_ADAPT_PLAIN)
CFM_ADAPT(CarbonLib, LMSetLvl2DT, 0, CFM_ADAPT_STORE_ADDRESS)
CFM_ADAPT(CarbonLib, MPRemoteCallCFM, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(MPLibrary, MPCreateTask, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(MPLibrary, MPRemoteCall, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(MPLibrary, MPRemoteCallCFM, 0, CFM_ADAPT_PLAIN)
CFM_ADAPT(NSLPPCLib, NSLNewThread, 1, CFM_ADAPT_PLAIN)
