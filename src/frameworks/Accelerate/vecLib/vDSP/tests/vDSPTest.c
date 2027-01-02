// Native test: compile with the vDSP sources it covers and run on the host.
//   cc -O2 -I include tests/vDSPTest.c src/arith.c src/conv.c src/convert.c src/fft.c src/extrema.c src/reduce.c src/biquad.c src/biquadm.c -lm -o vDSPTest
// Expected values follow the formulas in Apple's vDSP documentation.
#include <vDSP/vDSP.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;

static void expectNear(double actual, double expected, double tolerance, const char* what, int index)
{
	// A NaN must match a NaN: fabs(NaN - x) > tolerance is false, so it would otherwise pass for any expected value.
	const int nanMismatch = isnan(actual) != isnan(expected);
	if (nanMismatch || (!isnan(actual) && fabs(actual - expected) > tolerance))
	{
		printf("FAIL %s[%d]: got %g, expected %g\n", what, index, actual, expected);
		g_failures++;
	}
}

static void expectFloats(const float* actual, const float* expected, int n, const char* what)
{
	for (int i = 0; i < n; i++)
		expectNear(actual[i], expected[i], 1e-5, what, i);
}

static void expectDoubles(const double* actual, const double* expected, int n, const char* what)
{
	for (int i = 0; i < n; i++)
		expectNear(actual[i], expected[i], 1e-12, what, i);
}

static void testArithmetic(void)
{
	const float a[] = { 1, 2, 3, 4 }, b[] = { 10, 20, 30, 40 };
	float c[4];
	float scalar = 2, offset = 100;

	vDSP_vadd(a, 1, b, 1, c, 1, 4);
	expectFloats(c, (float[]) { 11, 22, 33, 44 }, 4, "vadd");

	// A - B, with B passed first.
	vDSP_vsub(a, 1, b, 1, c, 1, 4);
	expectFloats(c, (float[]) { 9, 18, 27, 36 }, 4, "vsub");

	vDSP_vmul(a, 1, b, 1, c, 1, 4);
	expectFloats(c, (float[]) { 10, 40, 90, 160 }, 4, "vmul");

	vDSP_vsmul(a, 1, &scalar, c, 1, 4);
	expectFloats(c, (float[]) { 2, 4, 6, 8 }, 4, "vsmul");

	vDSP_vsadd(a, 1, &scalar, c, 1, 4);
	expectFloats(c, (float[]) { 3, 4, 5, 6 }, 4, "vsadd");

	vDSP_vsma(a, 1, &scalar, b, 1, c, 1, 4);
	expectFloats(c, (float[]) { 12, 24, 36, 48 }, 4, "vsma");

	float sum;
	vDSP_svesq(a, 1, &sum, 4);
	expectNear(sum, 30, 1e-5, "svesq", 0);

	float low = 1.5f, high = 3.5f;
	vDSP_vclip(a, 1, &low, &high, c, 1, 4);
	expectFloats(c, (float[]) { 1.5f, 2, 3, 3.5f }, 4, "vclip");

	float maximum;
	const float mixed[] = { 1, -7, 3 };
	vDSP_maxmgv(mixed, 1, &maximum, 3);
	expectNear(maximum, 7, 1e-5, "maxmgv", 0);

	// Strides, with every other element of the input and every other of the output.
	float wide[8] = { 0 };
	vDSP_vsadd(a, 2, &offset, wide, 2, 2);
	expectFloats(wide, (float[]) { 101, 0, 103, 0 }, 4, "vsadd stride");

	// In place.
	float in[] = { 1, 2 };
	vDSP_vmul(in, 1, in, 1, in, 1, 2);
	expectFloats(in, (float[]) { 1, 4 }, 2, "vmul in place");

	// vDSP_vsmsma: E[n] = A[n] * (*B) + C[n] * (*D).
	const float sa = 10, sc = 50;
	const float ma[] = { 1, 2, 3, 4, 5 }, mc[] = { 5, 4, 3, 2, 1 };
	float me[5];
	vDSP_vsmsma(ma, 1, &sa, mc, 1, &sc, me, 1, 5);
	expectFloats(me, (float[]) { 260, 220, 180, 140, 100 }, 5, "vsmsma");

	// Double-precision counterparts.
	const double ad[] = { 1, 2, 3, 4 }, bd[] = { 10, 20, 30, 40 };
	double cd[4];
	const double sd = 2.5, od = 100.25, ld = 1.5, hd = 3.5;

	vDSP_vaddD(ad, 1, bd, 1, cd, 1, 4);
	expectDoubles(cd, (double[]) { 11, 22, 33, 44 }, 4, "vaddD");

	// A - B, with B passed first.
	vDSP_vsubD(ad, 1, bd, 1, cd, 1, 4);
	expectDoubles(cd, (double[]) { 9, 18, 27, 36 }, 4, "vsubD");

	vDSP_vmulD(ad, 1, bd, 1, cd, 1, 4);
	expectDoubles(cd, (double[]) { 10, 40, 90, 160 }, 4, "vmulD");

	vDSP_vsmulD(ad, 1, &sd, cd, 1, 4);
	expectDoubles(cd, (double[]) { 2.5, 5.0, 7.5, 10.0 }, 4, "vsmulD");

	vDSP_vsaddD(ad, 1, &od, cd, 1, 4);
	expectDoubles(cd, (double[]) { 101.25, 102.25, 103.25, 104.25 }, 4, "vsaddD");

	vDSP_vsmaD(ad, 1, &sd, bd, 1, cd, 1, 4);
	expectDoubles(cd, (double[]) { 12.5, 25.0, 37.5, 50.0 }, 4, "vsmaD");

	const double wa = 0.25, wc = 0.75;
	vDSP_vsmsmaD(ad, 1, &wa, bd, 1, &wc, cd, 1, 4);
	expectDoubles(cd, (double[]) { 7.75, 15.5, 23.25, 31.0 }, 4, "vsmsmaD");

	// Inputs requiring >24-bit significand precision (would fail if truncated to float).
	const double hiA[] = { 1.0 + 1e-10, 2.0 + 3e-10 }, hiB[] = { 1e-10, 2e-10 };
	const double hiW1 = 1.0 + 1e-10, hiW2 = 2.0;
	double hiOut[2];
	vDSP_vaddD(hiA, 1, hiB, 1, hiOut, 1, 2);
	expectDoubles(hiOut, (double[]) { 1.0 + 2e-10, 2.0 + 5e-10 }, 2, "vaddD precision");
	vDSP_vsubD(hiB, 1, hiA, 1, hiOut, 1, 2);
	expectDoubles(hiOut, (double[]) { 1.0, 2.0 + 1e-10 }, 2, "vsubD precision");
	vDSP_vsmsmaD(hiA, 1, &hiW1, hiB, 1, &hiW2, hiOut, 1, 2);
	expectDoubles(hiOut, (double[]) { hiA[0] * hiW1 + hiB[0] * hiW2, hiA[1] * hiW1 + hiB[1] * hiW2 }, 2, "vsmsmaD precision");

	const double clipIn[] = { 1.0, 2.0, NAN, 4.0 };
	vDSP_vclipD(clipIn, 1, &ld, &hd, cd, 1, 4);
	expectDoubles(cd, (double[]) { 1.5, 2.0, NAN, 3.5 }, 4, "vclipD");

	// Strides, scalar-aliasing output, and N == 0.
	double wideD[8] = { 0 };
	vDSP_vsmsmaD(ad, 2, &wa, bd, 2, &wc, wideD, 2, 2);
	expectDoubles(wideD, (double[]) { 7.75, 0, 23.25, 0 }, 4, "vsmsmaD stride");

	double aliasD[] = { 2.0, 3.0, 4.0 };
	vDSP_vsmulD(aliasD, 1, &aliasD[0], aliasD, 1, 3);
	expectDoubles(aliasD, (double[]) { 4.0, 6.0, 8.0 }, 3, "vsmulD scalar alias");

	double aliasMsma[] = { 2.0, 5.0, 10.0 };
	vDSP_vsmsmaD(aliasMsma, 1, &aliasMsma[0], aliasMsma, 1, &aliasMsma[1], aliasMsma, 1, 3);
	expectDoubles(aliasMsma, (double[]) { 14.0, 35.0, 70.0 }, 3, "vsmsmaD scalar alias");

	vDSP_vaddD(NULL, 1, NULL, 1, NULL, 1, 0);
	vDSP_vsubD(NULL, 1, NULL, 1, NULL, 1, 0);
	vDSP_vmulD(NULL, 1, NULL, 1, NULL, 1, 0);
	vDSP_vsmulD(NULL, 1, NULL, NULL, 1, 0);
	vDSP_vsaddD(NULL, 1, NULL, NULL, 1, 0);
	vDSP_vsmaD(NULL, 1, NULL, NULL, 1, NULL, 1, 0);
	vDSP_vsmsma(NULL, 1, NULL, NULL, 1, NULL, NULL, 1, 0);
	vDSP_vsmsmaD(NULL, 1, NULL, NULL, 1, NULL, NULL, 1, 0);
	vDSP_vclipD(NULL, 1, NULL, NULL, NULL, 1, 0);
}

