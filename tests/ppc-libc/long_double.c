/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A PowerPC program for the conversions of long double in libc. On 32-bit PowerPC Darwin a long double is the pair of
// doubles of the Mac OS X ABI (the sum of a high and a low double, 106 significant bits: LDBL_MANT_DIG is 106), so strtold,
// wcstold and scanf must return the number rounded to 106 bits and split into the two doubles (the high double is the sum
// rounded to double, the low double the rest), and printf must write the exact value of the sum.
//
// The expected values were computed outside Darling with Python's fractions and decimal modules: the decimal text is
// rounded to the nearest 106-bit number (ties to even), the high double is that number rounded to double and the low
// double the difference, which is exact. The printed forms are the exact sum of the two doubles rounded to 39 digits
// after the point of the exponent form, and to 30 digits of the fixed form.
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef union {
	long double ld;
	double d[2];
	uint64_t u[2];
} LD;

static const struct {
	const char* text;
	uint64_t hi, lo;
	const char* exponentForm;	// "%.39Le"
	const char* fixedForm;		// "%.30Lf", or NULL where it is too long to be worth writing
} cases[] = {
	{ "1.1", 0x3FF199999999999Aull, 0xBC9999999999999Aull,
	  "1.099999999999999999999999999999995069619e+00",
	  "1.100000000000000000000000000000" },
	{ "0.1", 0x3FB999999999999Aull, 0xBC5999999999999Aull,
	  "9.999999999999999999999999999999969185121e-02",
	  "0.100000000000000000000000000000" },
	{ "1e300", 0x7E37E43C8800759Cull, 0xFAD698FDC7ACE0CAull,
	  "1.000000000000000000000000000000000686443e+300",
	  NULL },
	{ "4.9406564584124654e-324", 0x0000000000000001ull, 0x0000000000000000ull,
	  "4.940656458412465441765687928682213723651e-324",
	  "0.000000000000000000000000000000" },
	{ "1.000000000000000000000000000001", 0x3FF0000000000000ull, 0x39B4800000000000ull,
	  "1.000000000000000000000000000001010728035e+00",
	  "1.000000000000000000000000000001" },
	{ "123456.789", 0x40FE240C9FBE76C9ull, 0xBD92F1A9FBE76C8Cull,
	  "1.234567889999999999999999999999994054639e+05",
	  "123456.788999999999999999999999999405" },
	{ "-2.5e-7", 0xBE90C6F7A0B5ED8Dull, 0xBB2B5A63F9A49C2Cull,
	  "-2.499999999999999999999999999999998446467e-07",
	  "-0.000000250000000000000000000000" },
};

static int sameDouble(double v, uint64_t bits)
{
	uint64_t u;
	memcpy(&u, &v, sizeof u);
	// a zero of either sign is the same low double
	return u == bits || (v == 0 && (bits << 1) == 0);
}

static void checkValue(const char* what, long double value, size_t index)
{
	LD x;
	x.ld = value;
	CHECK(sameDouble(x.d[0], cases[index].hi) && sameDouble(x.d[1], cases[index].lo),
		"%s(\"%s\") = %016llX %016llX, expected %016llX %016llX", what, cases[index].text,
		(unsigned long long) x.u[0], (unsigned long long) x.u[1],
		(unsigned long long) cases[index].hi, (unsigned long long) cases[index].lo);
}

static void test_parse(void)
{
	CHECK(LDBL_MANT_DIG == 106, "LDBL_MANT_DIG is %d", LDBL_MANT_DIG);
	for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
	{
		const char* text = cases[i].text;
		char* end = NULL;
		checkValue("strtold", strtold(text, &end), i);
		CHECK(end == text + strlen(text), "strtold(\"%s\") stopped at offset %ld", text, (long) (end - text));

		wchar_t wide[64];
		size_t n = mbstowcs(wide, text, 64);
		wchar_t* wend = NULL;
		checkValue("wcstold", wcstold(wide, &wend), i);
		CHECK(wend == wide + n, "wcstold(\"%s\") stopped at element %ld", text, (long) (wend - wide));

		long double scanned = 0;
		CHECK(sscanf(text, "%Lf", &scanned) == 1, "sscanf(\"%s\") did not convert", text);
		checkValue("sscanf", scanned, i);
	}
}

