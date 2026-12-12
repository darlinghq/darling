// Copyright (C) 2026 Lubos Dolezel
//
// The numerics of fp.h in CarbonCore that sit next to the decimal conversions tested by carboncore_decimal.c: the constant pi,
// relation and relationl, the financial functions compound and annuity, the generator randomx, the extended format calls
// ldtox80 and x80told (with dtox80 and x80tod) and the long double forms of the decimal conversions, num2decl and dec2numl.
// The contract is that of Inside Macintosh: PowerPC Numerics (chapter 10, "Transcendental Functions"): the tables of special
// cases for relation, compound and annuity, and the iteration of randomx. The values of compound and annuity are computed
// with 80 decimal digits from the exact values of the arguments; the long double decimal expectations are those of the
// exact 64-bit significand values of 1/3, pi and 1/10. randomx is checked with the published values of the "minimal standard"
// generator of Park and Miller (1988), whose seed 1 gives 1043618065 after 10000 steps. Built for x86_64, i386 and ppc.
#if defined(__ppc__)
#include <CarbonCore/CarbonCore.h>
#else
#include <CoreServices/CoreServices.h>
#endif
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double fromBits(uint64_t u) { double v; memcpy(&v, &u, sizeof v); return v; }
static uint64_t toBits(double v) { uint64_t u; memcpy(&u, &v, sizeof u); return u; }

// the distance in units in the last place between two finite doubles of the same sign
static int64_t ulps(double a, double b)
{
	int64_t d = (int64_t) toBits(a) - (int64_t) toBits(b);
	return d < 0 ? -d : d;
}

static int isNaN(double v) { return v != v; }
static int isInf(double v) { return v == v && v - v != v - v; }

static void test_pi(void)
{
	// pi is the double closest to the number pi, which is the value of M_PI
	CHECK(toBits((double) pi) == 0x400921FB54442D18ull);
	CHECK((double) pi == M_PI);
	const double_t* p = &pi;
	CHECK(*p == pi);
}

static void test_relation(void)
{
	double nan1 = fromBits(0x7FF8000000000000ull);
	double inf = fromBits(0x7FF0000000000000ull);

	CHECK(relation(2, 1) == GREATERTHAN);
	CHECK(relation(1, 2) == LESSTHAN);
	CHECK(relation(3, 3) == EQUALTO);
	CHECK(relation(-1, -2) == GREATERTHAN);
	// the values of the enumeration
	CHECK(GREATERTHAN == 0 && LESSTHAN == 1 && EQUALTO == 2 && UNORDERED == 3);
	// zeros of either sign are equal and compare with the others by the sign of the other
	CHECK(relation(0.0, -0.0) == EQUALTO);
	CHECK(relation(-0.0, 0.0) == EQUALTO);
	CHECK(relation(0.0, 5) == LESSTHAN && relation(0.0, -5) == GREATERTHAN);
	CHECK(relation(5, -0.0) == GREATERTHAN && relation(-5, -0.0) == LESSTHAN);
	// infinities
	CHECK(relation(inf, 1e308) == GREATERTHAN);
	CHECK(relation(1e308, inf) == LESSTHAN);
	CHECK(relation(-inf, -1e308) == LESSTHAN);
	CHECK(relation(-1e308, -inf) == GREATERTHAN);
	CHECK(relation(inf, inf) == EQUALTO && relation(-inf, -inf) == EQUALTO);
	CHECK(relation(inf, -inf) == GREATERTHAN);
	// a NaN on either side is unordered, also against itself
	CHECK(relation(nan1, 1) == UNORDERED);
	CHECK(relation(1, nan1) == UNORDERED);
	CHECK(relation(nan1, nan1) == UNORDERED);
	CHECK(relation(nan1, inf) == UNORDERED);

	CHECK(relationl(2.0L, 1.0L) == GREATERTHAN);
	CHECK(relationl(1.0L, 2.0L) == LESSTHAN);
	CHECK(relationl(1.5L, 1.5L) == EQUALTO);
	CHECK(relationl((long double) nan1, 1.0L) == UNORDERED);
	CHECK(relationl(1.0L, (long double) nan1) == UNORDERED);
#if __LDBL_MANT_DIG__ == 64
	// two numbers that differ below the precision of a double
	CHECK(relationl(1.0L + 0x1p-60L, 1.0L) == GREATERTHAN);
#endif
}

struct FinCase { uint64_t r, n, expected; };