// Every case below is one of the examples on the vDSP function pages, or a hand-worked variation of one:
// https://developer.apple.com/documentation/accelerate/vdsp_vdiv and the sibling pages named per case.
static void testRealVectorOps(void)
{
	float c[8];

	// vDSP_vdiv: B is passed first, the result is A / B (a = 10..50, b = 1..5 gives 10 everywhere).
	const float divA[] = { 10, 20, 30, 40, 50 }, divB[] = { 1, 2, 3, 4, 5 };
	vDSP_vdiv(divB, 1, divA, 1, c, 1, 5);
	expectFloats(c, (float[]) { 10, 10, 10, 10, 10 }, 5, "vdiv");

	const double divAD[] = { 10, 20, 30 }, divBD[] = { 1, 2, 3 };
	double cD[3];
	vDSP_vdivD(divBD, 1, divAD, 1, cD, 1, 3);
	expectNear(cD[2], 10, 1e-12, "vdivD", 2);

	// vDSP_vsdiv: C[n] = A[n] / B.
	const float sA[] = { 1, 2, 3, 4, 5 };
	float ten = 10;
	vDSP_vsdiv(sA, 1, &ten, c, 1, 5);
	expectFloats(c, (float[]) { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f }, 5, "vsdiv");

	// vDSP_vneg, vDSP_vabs and vDSP_vnabs share the input of their pages.
	const float values[] = { -1, 2, -3, 4, -5, 6, -7, 8 };
	vDSP_vneg(values, 1, c, 1, 8);
	expectFloats(c, (float[]) { 1, -2, 3, -4, 5, -6, 7, -8 }, 8, "vneg");
	vDSP_vabs(values, 1, c, 1, 8);
	expectFloats(c, (float[]) { 1, 2, 3, 4, 5, 6, 7, 8 }, 8, "vabs");
	vDSP_vnabs(values, 1, c, 1, 8);
	expectFloats(c, (float[]) { -1, -2, -3, -4, -5, -6, -7, -8 }, 8, "vnabs");

	const double valuesD[] = { -1.5, 2.5 };
	vDSP_vnegD(valuesD, 1, cD, 1, 2);
	expectNear(cD[0], 1.5, 1e-12, "vnegD", 0);
	vDSP_vabsD(valuesD, 1, cD, 1, 2);
	expectNear(cD[0], 1.5, 1e-12, "vabsD", 0);
	vDSP_vnabsD(valuesD, 1, cD, 1, 2);
	expectNear(cD[1], -2.5, 1e-12, "vnabsD", 1);

	// vDSP_vsq: the page example.
	const float sq[] = { -2, -0.5f, 0.5f, 3 };
	vDSP_vsq(sq, 1, c, 1, 4);
	expectFloats(c, (float[]) { 4, 0.25f, 0.25f, 9 }, 4, "vsq");

	// vDSP_vma: D = A * B + C. vDSP_vmsa: D = A * B + scalar.
	const float ma[] = { 1, 2, 3, 4, 5 }, mb[] = { 10, 20, 30, 40, 50 }, mc[] = { 5, 4, 3, 2, 1 };
	vDSP_vma(ma, 1, mb, 1, mc, 1, c, 1, 5);
	expectFloats(c, (float[]) { 15, 44, 93, 162, 251 }, 5, "vma");
	float five = 5;
	vDSP_vmsa(ma, 1, mb, 1, &five, c, 1, 5);
	expectFloats(c, (float[]) { 15, 45, 95, 165, 255 }, 5, "vmsa");
	const double maD[] = { 2 }, mbD[] = { 3 }, mcD[] = { 4 };
	vDSP_vmaD(maD, 1, mbD, 1, mcD, 1, cD, 1, 1);
	expectNear(cD[0], 10, 1e-12, "vmaD", 0);
	vDSP_vmsaD(maD, 1, mbD, 1, mcD, cD, 1, 1);
	expectNear(cD[0], 10, 1e-12, "vmsaD", 0);

	// vDSP_vmax, vDSP_vmin and vDSP_vthr: the page example, a = {-2, -0.5, 0.5, 3}.
	const float twos[] = { 2, 2, 2, 2 };
	vDSP_vmax(sq, 1, twos, 1, c, 1, 4);
	expectFloats(c, (float[]) { 2, 2, 2, 3 }, 4, "vmax");
	vDSP_vmin(sq, 1, twos, 1, c, 1, 4);
	expectFloats(c, (float[]) { -2, -0.5f, 0.5f, 2 }, 4, "vmin");
	float threshold = -1;
	vDSP_vthr(sq, 1, &threshold, c, 1, 4);
	expectFloats(c, (float[]) { -1, -0.5f, 0.5f, 3 }, 4, "vthr");

	// Ties between -0 and +0 pin the comparisons in the page loops: vmax takes A when B <= A, vmin takes A
	// when A <= B, vthr takes A when A >= threshold.
	const float negZero = -0.0f, posZero = 0.0f;
	vDSP_vmax(&negZero, 1, &posZero, 1, c, 1, 1);
	expectNear(signbit(c[0]) ? 1 : 0, 1, 0, "vmax tie takes A", 0);
	vDSP_vmin(&posZero, 1, &negZero, 1, c, 1, 1);
	expectNear(signbit(c[0]) ? 1 : 0, 0, 0, "vmin tie takes A", 0);
	vDSP_vthr(&negZero, 1, &posZero, c, 1, 1);
	expectNear(signbit(c[0]) ? 1 : 0, 1, 0, "vthr tie takes A", 0);

	// QUIRK test (see vDSP_vthr in arith.c): a NaN element passes through.
	const float nanValue = NAN;
	vDSP_vthr(&nanValue, 1, &threshold, c, 1, 1);
	expectNear(c[0], NAN, 0, "vthr quirk NaN passes through", 0);

	// Double precision: a -0 / +0 tie pins vmaxD (takes A), vminD (takes A) and vthrD (takes A); vsqD squares.
	const double negZeroD = -0.0, posZeroD = 0.0, minusTwo = -2;
	double d;
	vDSP_vmaxD(&negZeroD, 1, &posZeroD, 1, &d, 1, 1);
	expectNear(signbit(d) ? 1 : 0, 1, 0, "vmaxD tie takes A", 0);
	vDSP_vminD(&posZeroD, 1, &negZeroD, 1, &d, 1, 1);
	expectNear(signbit(d) ? 1 : 0, 0, 0, "vminD tie takes A", 0);
	vDSP_vthrD(&negZeroD, 1, &posZeroD, &d, 1, 1);
	expectNear(signbit(d) ? 1 : 0, 1, 0, "vthrD tie takes A", 0);
	vDSP_vmaxD(&minusTwo, 1, &negZeroD, 1, &d, 1, 1);
	expectNear(d, 0, 0, "vmaxD picks the larger", 0);
	vDSP_vminD(&minusTwo, 1, &negZeroD, 1, &d, 1, 1);
	expectNear(d, -2, 0, "vminD picks the smaller", 0);
	vDSP_vsqD(&minusTwo, 1, &d, 1, 1);
	expectNear(d, 4, 0, "vsqD", 0);

	// vDSP_vfill, vDSP_vclr and vDSP_vramp.
	float pi = (float) M_PI;
	float filled[10];
	vDSP_vfill(&pi, filled, 1, 10);
	expectNear(filled[0], pi, 0, "vfill", 0);
	expectNear(filled[9], pi, 0, "vfill", 9);
	float cleared[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
	vDSP_vclr(cleared, 1, 10);
	for (int i = 0; i < 10; i++)
		expectNear(cleared[i], 0, 0, "vclr", i);
	float start = 0, step = 1;
	vDSP_vramp(&start, &step, c, 1, 8);
	expectFloats(c, (float[]) { 0, 1, 2, 3, 4, 5, 6, 7 }, 8, "vramp");
	double startD = 1, stepD = -0.5, rampD[3];
	vDSP_vrampD(&startD, &stepD, rampD, 1, 3);
	expectNear(rampD[2], 0, 1e-12, "vrampD", 2);

	// vDSP_vrvrs: the page example, then an odd length.
	float reversed[10] = { 9, 8, 7, 6, 5, 4, 3, 2, 1, 0 };
	vDSP_vrvrs(reversed, 1, 10);
	expectFloats(reversed, (float[]) { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }, 10, "vrvrs");
	float odd[] = { 1, 2, 3 };
	vDSP_vrvrs(odd, 1, 3);
	expectFloats(odd, (float[]) { 3, 2, 1 }, 3, "vrvrs odd");

	// A stride of 2 touches only every other element, in the input and the output alike.
	float strided[] = { 1, 99, 2, 99, 3, 99 };
	vDSP_vrvrs(strided, 2, 3);
	expectFloats(strided, (float[]) { 3, 99, 2, 99, 1, 99 }, 6, "vrvrs stride");
	float wide[6] = { 0, 77, 0, 77, 0, 77 };
	vDSP_vneg(strided, 2, wide, 2, 3);
	expectFloats(wide, (float[]) { -3, 77, -2, 77, -1, 77 }, 6, "vneg stride");

	// A count of zero writes nothing.
	float untouched[] = { 42 };
	vDSP_vfill(&pi, untouched, 1, 0);
	vDSP_vrvrs(untouched, 1, 0);
	expectNear(untouched[0], 42, 0, "zero count", 0);
}

// The inputs and expected values are those on the pages of the vDSP reduction functions, for example
// https://developer.apple.com/documentation/accelerate/vdsp_sve and vdsp_dotpr.
static void testReductions(void)
{
	const float a[] = { -1.5f, 2.25f, 3.6f, 0.2f, -0.1f, -4.3f };
	float c;

	vDSP_sve(a, 1, &c, 6);
	expectNear(c, 0.15, 1e-5, "sve", 0);
	vDSP_svemg(a, 1, &c, 6);
	expectNear(c, 11.95, 1e-5, "svemg", 0);
	vDSP_svs(a, 1, &c, 6);
	expectNear(c, -2.6875, 1e-4, "svs", 0);
	vDSP_maxv(a, 1, &c, 6);
	expectNear(c, 3.6, 1e-6, "maxv", 0);
	vDSP_minv(a, 1, &c, 6);
	expectNear(c, -4.3, 1e-6, "minv", 0);

	// An empty maximum is -infinity and an empty minimum is infinity, per the pages.
	c = 0;
	vDSP_maxv(a, 1, &c, 0);
	if (!isinf(c) || c > 0)
	{
		printf("FAIL maxv empty: got %g\n", c);
		g_failures++;
	}
	vDSP_minv(a, 1, &c, 0);
	if (!isinf(c) || c < 0)
	{
		printf("FAIL minv empty: got %g\n", c);
		g_failures++;
	}

	const float stats[] = { -8, -4, -2, 0, 2, 4, 8 };
	vDSP_meanv(stats, 1, &c, 7);
	expectNear(c, 0, 1e-6, "meanv", 0);
	vDSP_measqv(stats, 1, &c, 7);
	expectNear(c, 24, 1e-5, "measqv", 0);
	vDSP_rmsqv(stats, 1, &c, 7);
	expectNear(c, 4.899, 1e-3, "rmsqv", 0);

	// vDSP_mvessq page example: the mean of signed squares of this vector is 0, where measqv above gives 24.
	// https://developer.apple.com/documentation/accelerate/vdsp_mvessq
	vDSP_mvessq(stats, 1, &c, 7);
	expectNear(c, 0, 1e-6, "mvessq", 0);
	const float skew[] = { 1, -2, 3, 4 };
	// (1 - 4 + 9 + 16) / 4, with every other element when the stride is 2: (1 + 9) / 2.
	vDSP_mvessq(skew, 1, &c, 4);
	expectNear(c, 5.5, 1e-6, "mvessq signed", 0);
	vDSP_mvessq(skew, 2, &c, 2);
	expectNear(c, 5, 1e-6, "mvessq stride", 0);
	// A negative stride walks backwards from the pointer given (macOS 26.7.3 and 10.14.4 agree).
	vDSP_mvessq(skew + 3, -1, &c, 4);
	expectNear(c, 5.5, 1e-6, "mvessq negative stride", 0);
	// QUIRK test: N equal to zero is NaN on macOS 26.7.3 and 10.14.4, not the -infinity the vDSP_mvessqD page
	// states (see reduce.c).
	c = 0;
	vDSP_mvessq(skew, 1, &c, 0);
	if (!isnan(c))
	{
		printf("FAIL mvessq empty is NaN (quirk): got %g\n", c);
		g_failures++;
	}

	const float dotA[] = { 1, 2, 3, 4 }, dotB[] = { 5, 6, 7, 8 };
	vDSP_dotpr(dotA, 1, dotB, 1, &c, 4);
	expectNear(c, 70, 1e-5, "dotpr", 0);

	// Strides: every other element of each input.
	vDSP_sve(a, 2, &c, 3);
	expectNear(c, -1.5 + 3.6 - 0.1, 1e-5, "sve stride", 0);
	vDSP_dotpr(dotA, 2, dotB, 2, &c, 2);
	expectNear(c, 1 * 5 + 3 * 7, 1e-5, "dotpr stride", 0);
	vDSP_maxv(a, 3, &c, 2);
	expectNear(c, 0.2, 1e-6, "maxv stride", 0);

	const double d[] = { -1.5, 2.25, 3.6, 0.2, -0.1, -4.3 }, e[] = { 1, 2, 3, 4, 5, 6 };
	double r;
	vDSP_sveD(d, 1, &r, 6);
	expectNear(r, 0.15, 1e-12, "sveD", 0);
	vDSP_svemgD(d, 1, &r, 6);
	expectNear(r, 11.95, 1e-12, "svemgD", 0);
	vDSP_svsD(d, 1, &r, 6);
	expectNear(r, -2.6875, 1e-12, "svsD", 0);
	vDSP_maxvD(d, 1, &r, 6);
	expectNear(r, 3.6, 1e-12, "maxvD", 0);
	vDSP_minvD(d, 1, &r, 6);
	expectNear(r, -4.3, 1e-12, "minvD", 0);
	vDSP_meanvD(e, 1, &r, 6);
	expectNear(r, 3.5, 1e-12, "meanvD", 0);
	vDSP_measqvD(e, 1, &r, 6);
	expectNear(r, 91.0 / 6, 1e-12, "measqvD", 0);
	vDSP_rmsqvD(e, 1, &r, 6);
	expectNear(r, sqrt(91.0 / 6), 1e-12, "rmsqvD", 0);
	const double f[] = { 1, -2, 3, -4 };
	vDSP_mvessqD(f, 1, &r, 4);
	expectNear(r, (1 - 4 + 9 - 16) / 4.0, 1e-12, "mvessqD", 0);
	r = 0;
	vDSP_mvessqD(f, 1, &r, 0);
	if (!isnan(r))
	{
		printf("FAIL mvessqD empty is NaN (quirk): got %g\n", r);
		g_failures++;
	}
	vDSP_dotprD(e, 1, e, 1, &r, 6);
	expectNear(r, 91, 1e-12, "dotprD", 0);
}

static void testConvolution(void)
{
	const float signal[] = { 1, 2, 3, 4, 5 };
	const float filter[] = { 1, 10 };
	float out[4];

	// Positive stride: correlation.
	vDSP_conv(signal, 1, filter, 1, out, 1, 4, 2);
	expectFloats(out, (float[]) { 21, 32, 43, 54 }, 4, "conv correlation");

	// Negative stride from the filter's end: convolution.
	vDSP_conv(signal, 1, filter + 1, -1, out, 1, 4, 2);
	expectFloats(out, (float[]) { 12, 23, 34, 45 }, 4, "conv convolution");
}

static void testDeq22(void)
{
	const float in[] = { 0, 0, 1, 0, 0, 0 };
	const float coefficients[] = { 1, 0.5f, 0.25f, -0.5f, 0.1f };
	float out[6] = { 0, 0 };

	// The impulse response, worked out by hand from the difference equation.
	vDSP_deq22(in, 1, coefficients, out, 1, 4);
	expectFloats(out, (float[]) { 0, 0, 1, 1, 0.65f, 0.225f }, 6, "deq22");

	const double inD[] = { 0, 0, 1, 0, 0, 0 };
	const double coefficientsD[] = { 1, 0.5, 0.25, -0.5, 0.1 };
	double outD[6] = { 0, 0 };
	vDSP_deq22D(inD, 1, coefficientsD, outD, 1, 4);
	expectNear(outD[5], 0.225, 1e-12, "deq22D", 5);
}

static void testComplex(void)
{
	const DSPComplex packed[] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };
	float re[3], im[3];
	DSPSplitComplex split = { re, im };

	// The stride of a DSPComplex vector counts floats.
	vDSP_ctoz(packed, 2, &split, 1, 3);
	expectFloats(re, (float[]) { 1, 3, 5 }, 3, "ctoz real");
	expectFloats(im, (float[]) { 2, 4, 6 }, 3, "ctoz imag");

	DSPComplex back[3];
	vDSP_ztoc(&split, 1, back, 2, 3);
	expectFloats(&back[0].real, &packed[0].real, 6, "ztoc");

	float ar[] = { 1 }, ai[] = { 2 }, br[] = { 3 }, bi[] = { 4 }, cr[1], ci[1];
	DSPSplitComplex A = { ar, ai }, B = { br, bi }, C = { cr, ci };

	vDSP_zvmul(&A, 1, &B, 1, &C, 1, 1, 1);
	expectNear(cr[0], -5, 1e-5, "zvmul real", 0);
	expectNear(ci[0], 10, 1e-5, "zvmul imag", 0);

	vDSP_zvmul(&A, 1, &B, 1, &C, 1, 1, -1);
	expectNear(cr[0], 11, 1e-5, "zvmul conj real", 0);
	expectNear(ci[0], -2, 1e-5, "zvmul conj imag", 0);
}

