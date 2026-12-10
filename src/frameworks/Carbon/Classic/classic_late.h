/* SPDX-License-Identifier: GPL-3.0-only */
/* Late-bound calls of Darling's functions, for the classic layer's own sources in a program that links no framework (LaunchCFMApp,
   built with CLASSIC_LATE_BIND): the function is found by name the first time it is called, through classic_glue_import
   (classic_glue.h). The generated glue does the same for the functions it calls (tools/classic-gen --late-bind).

     CLASSIC_LATE(ret, name, (parameters with names), (the names))        a function with a result
     CLASSIC_LATE_VOID(name, (parameters with names), (the names))        a procedure

   A host test links the functions themselves, or mocks of them, and does not define CLASSIC_LATE_BIND. */
#ifndef CLASSIC_LATE_H
#define CLASSIC_LATE_H

#include "classic_glue.h"

#define CLASSIC_LATE(ret, name, params, call) \
	static ret name params \
	{ \
		static ret (*p) params; \
		if (!p) \
			p = (ret (*) params)classic_glue_import(#name); \
		return p call; \
	}

#define CLASSIC_LATE_VOID(name, params, call) \
	static void name params \
	{ \
		static void (*p) params; \
		if (!p) \
			p = (void (*) params)classic_glue_import(#name); \
		p call; \
	}

#endif