static void test_special(void)
{
	LD x;
	char* end;

	x.ld = strtold("inf", &end);
	CHECK(isinf(x.d[0]) && x.d[0] > 0 && x.d[1] == 0 && *end == 0, "inf: %016llX %016llX", (unsigned long long) x.u[0], (unsigned long long) x.u[1]);
	x.ld = strtold("-Infinity", &end);
	CHECK(isinf(x.d[0]) && x.d[0] < 0 && x.d[1] == 0 && *end == 0, "-Infinity: %016llX %016llX", (unsigned long long) x.u[0], (unsigned long long) x.u[1]);
	x.ld = strtold("nan", &end);
	CHECK(isnan(x.d[0]) && x.d[1] == 0 && *end == 0, "nan: %016llX %016llX", (unsigned long long) x.u[0], (unsigned long long) x.u[1]);
	x.ld = strtold("nan(0x1234)", &end);
	CHECK(isnan(x.d[0]) && *end == 0, "nan(0x1234)");
	x.ld = nanl("");
	CHECK(isnan(x.d[0]) && x.d[1] == 0, "nanl: %016llX %016llX", (unsigned long long) x.u[0], (unsigned long long) x.u[1]);

	// the text after the number, the leading space and the cases without a number
	x.ld = strtold("  2.5xyz", &end);
	CHECK(x.d[0] == 2.5 && x.d[1] == 0 && strcmp(end, "xyz") == 0, "2.5xyz: %g %g rest \"%s\"", x.d[0], x.d[1], end);
	const char* none = "xyz";
	x.ld = strtold(none, &end);
	CHECK(x.d[0] == 0 && x.d[1] == 0 && end == none, "no number");

	// a hexadecimal number is exact: 1 + 2^-100 needs both doubles
	x.ld = strtold("0x1.0000000000010p0", &end);
	CHECK(x.d[0] == 1.0 + 0x1p-48 && x.d[1] == 0 && *end == 0, "hex: %a %a", x.d[0], x.d[1]);
	x.ld = strtold("0x1.0000000000000000000000001p0", &end);
	CHECK(x.d[0] == 1.0 && x.d[1] == 0x1p-100 && *end == 0, "hex 1+2^-100: %a %a", x.d[0], x.d[1]);

	// the value out of the range of the high double
	x.ld = strtold("1e400", &end);
	CHECK(isinf(x.d[0]) && x.d[0] > 0, "1e400 is infinite");
}

static void test_print(void)
{
	char buffer[512];
	for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
	{
		LD x;
		x.u[0] = cases[i].hi;
		x.u[1] = cases[i].lo;
		snprintf(buffer, sizeof buffer, "%.39Le", x.ld);
		CHECK(strcmp(buffer, cases[i].exponentForm) == 0, "%%.39Le of \"%s\" is %s, expected %s", cases[i].text, buffer, cases[i].exponentForm);
		if (cases[i].fixedForm)
		{
			snprintf(buffer, sizeof buffer, "%.30Lf", x.ld);
			CHECK(strcmp(buffer, cases[i].fixedForm) == 0, "%%.30Lf of \"%s\" is %s, expected %s", cases[i].text, buffer, cases[i].fixedForm);
		}
	}

	LD x;
	x.d[0] = 1.1; x.d[1] = 0;
	snprintf(buffer, sizeof buffer, "%Lg", x.ld);
	CHECK(strcmp(buffer, "1.1") == 0, "%%Lg of 1.1 is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lf", (long double) 0.25);
	CHECK(strcmp(buffer, "0.250000") == 0, "%%Lf of 0.25 is %s", buffer);
	snprintf(buffer, sizeof buffer, "%.5Le", strtold("1e300", NULL));
	CHECK(strcmp(buffer, "1.00000e+300") == 0, "%%.5Le of 1e300 is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lf", strtold("inf", NULL));
	CHECK(strcmp(buffer, "inf") == 0, "%%Lf of inf is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lf", strtold("-inf", NULL));
	CHECK(strcmp(buffer, "-inf") == 0, "%%Lf of -inf is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lf", strtold("nan", NULL));
	CHECK(strcmp(buffer, "nan") == 0, "%%Lf of nan is %s", buffer);
	// the hexadecimal form shows every bit of the sum: 3, and 1 + 2^-100 which needs both doubles
	snprintf(buffer, sizeof buffer, "%La", (long double) 3.0);
	CHECK(strcmp(buffer, "0x1.8p+1") == 0, "%%La of 3 is %s", buffer);
	x.d[0] = 1.0; x.d[1] = 0x1p-100;
	snprintf(buffer, sizeof buffer, "%La", x.ld);
	CHECK(strcmp(buffer, "0x1.0000000000000000000000001p+0") == 0, "%%La of 1 + 2^-100 is %s", buffer);
	x.d[0] = -1.0; x.d[1] = 0x1p-100;
	snprintf(buffer, sizeof buffer, "%La", x.ld);
	CHECK(strcmp(buffer, "-0x1.ffffffffffffffffffffffffep-1") == 0, "%%La of -1 + 2^-100 is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lg", 0.0L);
	CHECK(strcmp(buffer, "0") == 0, "%%Lg of 0 is %s", buffer);
	snprintf(buffer, sizeof buffer, "%Lg", -0.0L);
	CHECK(strcmp(buffer, "-0") == 0, "%%Lg of -0 is %s", buffer);
}

int main(void)
{
	test_parse();
	test_special();
	test_print();
	if (failures)
		printf("%d failures\n", failures);
	else
		printf("PASS\n");
	return failures != 0;
}