// Compares with a directly evaluated DFT, at a smaller length than the setup's as well.
static void testFFT(vDSP_Length setupLog2, vDSP_Length log2n, vDSP_Stride stride)
{
	const int n = 1 << log2n, m = n / 2;
	FFTSetup setup = vDSP_create_fftsetup(setupLog2, kFFTRadix2);
	if (!setup)
	{
		printf("FAIL: no FFT setup\n");
		g_failures++;
		return;
	}

	double* signal = malloc(n * sizeof(double));
	float* re = calloc(m * stride, sizeof(float));
	float* im = calloc(m * stride, sizeof(float));
	DSPSplitComplex z = { re, im };

	srand(1234 + (unsigned) log2n);
	for (int i = 0; i < n; i++)
		signal[i] = rand() / (double) RAND_MAX - 0.5;
	for (int i = 0; i < m; i++)
	{
		re[i * stride] = (float) signal[2 * i];
		im[i * stride] = (float) signal[2 * i + 1];
	}

	vDSP_fft_zrip(setup, &z, stride, log2n, kFFTDirection_Forward);

	const double tolerance = 2e-5 * n;
	for (int k = 0; k <= m; k++)
	{
		double dftR = 0, dftI = 0;
		for (int i = 0; i < n; i++)
		{
			const double angle = -2.0 * M_PI * k * i / n;
			dftR += signal[i] * cos(angle);
			dftI += signal[i] * sin(angle);
		}
		// Twice the mathematical DFT, with the real-only bin N/2 stored in imagp[0].
		if (k == 0)
			expectNear(re[0], 2 * dftR, tolerance, "fft dc", k);
		else if (k == m)
			expectNear(im[0], 2 * dftR, tolerance, "fft nyquist", k);
		else
		{
			expectNear(re[k * stride], 2 * dftR, tolerance, "fft real", k);
			expectNear(im[k * stride], 2 * dftI, tolerance, "fft imag", k);
		}
	}

	vDSP_fft_zrip(setup, &z, stride, log2n, kFFTDirection_Inverse);

	// A round trip multiplies by 2N.
	for (int i = 0; i < m; i++)
	{
		expectNear(re[i * stride] / (2.0 * n), signal[2 * i], 1e-4, "fft round trip even", i);
		expectNear(im[i * stride] / (2.0 * n), signal[2 * i + 1], 1e-4, "fft round trip odd", i);
	}

	free(signal);
	free(re);
	free(im);
	vDSP_destroy_fftsetup(setup);
}

