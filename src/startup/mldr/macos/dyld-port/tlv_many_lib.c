/* SPDX-License-Identifier: GPL-3.0-only */
/* One of many dylibs with a thread-local variable: compiled with -DFN=name -DVAL=n. */
__thread int mv = VAL;
int FN(void) { return mv; }
