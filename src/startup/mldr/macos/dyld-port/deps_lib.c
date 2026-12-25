/* SPDX-License-Identifier: GPL-3.0-only */
/* One source for the test dylibs: -DFN=name -DVAL=n [-DDEP=other]: FN returns VAL plus DEP's result (a dylib calling a dylib). */
#ifdef DEP
extern long DEP(void);
#endif
long FN(void)
{
#ifdef DEP
	return VAL + DEP();
#else
	return VAL;
#endif
}