// vDSP_maxvi, vDSP_minvi and the double-precision pair.
// https://developer.apple.com/documentation/accelerate/vdsp_maxvi
// The pages give the stride 1 example (max 3.6 index 2; min -4.3 index 5) and the empty result (C is -infinity or
// infinity, I is 0). The stride and tie cases follow the public vDSP.h (macOS 10.15 SDK) sentence quoted in
// extrema.c; the negative stride and NaN cases pin GUESS choices made there.
static void expectIndex(vDSP_Length actual, vDSP_Length expected, const char* what)
{
	if (actual != expected)
	{
		printf("FAIL %s: index %lu, expected %lu\n", what, (unsigned long) actual, (unsigned long) expected);
		g_failures++;
	}
}

static void testExtremaIndex(void)
{
	const float a[] = { -1.5f, 2.25f, 3.6f, 0.2f, -0.1f, -4.3f };
	const double d[] = { -1.5, 2.25, 3.6, 0.2, -0.1, -4.3 };
	float c;
	double r;
	vDSP_Length i;

	vDSP_maxvi(a, 1, &c, &i, 6);
	expectNear(c, 3.6, 1e-6, "maxvi", 0);
	expectIndex(i, 2, "maxvi");
	vDSP_minvi(a, 1, &c, &i, 6);
	expectNear(c, -4.3, 1e-6, "minvi", 0);
	expectIndex(i, 5, "minvi");
	vDSP_maxviD(d, 1, &r, &i, 6);
	expectNear(r, 3.6, 1e-12, "maxviD", 0);
	expectIndex(i, 2, "maxviD");
	vDSP_minviD(d, 1, &r, &i, 6);
	expectNear(r, -4.3, 1e-12, "minviD", 0);
	expectIndex(i, 5, "minviD");

	// N equal to zero: -infinity or infinity and an index of 0, and A is not read.
	c = 0;
	i = 99;
	vDSP_maxvi(NULL, 1, &c, &i, 0);
	if (!isinf(c) || c > 0)
	{
		printf("FAIL maxvi empty: got %g\n", c);
		g_failures++;
	}
	expectIndex(i, 0, "maxvi empty");
	c = 0;
	i = 99;
	vDSP_minvi(NULL, 1, &c, &i, 0);
	if (!isinf(c) || c < 0)
	{
		printf("FAIL minvi empty: got %g\n", c);
		g_failures++;
	}
	expectIndex(i, 0, "minvi empty");
	r = 0;
	i = 99;
	vDSP_maxviD(NULL, 1, &r, &i, 0);
	if (!isinf(r) || r > 0)
	{
		printf("FAIL maxviD empty: got %g\n", r);
		g_failures++;
	}
	expectIndex(i, 0, "maxviD empty");
	r = 0;
	i = 99;
	vDSP_minviD(NULL, 1, &r, &i, 0);
	if (!isinf(r) || r < 0)
	{
		printf("FAIL minviD empty: got %g\n", r);
		g_failures++;
	}
	expectIndex(i, 0, "minviD empty");

	// Stride: every other element is -1.5, 3.6, -0.1, so the maximum 3.6 is element 1 of the strided vector, at
	// offset 1 * 2 of A. The public vDSP.h (macOS 10.15 SDK) gives I as the smallest offset i*IA of an element equal
	// to C, so I counts elements of A, not of the strided vector.
	vDSP_maxvi(a, 2, &c, &i, 3);
	expectNear(c, 3.6, 1e-6, "maxvi stride", 0);
	expectIndex(i, 2, "maxvi stride");
	// Every third element is -1.5, 0.2: the minimum -1.5 is at offset 0, and (double precision) the maximum 0.2 is
	// at offset 3.
	vDSP_minvi(a, 3, &c, &i, 2);
	expectNear(c, -1.5, 1e-6, "minvi stride", 0);
	expectIndex(i, 0, "minvi stride");
	vDSP_maxviD(d, 3, &r, &i, 2);
	expectNear(r, 0.2, 1e-12, "maxviD stride", 0);
	expectIndex(i, 3, "maxviD stride");
	// GUESS (negative stride): it walks backwards from the pointer given, and I is the wrapped (vDSP_Length) (n * IA)
	// since an unsigned index cannot hold the negative offset; the header does not cover it. Here -4.3, -0.1, 0.2 are
	// read first (offset 0), and 3.6 is element 3 of six read from a + 5 (offset -3, wrapped).
	vDSP_minviD(d + 5, -1, &r, &i, 3);
	expectNear(r, -4.3, 1e-12, "minviD negative stride", 0);
	expectIndex(i, 0, "minviD negative stride");
	vDSP_maxvi(a + 5, -1, &c, &i, 6);
	expectNear(c, 3.6, 1e-6, "maxvi negative stride", 0);
	expectIndex(i, (vDSP_Length) -3L, "maxvi negative stride");

	// Ties: the first occurrence is reported (the smallest offset i*IA, per the public vDSP.h).
	const float ties[] = { 1, 5, 2, 5, 1, 0, 0 };
	vDSP_maxvi(ties, 1, &c, &i, 7);
	expectNear(c, 5, 0, "maxvi tie", 0);
	expectIndex(i, 1, "maxvi tie");
	vDSP_minvi(ties, 1, &c, &i, 7);
	expectNear(c, 0, 0, "minvi tie", 0);
	expectIndex(i, 5, "minvi tie");
	const double tiesD[] = { 1, 5, 2, 5, 1, 0, 0 };
	vDSP_maxviD(tiesD, 1, &r, &i, 7);
	expectIndex(i, 1, "maxviD tie");
	vDSP_minviD(tiesD, 1, &r, &i, 7);
	expectIndex(i, 5, "minviD tie");

	// GUESS (NaN): a NaN is skipped, wherever it sits; only NaNs gives -infinity or infinity and an index of 0.
	const float withNaN[] = { NAN, 1, NAN, 4, 2 };
	vDSP_maxvi(withNaN, 1, &c, &i, 5);
	expectNear(c, 4, 0, "maxvi nan", 0);
	expectIndex(i, 3, "maxvi nan");
	vDSP_minvi(withNaN, 1, &c, &i, 5);
	expectNear(c, 1, 0, "minvi nan", 0);
	expectIndex(i, 1, "minvi nan");
	const float onlyNaN[] = { NAN, NAN };
	i = 99;
	vDSP_maxvi(onlyNaN, 1, &c, &i, 2);
	if (!isinf(c) || c > 0)
	{
		printf("FAIL maxvi only NaN: got %g\n", c);
		g_failures++;
	}
	expectIndex(i, 0, "maxvi only NaN");
}


