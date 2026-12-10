// Copyright (C) 2026 Lubos Dolezel
//
// A program that links against Carbon alone and uses the symbols of the Numerics interface of fp.h that Carbon re-exports from
// CarbonCore: the constant pi (a program that references it fails to load without the symbol, "Symbol not found: _pi"), the
// calls compound, annuity, randomx, relation, relationl, the extended format and the long double decimal conversions. It
// must load, and the values must be those of the contract (see carboncore_fp.c for the full tables).
#if defined(__ppc__)
#include <CarbonCore/CarbonCore.h>
#else
#include <Carbon/Carbon.h>
#endif
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

	CHECK((double) pi == M_PI);

	double x = 1;
	CHECK(randomx(&x) == 16807);
	CHECK(compound(0.5, 2) == 2.25);
	CHECK(annuity(0.0, 7) == 7);
	CHECK(relation(1, 2) == LESSTHAN && relation(2, 1) == GREATERTHAN && relation(2, 2) == EQUALTO);
	CHECK(relationl(1.0L, (long double) NAN) == UNORDERED);

	extended80 e;
	long double one = 1.0L, back = 0;
	ldtox80(&one, &e);
	x80told(&e, &back);
	CHECK(back == 1.0L);

	decform f = { FLOATDECIMAL, 0, 5 };
	decimal d;
	memset(&d, 0, sizeof d);
	num2decl(&f, 1234.5L, &d);
	CHECK(dec2numl(&d) == 1234.5L);

	if (failures)
	{
		printf("FAIL carbon_numerics_link\n");
		return 1;
	}
	printf("PASS carbon_numerics_link\n");
	return 0;
}
