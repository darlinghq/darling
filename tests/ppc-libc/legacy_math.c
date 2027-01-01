/* Copyright (C) 2026 Lubos Dolezel */
/* __inf of libSystem's math library, which the 10.4 and older headers of <math.h> used for the macro HUGE_VAL and INFINITY, and which
   CarbonLib programs import by name (MathLib): it returns positive infinity, the same as __inff and __nan return infinity and a quiet
   NaN. Prints PASS and exits with 0, or the failed check and FAIL. */
#include <math.h>
#include <stdio.h>

extern double __inf(void);
extern float __inff(void);
extern float __nan(void);

static int failures;

static void check(int ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	double (*volatile inf)(void) = __inf;
	double d = inf();

	check(isinf(d) && d > 0, "__inf() is positive infinity");
	check(d == __inff(), "__inf() equals __inff()");
	check(isnan(__nan()), "__nan() is a NaN");
	check(-d < 0 && isinf(-d), "-__inf() is negative infinity");
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