static inline uint32_t f2u(float f)
{
	uint32_t u;
	memcpy(&u, &f, sizeof(u));
	return u;
}

static inline float u2f(uint32_t u)
{
	float f;
	memcpy(&f, &u, sizeof(f));
	return f;
}

static void expectBits(float actual, uint32_t expected, const char* what, int index)
{
	uint32_t got = f2u(actual);
	if (got != expected)
	{
		printf("FAIL %s[%d]: got 0x%08x, expected 0x%08x\n", what, index, got, expected);
		g_failures++;
	}
}

static void testBitExactVectorAndReductions(void)
{
	/* vDSP_vgen golden */
	_Alignas(16) float ramp[37];
	float a0 = u2f(0x3f004dcfu), b0 = 1.0f;
	vDSP_vgen(&a0, &b0, ramp, 1, 37);
	expectBits(ramp[0],  0x3f004dcfu, "vgen", 0);
	expectBits(ramp[17], 0x3f3c9ad8u, "vgen", 17);
	expectBits(ramp[36], 0x3f800000u, "vgen", 36);

	/* vDSP_vramp(-100.0, 0.1, 1001) exact SIMD lane drift goldens */
	_Alignas(16) float vr[1001];
	float vrs = -100.0f, vrstep = 0.1f;
	vDSP_vramp(&vrs, &vrstep, vr, 1, 1001);
	expectBits(vr[0],    0xc2c80000u, "vramp", 0);
	expectBits(vr[37],   0xc2c0999au, "vramp", 37);
	expectBits(vr[500],  0xc2480007u, "vramp", 500);
	expectBits(vr[1000], 0xb7bf8000u, "vramp", 1000);

	/* vDSP_vrampmul2 & vDSP_vrampmuladd2 crossfade identity */
	float i0[37], i1[37], o0[37], o1[37];
	for (int k = 0; k < 37; k++) { i0[k] = 1.0f; i1[k] = 2.0f; }
	float st = 0.0f, step = 1.0f / 36.0f;
	vDSP_vrampmul2(i0, i1, 1, &st, &step, o0, o1, 1, 37);
	expectNear(o0[0], 0.0, 1e-6, "vrampmul2", 0);
	expectNear(o0[36], 1.0, 1e-5, "vrampmul2", 36);
	expectNear(o1[36], 2.0, 1e-5, "vrampmul2", 36);
	float st2 = 1.0f, step2 = -step;
	vDSP_vrampmuladd2(i0, i1, 1, &st2, &step2, o0, o1, 1, 37);
	for (int k = 0; k < 37; k++)
	{
		expectNear(o0[k], 1.0, 1e-5, "vrampmuladd2 o0", k);
		expectNear(o1[k], 2.0, 1e-5, "vrampmuladd2 o1", k);
	}

	/* vDSP_vpoly: out-of-place & ARM64 in-place P>=2 overlapping 4-wide tail quirk */
	const float coef[4] = { -0.15342137f, 0.0f, 1.0117267f, 0.0f };
	const float x[5] = { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f };
	float oop[5], pp[5], ip[5];
	vDSP_vpoly(coef, 1, x, 1, oop, 1, 5, 3);
	vDSP_vpoly(coef, 1, oop, 1, pp, 1, 5, 3);
	memcpy(ip, x, sizeof(x));
	vDSP_vpoly(coef, 1, ip, 1, ip, 1, 5, 3);
	expectBits(ip[0], f2u(oop[0]), "vpoly ip", 0);
	expectBits(ip[1], f2u(pp[1]),  "vpoly ip overlap", 1);
	expectBits(ip[2], f2u(pp[2]),  "vpoly ip overlap", 2);
	expectBits(ip[3], f2u(pp[3]),  "vpoly ip overlap", 3);
	expectBits(ip[4], f2u(oop[4]), "vpoly ip", 4);

	/* vDSP_vdbcon power (F=0) vs amplitude (F=1) and edge values */
	float db_in[4] = { 10.0f, 100.0f, 0.0f, -1.0f };
	float db_ref = 1.0f, db_amp[4], db_pow[4];
	vDSP_vdbcon(db_in, 1, &db_ref, db_amp, 1, 4, 1);
	vDSP_vdbcon(db_in, 1, &db_ref, db_pow, 1, 4, 0);
	expectNear(db_amp[0], 20.0, 1e-5, "vdbcon amp", 0);
	expectNear(db_amp[1], 40.0, 1e-5, "vdbcon amp", 1);
	expectBits(db_amp[2], 0xff800000u, "vdbcon 0", 2);
	expectBits(db_amp[3], 0x7fc00000u, "vdbcon neg", 3);
	expectNear(db_pow[0], 10.0, 1e-5, "vdbcon pow", 0);
	expectNear(db_pow[1], 20.0, 1e-5, "vdbcon pow", 1);

	/* ctoz / ztoc bit-exact preservation of -0.0 and NaN payload */
	DSPComplex inter[2] = { { u2f(0x80000000u), u2f(0x7fc12345u) }, { 1.5f, -2.5f } };
	float sr[2], si[2];
	DSPSplitComplex sp = { sr, si };
	DSPComplex back[2];
	vDSP_ctoz(inter, 2, &sp, 1, 2);
	vDSP_ztoc(&sp, 1, back, 2, 2);
	expectBits(back[0].real, 0x80000000u, "ctoz/ztoc -0", 0);
	expectBits(back[0].imag, 0x7fc12345u, "ctoz/ztoc NaN", 1);

	/* sve, svesq, dotpr bit-exact goldens */
	// The inputs are sinf((float) k * 0.137f) and cosf((float) k * 0.271f) for k = 0..99, written out as bit patterns:
	// calling the C library here would make the goldens depend on its last-bit behaviour (the x86 slices of Darling's
	// libm round some of these differently from macOS on arm64).
	static const uint32_t vaBits[100] = {
		0x00000000u, 0x3e0bd97du, 0x3e8a8a09u, 0x3ecc8eb4u, 0x3f055f05u, 0x3f21f6dbu,
		0x3f3b85b2u, 0x3f5190edu, 0x3f63aecau, 0x3f718861u, 0x3f7adb41u, 0x3f7f7aaeu,
		0x3f7f507bu, 0x3f7a5d74u, 0x3f70b954u, 0x3f629260u, 0x3f502c78u, 0x3f39dfe1u,
		0x3f201798u, 0x3f034f47u, 0x3ec82214u, 0x3e85e576u, 0x3e024cfcu, 0xbc1a1fc9u,
		0xbe1562cfu, 0xbe8f2b7cu, 0xbed0f6b3u, 0xbf076bbcu, 0xbf23d276u, 0xbf3d2742u,
		0xbf52f0a0u, 0xbf64c60cu, 0xbf7251f6u, 0xbf7b5360u, 0xbf7f9f17u, 0xbf7f2080u,
		0xbf79d9fau, 0xbf6fe4d4u, 0xbf6170d2u, 0xbf4ec34bu, 0xbf3835dfu, 0xbf1e34b5u,
		0xbf013c92u, 0xbec3b0e3u, 0xbe813dd4u, 0xbdf17b03u, 0x3c9a1e0au, 0x3e1ee8b8u,
		0x3e93c9acu, 0x3ed559fdu, 0x3f097565u, 0x3f25aa54u, 0x3f3ec489u, 0x3f544b8fu,
		0x3f65d821u, 0x3f73160du, 0x3f7bc5cdu, 0x3f7fbdb5u, 0x3f7eeabdu, 0x3f7950d9u,
		0x3f6f0ae6u, 0x3f604a2cu, 0x3f4d5573u, 0x3f3687abu, 0x3f1c4e39u, 0x3efe4dd9u,
		0x3ebf3b43u, 0x3e79268au, 0x3dde5695u, 0xbce72a32u, 0xbe286af8u, 0xbe98647au,
		0xbed9b864u, 0xbf0b7be9u, 0xbf277e78u, 0xbf405d80u, 0xbf55a1afu, 0xbf66e500u,
		0xbf73d4a3u, 0xbf7c3287u, 0xbf7fd689u, 0xbf7eaf34u, 0xbf78c210u, 0xbf6e2b8au,
		0xbf5f1e6eu, 0xbf4be2f0u, 0xbf34d554u, 0xbf1a6432u, 0xbefa1cc9u, 0xbebac14eu,
		0xbe6fcbc7u, 0xbdcb2d9du, 0x3d1a170eu, 0x3e31e987u, 0x3e9cfbe5u, 0x3ede11eau,
		0x3f0d7f4bu, 0x3f294ed0u, 0x3f41f21bu, 0x3f56f2f8u,
	};
	static const uint32_t vbBits[100] = {
		0x3f800000u, 0x3f76a82du, 0x3f5b4f4cu, 0x3f2ff45eu, 0x3eef830fu, 0x3e5b43acu,
		0xbd61ffc6u, 0xbea411eau, 0xbf0ff503u, 0xbf435f10u, 0xbf688665u, 0xbf7cb4bau,
		0xbf7e70f9u, 0xbf6d9ab2u, 0xbf4b6c85u, 0xbf1a6523u, 0xbebc3170u, 0xbdd77004u,
		0x3e28cfb3u, 0x3ed8828cu, 0x3f2667bau, 0x3f5468b8u, 0x3f72e89cu, 0x3f7fad7du,
		0x3f79c8bfu, 0x3f61a87fu, 0x3f390f95u, 0x3f02f49au, 0x3e869527u, 0xbba46ea8u,
		0xbe8b88a9u, 0xbf052818u, 0xbf3ad3adu, 0xbf62dc32u, 0xbf7a5595u, 0xbf7f8933u,
		0xbf7215d8u, 0xbf52f6dbu, 0xbf2471b9u, 0xbed3d79au, 0xbe1eaa83u, 0x3debde0fu,
		0x3ec0f66du, 0x3f1c6fcfu, 0x3f4cf936u, 0x3f6e8c75u, 0x3f7eb629u, 0x3f7c484cu,
		0x3f677042u, 0x3f41b37fu, 0x3f0dd33eu, 0x3e9f31a7u, 0x3d38f0dcu, 0xbe654ad4u,
		0xbef40aa6u, 0xbf31cfd9u, 0xbf5c9fc2u, 0xbf775511u, 0xbf7ffcb3u, 0xbf75f4eau,
		0xbf59f928u, 0xbf2e1454u, 0xbeeaf544u, 0xbe5136dcu, 0x3d85846eu, 0x3ea8edeau,
		0x3f12130cu, 0x3f450593u, 0x3f699688u, 0x3f7d1aa4u, 0x3f7e2539u, 0x3f6ca2d1u,
		0x3f49da9bu, 0x3f185688u, 0x3eb767b6u, 0x3dc2fbecu, 0xbe32f0c7u, 0xbedd27e8u,
		0xbf285971u, 0xbf55d523u, 0xbf73b523u, 0xbf7fcb30u, 0xbf793574u, 0xbf606efbu,
		0xbf3746b8u, 0xbf00bdbdu, 0xbe819e2cu, 0x3c76a5ddu, 0x3e907883u, 0x3f07581fu,
		0x3f3c92eeu, 0x3f640a08u, 0x3f7adbf7u, 0x3f7f5e51u, 0x3f713cd5u, 0x3f517f8eu,
		0x3f227792u, 0x3ecf2731u, 0x3e14811cu, 0xbe002322u,
	};
	float va[100], vb[100];
	for (int k = 0; k < 100; k++)
	{
		va[k] = u2f(vaBits[k]);
		vb[k] = u2f(vbBits[k]);
	}
	float r;
	vDSP_sve(va, 1, &r, 100);
	expectBits(r, 0x406ff5d4u, "sve golden", 0);
	vDSP_svesq(va, 1, &r, 100);
	expectBits(r, 0x4240cb4eu, "svesq golden", 0);
	vDSP_dotpr(va, 1, vb, 1, &r, 100);
	expectBits(r, 0x3faf4afau, "dotpr golden", 0);

	/* conv & convD: IF=-1 matches correlation with reversed kernel */
	double da[32], df[9], df_rev[9], do1[23], do2[23];
	for (int k = 0; k < 32; k++) da[k] = sin((double) k * 0.137);
	for (int k = 0; k < 9; k++) { df[k] = (k - 4) * 0.125; df_rev[8 - k] = df[k]; }
	vDSP_convD(da, 1, df + 8, -1, do1, 1, 23, 9);
	vDSP_convD(da, 1, df_rev, 1, do2, 1, 23, 9);
	if (memcmp(do1, do2, sizeof(do1)) != 0)
	{
		printf("FAIL convD reverse bit-exact mismatch\n");
		g_failures++;
	}
}