static const struct FinCase kCompound[] = {
	{ 0x3fa999999999999aull, 0x4024000000000000ull, 0x3ffa0ff3cfea3a50ull }, // (0.05, 10)
	{ 0x3f847ae147ae147bull, 0x4028000000000000ull, 0x3ff20779aecbb247ull }, // (0.01, 12)
	{ 0x3ddb7cdfd9d7bdbbull, 0x4202a05f20000000ull, 0x4005bf0a8b0fabe6ull }, // (1e-10, 1e10)
	{ 0x3fe0000000000000ull, 0x400c000000000000ull, 0x401088b7e0e7b3ffull }, // (0.5, 3.5)
	{ 0xbfe0000000000000ull, 0x4000000000000000ull, 0x3fd0000000000000ull }, // (-0.5, 2)
	{ 0x3cd203af9ee75616ull, 0x430c6bf526340000ull, 0x4005bf0a8b145767ull }, // (1e-15, 1e15)
	{ 0x4000000000000000ull, 0xc008000000000000ull, 0x3fa2f684bda12f68ull }, // (2, -3)
	{ 0x3fb1eb851eb851ecull, 0x3fd0000000000000ull, 0x3ff045df28f00330ull }, // (0.07, 0.25)
	{ 0x3f50624dd2f1a9fcull, 0x4076800000000000ull, 0x3ff6eddc7f32ae27ull }, // (0.001, 360)
	{ 0x3fb999999999999aull, 0x4059000000000000ull, 0x40caea4e6126bb5cull }, // (0.1, 100)
};

static const struct FinCase kAnnuity[] = {
	{ 0x3f847ae147ae147bull, 0x4028000000000000ull, 0x4026829983bd2027ull }, // (0.01, 12)
	{ 0x3f747ae147ae147bull, 0x4076800000000000ull, 0x4064d954e7b4c3f0ull }, // (0.005, 360)
	{ 0x3d719799812dea11ull, 0x4059000000000000ull, 0x4058fffffffa93deull }, // (1e-12, 100)
	{ 0x3fb47ae147ae147bull, 0xc014000000000000ull, 0xc01777663df78761ull }, // (0.08, -5)
	{ 0x3fb999999999999aull, 0x3fe0000000000000ull, 0x3fddc8b07b13a5d6ull }, // (0.1, 0.5)
	{ 0xbfe0000000000000ull, 0x4010000000000000ull, 0x403e000000000000ull }, // (-0.5, 4)
	{ 0x3f9eb851eb851eb8ull, 0x3ff0000000000000ull, 0x3fef1165e7254814ull }, // (0.03, 1)
	{ 0x3eb0c6f7a0b5ed8dull, 0x412e848000000000ull, 0x41234a70bff17090ull }, // (1e-6, 1e6)
	{ 0x4000000000000000ull, 0x4004000000000000ull, 0x3fddf27ba2effa52ull }, // (2, 2.5)
};

static void test_financial(void)
{
	const double nan1 = fromBits(0x7FF8000000000000ull);
	const double inf = fromBits(0x7FF0000000000000ull);

	for (unsigned i = 0; i < sizeof kCompound / sizeof kCompound[0]; i++)
	{
		double got = compound(fromBits(kCompound[i].r), fromBits(kCompound[i].n));
		double want = fromBits(kCompound[i].expected);
		if (ulps(got, want) > 2)
			printf("compound case %u: got %a want %a\n", i, got, want);
		CHECK(ulps(got, want) <= 2);
	}
	for (unsigned i = 0; i < sizeof kAnnuity / sizeof kAnnuity[0]; i++)
	{
		double got = annuity(fromBits(kAnnuity[i].r), fromBits(kAnnuity[i].n));
		double want = fromBits(kAnnuity[i].expected);
		if (ulps(got, want) > 2)
			printf("annuity case %u: got %a want %a\n", i, got, want);
		CHECK(ulps(got, want) <= 2);
	}

	// exact cases: 1.5 squared, and 1.5 to the power -2 is 4/9
	CHECK(compound(0.5, 2) == 2.25);
	CHECK(ulps(compound(0.5, -2), 4.0 / 9.0) <= 1);
	// the payment factor of a 30 year loan at 6 percent a year paid monthly: the present value of one payment per month
	double factor = annuity(0.005, 360);
	CHECK(factor > 166.79161 && factor < 166.79162);
	// the future value formula of the book: compound(r, n) * annuity(r, n) = ((1 + r)^n - 1) / r
	CHECK(ulps(compound(0.01, 12) * annuity(0.01, 12), (compound(0.01, 12) - 1) / 0.01) <= 4);

	// special cases of the tables (relation to the book's chapter 10): compound
	CHECK(compound(0.0, 5) == 1 && compound(-0.0, 5) == 1 && compound(0.3, 0.0) == 1 && compound(0.3, -0.0) == 1);
	CHECK(compound(-1, 3) == 0);
	CHECK(compound(-1, -1) == inf);
	CHECK(isNaN(compound(-2, 12)));
	CHECK(isNaN(compound(0, inf)) && isNaN(compound(-0.0, -inf)));
	CHECK(isNaN(compound(nan1, 3)) && isNaN(compound(3, nan1)) && isNaN(compound(nan1, nan1)));
	CHECK(compound(inf, 2) == inf && compound(inf, -2) == 0);
	CHECK(isNaN(compound(-inf, 2)));
	CHECK(compound(0.5, inf) == inf && compound(0.5, -inf) == 0);
	// annuity
	CHECK(annuity(0.0, 7) == 7 && annuity(-0.0, 7) == 7);
	CHECK(annuity(0.1, 0.0) == 0 && annuity(0.1, -0.0) == 0);
	CHECK(annuity(-1, 5) == inf);
	CHECK(annuity(-1, -5) == -1);
	CHECK(isNaN(annuity(-2, -2)));
	CHECK(isNaN(annuity(nan1, 3)) && isNaN(annuity(3, nan1)));
	CHECK(annuity(inf, 2) == 0 && annuity(inf, -2) == -inf);
	CHECK(isNaN(annuity(-inf, 2)));
	CHECK(annuity(0.25, inf) == 4 && annuity(0.25, -inf) == -inf);
}

static void test_randomx(void)
{
	// the generator multiplies by 7^5 and reduces by 2^31 - 1
	double x = 1;
	double r = randomx(&x);
	CHECK(r == 16807 && x == 16807);
	r = randomx(&x);
	CHECK(r == 282475249 && x == 282475249);
	r = randomx(&x);
	CHECK(r == 1622650073 && x == 1622650073);

	// the check value of the generator: seed 1 and 10000 steps give 1043618065
	x = 1;
	for (int i = 0; i < 10000; i++)
		randomx(&x);
	CHECK(x == 1043618065.0);

	// the largest seed: -16807 modulo the modulus
	x = 2147483646.0;
	CHECK(randomx(&x) == 2147466840.0);
	// the sequence has the whole range: every result is an integer from 1 to 2^31 - 2
	x = 12345;
	int ok = 1;
	for (int i = 0; i < 1000; i++)
	{
		double v = randomx(&x);
		ok = ok && v >= 1 && v <= 2147483646.0 && v == floor(v);
	}
	CHECK(ok);
}

static void bytesOf(const extended80* e, unsigned char out[10])
{
	memcpy(out, e, 10);
}

static void test_extended(void)
{
	// the bytes of the 80-bit format, most significant first: sign and 15 bit exponent, then the 64 bit significand
	extended80 e;
	unsigned char b[10];

	double one = 1;
	dtox80(&one, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0x3F && b[1] == 0xFF && b[2] == 0x80 && b[3] == 0 && b[9] == 0);

	long double lone = 1.0L;
	ldtox80(&lone, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0x3F && b[1] == 0xFF && b[2] == 0x80 && b[3] == 0 && b[9] == 0);

	long double minusTwo = -2.0L;
	ldtox80(&minusTwo, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0xC0 && b[1] == 0x00 && b[2] == 0x80 && b[9] == 0);

	long double zero = 0.0L, negZero = -0.0L;
	ldtox80(&zero, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0 && b[1] == 0 && b[2] == 0 && b[9] == 0);
	ldtox80(&negZero, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0x80 && b[1] == 0 && b[2] == 0 && b[9] == 0);

	long double inf = (long double) INFINITY, nan1 = (long double) NAN;
	ldtox80(&inf, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0x7F && b[1] == 0xFF && b[2] == 0x80 && b[3] == 0 && b[9] == 0);
	ldtox80(&nan1, &e);
	bytesOf(&e, b);
	CHECK(b[0] == 0x7F && b[1] == 0xFF && (b[2] & 0xC0) == 0xC0);

	// round trips of doubles through both directions
	static const uint64_t kDoubles[] = {
		0x3FF0000000000000ull, 0xBFF0000000000000ull, 0x400921FB54442D18ull, 0x0000000000000001ull, 0x8000000000000001ull,
		0x000FFFFFFFFFFFFFull, 0x0010000000000000ull, 0x7FEFFFFFFFFFFFFFull, 0xFFEFFFFFFFFFFFFFull, 0x0000000000000000ull,
		0x8000000000000000ull, 0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x3FB999999999999Aull
	};
	for (unsigned i = 0; i < sizeof kDoubles / sizeof kDoubles[0]; i++)
	{
		double d = fromBits(kDoubles[i]);
		long double l;
		extended80 w;
		dtox80(&d, &w);
		x80told(&w, &l);
		CHECK((double) l == d || (isNaN(d) && isNaN((double) l)));
		CHECK(toBits((double) l) == kDoubles[i]);
		l = (long double) d;
		extended80 w2;
		ldtox80(&l, &w2);
		CHECK(memcmp(&w, &w2, 10) == 0);
		CHECK(toBits(x80tod(&w2)) == kDoubles[i]);
	}
	// a NaN stays a NaN
	{
		long double l = 0;
		ldtox80(&nan1, &e);
		x80told(&e, &l);
		CHECK(l != l);
	}

#if __LDBL_MANT_DIG__ == 64
	// numbers of the extended format that no double holds: big, small, denormal, one with all 64 significand bits
	static const long double kExtended[] = {
		1e4000L, -1e4000L, 1e-4000L, 0x1p-16445L, -0x1p-16445L, 0x1p-16382L, 0x1.fffffffffffffffep16383L,
		1.0L + 0x1p-63L, 1.0L / 3.0L
	};
	for (unsigned i = 0; i < sizeof kExtended / sizeof kExtended[0]; i++)
	{
		extended80 w;
		long double back = 0;
		ldtox80(&kExtended[i], &w);
		x80told(&w, &back);
		CHECK(back == kExtended[i]);
	}
	// the exact fields: the smallest denormal has the exponent field 0 and the significand 1
	{
		long double smallest = 0x1p-16445L;
		ldtox80(&smallest, &e);
		bytesOf(&e, b);
		CHECK(b[0] == 0 && b[1] == 0 && b[2] == 0 && b[8] == 0 && b[9] == 1);
		// the largest one has the exponent field 7FFE and all significand bits
		long double largest = 0x1.fffffffffffffffep16383L;
		ldtox80(&largest, &e);
		bytesOf(&e, b);
		CHECK(b[0] == 0x7F && b[1] == 0xFE && b[2] == 0xFF && b[9] == 0xFF);
	}
#endif
}