static void testBiquadAndBiquadm(void)
{
	const double coeffs[5] = { 0.25, 0.5, 0.25, -0.6, 0.2 };
	float x[37], y_bq[37], y_bqm[37];
	double xd[37], yd[37];
	for (int i = 0; i < 37; i++)
	{
		x[i] = sinf((float) i * 0.23f);
		xd[i] = (double) x[i];
	}

	/* Single-precision vDSP_biquad + Delay state */
	vDSP_biquad_Setup bq = vDSP_biquad_CreateSetup(coeffs, 1);
	float delay[4] = { 0 };
	vDSP_biquad(bq, delay, x, 1, y_bq, 1, 37);
	expectBits(delay[0], f2u(x[35]), "biquad delay x[-2]", 0);
	expectBits(delay[1], f2u(x[36]), "biquad delay x[-1]", 1);
	expectBits(delay[2], f2u(y_bq[35]), "biquad delay y[-2]", 2);
	expectBits(delay[3], f2u(y_bq[36]), "biquad delay y[-1]", 3);
	vDSP_biquad_DestroySetup(bq);

	/* New coefficients for the second of two sections, between two calls: bit for bit the output of a setup made
	 * with them that carries on from the same Delay buffer. */
	const double two[10] = { 0.25, 0.5, 0.25, -0.6, 0.2, 0.25, 0.5, 0.25, -0.6, 0.2 };
	const double changed[10] = { 0.25, 0.5, 0.25, -0.6, 0.2, 0.7, -0.3, 0.1, 0.4, 0.3 };
	vDSP_biquad_Setup inUse = vDSP_biquad_CreateSetup(two, 2), fresh = vDSP_biquad_CreateSetup(changed, 2);
	float delayUsed[6] = { 0 }, delayFresh[6];
	/* The alignment of the output decides which samples are computed four at a time, which changes the last bits. */
	float outUsed[37] __attribute__((aligned(16))), outFresh[37] __attribute__((aligned(16)));
	vDSP_biquad(inUse, delayUsed, x, 1, outUsed, 1, 17);
	memcpy(delayFresh, delayUsed, sizeof(delayFresh));
	vDSP_biquad_SetCoefficientsDouble(inUse, changed + 5, 1, 1);
	/* Past the end: ignored. Written anyway, it would put the old second section back and overrun the setup. */
	vDSP_biquad_SetCoefficientsDouble(inUse, two, 1, 2);
	vDSP_biquad(inUse, delayUsed, x + 17, 1, outUsed + 17, 1, 20);
	vDSP_biquad(fresh, delayFresh, x + 17, 1, outFresh + 17, 1, 20);
	for (int i = 17; i < 37; i++)
		expectBits(outUsed[i], f2u(outFresh[i]), "biquad SetCoefficientsDouble", i);
	vDSP_biquad_DestroySetup(inUse);
	vDSP_biquad_DestroySetup(fresh);

	/* Double-precision vDSP_biquadD */
	vDSP_biquad_SetupD bqd = vDSP_biquad_CreateSetupD(coeffs, 1);
	double delayD[4] = { 0 };
	vDSP_biquadD(bqd, delayD, xd, 1, yd, 1, 37);
	for (int i = 0; i < 37; i++)
		expectNear(yd[i], (double) y_bq[i], 1e-5, "biquadD vs biquad", i);
	vDSP_biquad_DestroySetupD(bqd);

	/* Multi-channel vDSP_biquadm: 1ch parity, 3ch odd/even, CopyState, ResetState, targets, active mask */
	vDSP_biquadm_Setup m1 = vDSP_biquadm_CreateSetup(coeffs, 1, 1);
	const float* xp1[1] = { x };
	float* yp1[1] = { y_bqm };
	vDSP_biquadm(m1, xp1, 1, yp1, 1, 37);
	for (int i = 0; i < 37; i++)
		expectNear(y_bqm[i], y_bq[i], 1e-5, "biquadm vs biquad", i);
	vDSP_biquadm_DestroySetup(m1);

	double c3[15];
	for (int ch = 0; ch < 3; ch++) memcpy(c3 + ch * 5, coeffs, 5 * sizeof(double));
	vDSP_biquadm_Setup m3 = vDSP_biquadm_CreateSetup(c3, 1, 3);
	vDSP_biquadm_Setup m3_copy = vDSP_biquadm_CreateSetup(c3, 1, 3);
	float o0[13], o1[13], o2[13], c0[13], c1[13], c2[13];
	const float* xp3[3] = { x, x, x };
	float* yp3[3] = { o0, o1, o2 };
	float* cp3[3] = { c0, c1, c2 };
	vDSP_biquadm(m3, xp3, 1, yp3, 1, 13);
	vDSP_biquadm_CopyState(m3_copy, m3);
	vDSP_biquadm(m3, xp3, 1, yp3, 1, 13);
	vDSP_biquadm(m3_copy, xp3, 1, cp3, 1, 13);
	if (memcmp(o0, c0, sizeof(o0)) != 0 || memcmp(o2, c2, sizeof(o2)) != 0)
	{
		printf("FAIL biquadm CopyState mismatch\n");
		g_failures++;
	}
	bool off[1] = { false };
	vDSP_biquadm_SetActiveFilters(m3, off);
	vDSP_biquadm(m3, xp3, 1, yp3, 1, 13);
	if (memcmp(o0, x, sizeof(o0)) != 0)
	{
		printf("FAIL biquadm inactive bypass mismatch\n");
		g_failures++;
	}
	vDSP_biquadm_ResetState(m3);
	vDSP_biquadm_DestroySetup(m3);
	vDSP_biquadm_DestroySetup(m3_copy);
}