static void checkRecord(const decimal* d, int sgn, const char* digits, int exp)
{
	CHECK(d->sgn == sgn);
	CHECK(d->sig.length == strlen(digits));
	CHECK(memcmp(d->sig.text, digits, strlen(digits)) == 0);
	CHECK(d->exp == exp);
}

static void test_decimal_long_double(void)
{
	decform f36 = { FLOATDECIMAL, 0, 36 };
	decform f5 = { FLOATDECIMAL, 0, 5 };
	decform fixed2 = { FIXEDDECIMAL, 0, 2 };
	decimal d;

	// values that are doubles give the records of num2dec
	for (int style = 0; style < 2; style++)
	{
		decform f = { (char) style, 0, 7 };
		static const double kValues[] = { 1.5, -0.1, 123456789.125, 1e300, -4.9e-324, 0.0, -0.0 };
		for (unsigned i = 0; i < sizeof kValues / sizeof kValues[0]; i++)
		{
			decimal a, b;
			memset(&a, 0, sizeof a);
			memset(&b, 0, sizeof b);
			num2dec(&f, kValues[i], &a);
			num2decl(&f, (long double) kValues[i], &b);
			CHECK(memcmp(&a, &b, sizeof a) == 0);
		}
	}
	// infinities and NaNs
	{
		decimal a, b;
		memset(&a, 0, sizeof a);
		memset(&b, 0, sizeof b);
		num2dec(&f5, fromBits(0xFFF0000000000000ull), &a);
		num2decl(&f5, -(long double) INFINITY, &b);
		CHECK(memcmp(&a, &b, sizeof a) == 0);
		CHECK(b.sgn == 1 && b.sig.length == 1 && b.sig.text[0] == 'I');
		CHECK(isInf((double) dec2numl(&b)) && dec2numl(&b) < 0);
		memset(&b, 0, sizeof b);
		num2decl(&f5, (long double) NAN, &b);
		CHECK(b.sig.text[0] == 'N');
		long double back = dec2numl(&b);
		CHECK(back != back);
	}

	memset(&d, 0, sizeof d);
	num2decl(&f5, 1234.5L, &d);
	checkRecord(&d, 0, "12345", -1);
	CHECK(dec2numl(&d) == 1234.5L);
	memset(&d, 0, sizeof d);
	num2decl(&fixed2, -2.675L, &d);
	CHECK(d.sgn == 1 && d.exp == -2);

#if __LDBL_MANT_DIG__ == 64
	// the exact digits of the 64-bit significand numbers: the 36 digits of 1/3, pi and 1/10 rounded to extended
	memset(&d, 0, sizeof d);
	num2decl(&f36, 1.0L / 3.0L, &d);
	checkRecord(&d, 0, "333333333333333333342368351437379204", -36);
	CHECK(dec2numl(&d) == 1.0L / 3.0L);
	memset(&d, 0, sizeof d);
	num2decl(&f36, 3.14159265358979323846264338327950288L, &d);
	checkRecord(&d, 0, "314159265358979323851280895940618620", -35);
	CHECK(dec2numl(&d) == 3.14159265358979323846264338327950288L);
	memset(&d, 0, sizeof d);
	num2decl(&f36, -0.1L, &d);
	checkRecord(&d, 1, "100000000000000000001355252715606881", -36);
	CHECK(dec2numl(&d) == -0.1L);

	// beyond the range of a double
	memset(&d, 0, sizeof d);
	num2decl(&f5, 1e4000L, &d);
	checkRecord(&d, 0, "10000", 3996);
	CHECK(dec2numl(&d) == 1e4000L);
	memset(&d, 0, sizeof d);
	num2decl(&f5, 0x1p-16445L, &d);   // the smallest denormal of the format, 3.6452e-4951
	checkRecord(&d, 0, "36452", -4955);
	CHECK(dec2numl(&d) == 0x1p-16445L);
	memset(&d, 0, sizeof d);
	num2decl(&f5, 0x1.fffffffffffffffep16383L, &d);   // the largest, 1.18973e4932
	checkRecord(&d, 0, "11897", 4928);
	// the same value read back is the number itself for 36 digits of every extended number below
	static const long double kRoundTrip[] = { 1e4000L, 1e-4000L, 7.0L / 11.0L, 0x1p-16445L, 0x1.fffffffffffffffep16383L, 123456789.0L };
	for (unsigned i = 0; i < sizeof kRoundTrip / sizeof kRoundTrip[0]; i++)
	{
		memset(&d, 0, sizeof d);
		num2decl(&f36, kRoundTrip[i], &d);
		CHECK(dec2numl(&d) == kRoundTrip[i]);
	}
#endif

	// a decimal record from the user: the digits, the sign and the power of ten of a value out of the range of a double
	memset(&d, 0, sizeof d);
	d.sgn = 1;
	d.exp = -3;
	d.sig.length = 4;
	memcpy(d.sig.text, "1234", 4);
#if __LDBL_MANT_DIG__ == 64
	CHECK(dec2numl(&d) == -1.234L);
#else
	CHECK((double) dec2numl(&d) == -1.234);
#endif
#if __LDBL_MANT_DIG__ == 106
	// the pair of doubles of PowerPC has 106 significant bits, and the digits are read with all of them: the high double
	// is the number rounded to double and the low one the rest (rounded to 106 bits first). The expected pairs were
	// computed outside Darling with Python's fractions and decimal modules.
	{
		union { long double ld; double d[2]; } u;
		memset(&d, 0, sizeof d);
		d.exp = -1;
		d.sig.length = 1;
		d.sig.text[0] = '1';
		u.ld = dec2numl(&d);
		CHECK(toBits(u.d[0]) == 0x3FB999999999999Aull && toBits(u.d[1]) == 0xBC5999999999999Aull);

		memset(&d, 0, sizeof d);
		d.exp = -33;
		d.sig.length = 33;
		memcpy(d.sig.text, "333333333333333333333333333333333", 33);
		u.ld = dec2numl(&d);
		CHECK(toBits(u.d[0]) == 0x3FD5555555555555ull && toBits(u.d[1]) == 0x3C75555555555556ull);

		memset(&d, 0, sizeof d);
		d.sgn = 1;
		d.exp = -3;
		d.sig.length = 4;
		memcpy(d.sig.text, "1234", 4);
		u.ld = dec2numl(&d);
		CHECK(toBits(u.d[0]) == 0xBFF3BE76C8B43958ull && toBits(u.d[1]) == 0xBC70624DD2F1A9F8ull);
	}
#endif

	// no digits is a zero, with its sign
	memset(&d, 0, sizeof d);
	d.sgn = 1;
	CHECK(dec2numl(&d) == 0 && signbit(dec2numl(&d)));
}

int main(void)
{
	test_pi();
	test_relation();
	test_financial();
	test_randomx();
	test_extended();
	test_decimal_long_double();

	if (g_failures)
	{
		printf("FAIL carboncore_fp: %d failures\n", g_failures);
		return 1;
	}
	printf("PASS carboncore_fp\n");
	return 0;
}