static void testFFTZipAndDFT(void)
{
	/* vDSP_fft_zip roundtrip */
	FFTSetup fs = vDSP_create_fftsetup(8, kFFTRadix2);
	float re[64], im[64], origR[64], origI[64];
	for (int k = 0; k < 64; k++)
	{
		re[k] = origR[k] = sinf((float) k * 0.19f);
		im[k] = origI[k] = cosf((float) k * 0.11f);
	}
	DSPSplitComplex sc = { re, im };
	vDSP_fft_zip(fs, &sc, 1, 6, kFFTDirection_Forward);
	vDSP_fft_zip(fs, &sc, 1, 6, kFFTDirection_Inverse);
	for (int k = 0; k < 64; k++)
	{
		expectNear(re[k] / 64.0f, origR[k], 1e-4, "fft_zip roundtrip re", k);
		expectNear(im[k] / 64.0f, origI[k], 1e-4, "fft_zip roundtrip im", k);
	}
	vDSP_destroy_fftsetup(fs);

	/* vDSP_DFT_zrop(640) exact goldens & roundtrip */
	float ir[320], ii[320], or_[320], oi[320], rr[320], ri[320];
	for (int k = 0; k < 320; k++)
	{
		ir[k] = (float) k * 0.01f;
		ii[k] = -(float) k * 0.005f;
	}
	vDSP_DFT_Setup fwd = vDSP_DFT_zrop_CreateSetup(NULL, 640, vDSP_DFT_FORWARD);
	vDSP_DFT_Setup inv = vDSP_DFT_zrop_CreateSetup(fwd, 640, vDSP_DFT_INVERSE);
	vDSP_DFT_Execute(fwd, ir, ii, or_, oi);
	expectBits(or_[0],  0x43ff3332u, "DFT_zrop640 or[0]", 0);
	expectBits(oi[0],   0x44bf6666u, "DFT_zrop640 oi[0]", 0);
	expectBits(or_[17], 0xc04cccf3u, "DFT_zrop640 or[17]", 17);
	expectBits(oi[17],  0x4115d1f8u, "DFT_zrop640 oi[17]", 17);
	vDSP_DFT_Execute(inv, or_, oi, rr, ri);
	for (int k = 0; k < 320; k++)
	{
		expectNear(rr[k] / 1280.0f, ir[k], 1e-4, "DFT_zrop640 rt re", k);
		expectNear(ri[k] / 1280.0f, ii[k], 1e-4, "DFT_zrop640 rt im", k);
	}
	vDSP_DFT_DestroySetup(fwd);
	vDSP_DFT_DestroySetup(inv);

	/* vDSP_DFT_zop(320) roundtrip & invalid-length refusal */
	vDSP_DFT_Setup zf = vDSP_DFT_zop_CreateSetup(NULL, 320, vDSP_DFT_FORWARD);
	vDSP_DFT_Setup zi = vDSP_DFT_zop_CreateSetup(zf, 320, vDSP_DFT_INVERSE);
	vDSP_DFT_Execute(zf, ir, ii, or_, oi);
	vDSP_DFT_Execute(zi, or_, oi, rr, ri);
	for (int k = 0; k < 320; k++)
	{
		expectNear(rr[k] / 320.0f, ir[k], 1e-4, "DFT_zop320 rt re", k);
		expectNear(ri[k] / 320.0f, ii[k], 1e-4, "DFT_zop320 rt im", k);
	}
	vDSP_DFT_DestroySetup(zf);
	vDSP_DFT_DestroySetup(zi);

	if (vDSP_DFT_zop_CreateSetup(NULL, 14, vDSP_DFT_FORWARD) != NULL)
	{
		printf("FAIL: invalid DFT length 14 should be refused\n");
		g_failures++;
	}
}

// A negative stride starts at the last element and walks backwards. Built with -fsanitize=undefined, an unsigned loop
// index times a negative stride is reported as pointer overflow even though the values come out right.
static void testNegativeStrides(void)
{
	const float a[] = { 1, 2, 3, 4 }, b[] = { 10, 20, 30, 40 };
	float c[4], d[4];

	// C[i] = A[3 - i] + B[i]
	vDSP_vadd(a + 3, -1, b, 1, c, 1, 4);
	expectFloats(c, (float[]) { 14, 23, 32, 41 }, 4, "vadd negative stride");

	// A - B with A reversed.
	vDSP_vsub(b, 1, a + 3, -1, c, 1, 4);
	expectFloats(c, (float[]) { -6, -17, -28, -39 }, 4, "vsub negative stride");

	// The output is reversed too.
	vDSP_vmul(a, 1, b + 3, -1, c + 3, -1, 4);
	expectFloats(c, (float[]) { 40, 60, 60, 40 }, 4, "vmul negative stride");

	const float scalar = 2;
	vDSP_vsma(a + 3, -1, &scalar, b, 1, d, 1, 4);
	expectFloats(d, (float[]) { 18, 26, 34, 42 }, 4, "vsma negative stride");

	const double ad[] = { 1, 2, 3, 4 }, bd[] = { 10, 20, 30, 40 };
	double cd[4];
	const double s1 = 2, s2 = 3;
	vDSP_vsubD(bd, 1, ad + 3, -1, cd, 1, 4);
	expectDoubles(cd, (double[]) { -6, -17, -28, -39 }, 4, "vsubD negative stride");
	vDSP_vsmsmaD(ad + 3, -1, &s1, bd, 1, &s2, cd + 3, -1, 4);
	expectDoubles(cd, (double[]) { 122, 94, 66, 38 }, 4, "vsmsmaD negative stride");

	float sum;
	vDSP_svesq(a + 3, -1, &sum, 4);
	expectNear(sum, 30, 1e-5, "svesq negative stride", 0);

	// A reversed array walked with stride -1 transforms to the same bins as the forward walk.
	FFTSetup setup = vDSP_create_fftsetup(3, kFFTRadix2);
	if (!setup)
	{
		printf("FAIL: no FFT setup\n");
		g_failures++;
		return;
	}
	float fr[4] = { 1, 2, 3, 4 }, fi[4] = { 5, 6, 7, 8 };
	float rr[4] = { 4, 3, 2, 1 }, ri[4] = { 8, 7, 6, 5 };
	DSPSplitComplex forward = { fr, fi }, reversed = { rr + 3, ri + 3 };
	vDSP_fft_zrip(setup, &forward, 1, 3, kFFTDirection_Forward);
	vDSP_fft_zrip(setup, &reversed, -1, 3, kFFTDirection_Forward);
	for (int k = 0; k < 4; k++)
	{
		expectNear(rr[3 - k], fr[k], 1e-5, "fft negative stride real", k);
		expectNear(ri[3 - k], fi[k], 1e-5, "fft negative stride imag", k);
	}
	vDSP_destroy_fftsetup(setup);
}

static void testPrecisionConversion(void)
{
	const float singles[] = { 1.5f, -0.1f, 16777217.0f, INFINITY, -0.0f, 3.4028235e38f };
	double doubles[12];
	memset(doubles, 0, sizeof(doubles));
	vDSP_vspdp(singles, 1, doubles, 2, 6);
	for (int i = 0; i < 6; i++)
	{
		if (memcmp(&doubles[2 * i], &(double){ (double) singles[i] }, sizeof(double)) != 0)
		{
			printf("FAIL vspdp[%d]: got %a, expected %a\n", i, doubles[2 * i], (double) singles[i]);
			g_failures++;
		}
		expectNear(doubles[2 * i + 1], 0, 0, "vspdp untouched gap", i);
	}

	const double wide[] = { 0.1, 1e300, -2.5, 1.0000000596046448 };
	float narrow[4] = { 0 };
	vDSP_vdpsp(wide + 3, -1, narrow, 1, 4);
	for (int i = 0; i < 4; i++)
	{
		const float expected = (float) wide[3 - i];
		if (memcmp(&narrow[i], &expected, sizeof(float)) != 0)
		{
			printf("FAIL vdpsp[%d]: got %a, expected %a\n", i, narrow[i], expected);
			g_failures++;
		}
	}
	if (!isinf(narrow[2]))
	{
		printf("FAIL vdpsp: 1e300 should overflow to infinity\n");
		g_failures++;
	}
}

int main(void)
{
	testArithmetic();
	testRealVectorOps();
	testReductions();
	testExtremaIndex();
	testConvolution();
	testDeq22();
	testComplex();
	testBitExactVectorAndReductions();
	testBiquadAndBiquadm();
	testFFTZipAndDFT();
	testNegativeStrides();
	testPrecisionConversion();

	for (vDSP_Length log2n = 1; log2n <= 12; log2n++)
		testFFT(log2n, log2n, 1);
	testFFT(12, 8, 1);
	testFFT(10, 10, 3);

	FFTSetup invalid = vDSP_create_fftsetup(4, (FFTRadix)-1);
	if (invalid)
	{
		printf("FAIL: unknown radix should be refused\n");
		vDSP_destroy_fftsetup(invalid);
		g_failures++;
	}
	vDSP_destroy_fftsetup(NULL);

	if (g_failures)
	{
		printf("vDSPTest: %d failures\n", g_failures);
		return 1;
	}
	printf("vDSPTest: OK\n");
	return 0;
}
