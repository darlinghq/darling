/*
 This file is part of Darling.
 Copyright (C) 2027 Lubos Dolezel
*/

#include <vDSP/vDSP.h>
#include <complex.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { Cases = 200, Slots = 160, Origin = 80 };
static const long double pi = 3.141592653589793238462643383279502884L;
static const double canary = 14371.25;

typedef struct {
	const char *name;
	long double tolerance;
	long double worst;
	unsigned long tests;
} Group;

static Group vectorFloat = {"vector float", 2e-6L, 0, 0};
static Group vectorDouble = {"vector double", 3e-14L, 0, 0};
static Group integerModel = {"integer conversions", 0, 0, 0};
static Group matrixFloat = {"matrix float", 3e-6L, 0, 0};
static Group matrixDouble = {"matrix double", 2e-14L, 0, 0};
static Group fftFloat = {"FFT float, divided by length", 2e-6L, 0, 0};
static Group fftDouble = {"FFT double, divided by length", 2e-12L, 0, 0};
static Group dctFloat = {"DCT float", 1e-5L, 0, 0};
static Group biquadDouble = {"biquadm double", 2e-14L, 0, 0};

static unsigned errors;
static uint32_t randomState = 0x3c44b019;

static uint32_t randomWord(void)
{
	randomState = randomState * 1664525u + 1013904223u;
	return randomState >> 8;
}

static double sample(void)
{
	return ((long)(randomWord() % 513) - 256) / 256.0;
}

static vDSP_Stride stride(void)
{
	return (vDSP_Stride)(randomWord() % 3 + 1) * (randomWord() & 1 ? -1 : 1);
}

static void check(Group *group, const char *function, long double actual, long double expected, long double scale)
{
	++group->tests;
	if (isnan(actual) && isnan(expected))
		return;
	if (isinf(actual) && actual == expected)
		return;
	const long double error = fabsl(actual - expected) / scale;
	if (error > group->worst)
		group->worst = error;
	if (!isfinite(actual) || !isfinite(expected) || error > group->tolerance) {
		if (errors < 15)
			fprintf(stderr, "%s: got %.14Lg, expected %.14Lg, scale %.6Lg, error %.6Lg\n",
			        function, actual, expected, scale, error);
		++errors;
	}
}

static void require(int condition, const char *what)
{
	if (!condition) {
		if (errors < 15)
			fprintf(stderr, "%s\n", what);
		++errors;
	}
}

typedef enum {
	AddAddMultiply, AddMultiply, AddSubtractMultiply, AddScalarMultiply,
	MultiplyMultiplyAdd, MultiplyMultiplySubtract, MultiplySubtract, SubtractMultiply,
	SubtractSubtractMultiply, SubtractScalarMultiply, ScalarMultiplyScalarAdd,
	ScalarMultiplyScalarSubtract, ScalarDivide, SignedSquare, Fraction,
	MaximumMagnitude, MinimumMagnitude, ZeroThreshold, SignedThreshold,
	Division, Subtraction, InverseClip
} Operation;

static long double model(Operation op, long double a, long double b, long double c, long double d)
{
	switch (op) {
	case AddAddMultiply: return (a + b) * (c + d);
	case AddMultiply: return c * (a + b);
	case AddSubtractMultiply: return (c - d) * (a + b);
	case AddScalarMultiply: return (a + b) * c;
	case MultiplyMultiplyAdd: return fmal(a, b, c * d);
	case MultiplyMultiplySubtract: return fmal(a, b, -c * d);
	case MultiplySubtract: return fmal(a, b, -c);
	case SubtractMultiply: return (a - b) * c;
	case SubtractSubtractMultiply: return (c - d) * (a - b);
	case SubtractScalarMultiply: return c * (a - b);
	case ScalarMultiplyScalarAdd: return fmal(a, b, c);
	case ScalarMultiplyScalarSubtract: return fmal(a, b, -c);
	case ScalarDivide: return a / b;
	case SignedSquare: return copysignl(a * a, a);
	case Fraction: return fmodl(a, 1);
	case MaximumMagnitude: return fabsl(a) >= fabsl(b) ? fabsl(a) : fabsl(b);
	case MinimumMagnitude: return fabsl(a) <= fabsl(b) ? fabsl(a) : fabsl(b);
	case ZeroThreshold: return a >= b ? a : 0;
	case SignedThreshold: return a >= b ? c : -c;
	case Division: return a / b;
	case Subtraction: return a - b;
	case InverseClip:
		if (a <= b || a >= c)
			return a;
		return signbit(a) && a != 0 ? b : c;
	}
	abort();
}

#define FN(name, suffix) vDSP_##name##suffix
#define VECTOR_MODEL(T, SUFFIX, GROUP) \
static void vectors##SUFFIX(void) \
{ \
	for (unsigned trial = 0; trial < Cases; ++trial) { \
		const vDSP_Length n = trial % 18; \
		const vDSP_Stride sa = stride(), sb = stride(), sc = stride(), sd = stride(), so = stride(); \
		T abuf[Slots], bbuf[Slots], cbuf[Slots], dbuf[Slots], obuf[Slots]; \
		T *a = abuf + Origin, *b = bbuf + Origin, *c = cbuf + Origin, *d = dbuf + Origin, *out = obuf + Origin; \
		const T low = -0.5, high = 0.75; \
		for (unsigned i = 0; i < Slots; ++i) { \
			abuf[i] = (T)sample(); bbuf[i] = (T)(sample() + 1.125); \
			cbuf[i] = (T)sample(); dbuf[i] = (T)sample(); \
		} \
		VECTOR_CASES(T, SUFFIX, GROUP); \
	} \
}

#define CASE(T, GROUP, FUNCTION, CALL, OP, X, Y, Z, W) do { \
	for (unsigned slot = 0; slot < Slots; ++slot) \
		obuf[slot] = (T)canary; \
	CALL; \
	for (vDSP_Length i = 0; i < n; ++i) { \
		const vDSP_Stride ia = (vDSP_Stride)i * sa, ib = (vDSP_Stride)i * sb; \
		const vDSP_Stride ic = (vDSP_Stride)i * sc, id = (vDSP_Stride)i * sd; \
		(void)ia; (void)ib; (void)ic; (void)id; \
		const long double expected = model(OP, X, Y, Z, W); \
		check(&GROUP, #FUNCTION, out[(vDSP_Stride)i * so], expected, fmaxl(1, fabsl(expected))); \
	} \
	for (vDSP_Stride slot = 0; slot < Slots; ++slot) { \
		const vDSP_Stride k = slot - Origin; \
		if (k % so != 0 || k / so < 0 || (vDSP_Length)(k / so) >= n) \
			require(obuf[slot] == (T)canary, #FUNCTION " wrote outside the output"); \
	} \
} while (0)

#define VECTOR_CASES(T,S,G) \
	CASE(T,G,vaam,FN(vaam,S)(a,sa,b,sb,c,sc,d,sd,out,so,n),AddAddMultiply,a[ia],b[ib],c[ic],d[id]); \
	CASE(T,G,vam,FN(vam,S)(a,sa,b,sb,c,sc,out,so,n),AddMultiply,a[ia],b[ib],c[ic],0); \
	CASE(T,G,vasbm,FN(vasbm,S)(a,sa,b,sb,c,sc,d,sd,out,so,n),AddSubtractMultiply,a[ia],b[ib],c[ic],d[id]); \
	CASE(T,G,vasm,FN(vasm,S)(a,sa,b,sb,c,out,so,n),AddScalarMultiply,a[ia],b[ib],c[0],0); \
	CASE(T,G,vmma,FN(vmma,S)(a,sa,b,sb,c,sc,d,sd,out,so,n),MultiplyMultiplyAdd,a[ia],b[ib],c[ic],d[id]); \
	CASE(T,G,vmmsb,FN(vmmsb,S)(a,sa,b,sb,c,sc,d,sd,out,so,n),MultiplyMultiplySubtract,a[ia],b[ib],c[ic],d[id]); \
	CASE(T,G,vmsb,FN(vmsb,S)(a,sa,b,sb,c,sc,out,so,n),MultiplySubtract,a[ia],b[ib],c[ic],0); \
	CASE(T,G,vsbm,FN(vsbm,S)(a,sa,b,sb,c,sc,out,so,n),SubtractMultiply,a[ia],b[ib],c[ic],0); \
	CASE(T,G,vsbsbm,FN(vsbsbm,S)(a,sa,b,sb,c,sc,d,sd,out,so,n),SubtractSubtractMultiply,a[ia],b[ib],c[ic],d[id]); \
	CASE(T,G,vsbsm,FN(vsbsm,S)(a,sa,b,sb,c,out,so,n),SubtractScalarMultiply,a[ia],b[ib],c[0],0); \
	CASE(T,G,vsmsa,FN(vsmsa,S)(a,sa,b,c,out,so,n),ScalarMultiplyScalarAdd,a[ia],b[0],c[0],0); \
	CASE(T,G,vsmsb,FN(vsmsb,S)(a,sa,b,c,sc,out,so,n),ScalarMultiplyScalarSubtract,a[ia],b[0],c[ic],0); \
	CASE(T,G,svdiv,FN(svdiv,S)(a,b,sb,out,so,n),ScalarDivide,a[0],b[ib],0,0); \
	CASE(T,G,vssq,FN(vssq,S)(a,sa,out,so,n),SignedSquare,a[ia],0,0,0); \
	CASE(T,G,vfrac,FN(vfrac,S)(a,sa,out,so,n),Fraction,a[ia],0,0,0); \
	CASE(T,G,vmaxmg,FN(vmaxmg,S)(a,sa,b,sb,out,so,n),MaximumMagnitude,a[ia],b[ib],0,0); \
	CASE(T,G,vminmg,FN(vminmg,S)(a,sa,b,sb,out,so,n),MinimumMagnitude,a[ia],b[ib],0,0); \
	CASE(T,G,vthres,FN(vthres,S)(a,sa,&low,out,so,n),ZeroThreshold,a[ia],low,0,0); \
	CASE(T,G,vthrsc,FN(vthrsc,S)(a,sa,&low,&high,out,so,n),SignedThreshold,a[ia],low,high,0); \
	CASE(T,G,viclip,FN(viclip,S)(a,sa,&low,&high,out,so,n),InverseClip,a[ia],low,high,0); \
	CASE(T,G,vdiv,FN(vdiv,S)(b,sb,a,sa,out,so,n),Division,a[ia],b[ib],0,0); \
	CASE(T,G,vsub,FN(vsub,S)(b,sb,a,sa,out,so,n),Subtraction,a[ia],b[ib],0,0)

VECTOR_MODEL(float, , vectorFloat)
VECTOR_MODEL(double, D, vectorDouble)

static long double quantize(long double value, long double low, long double high, int nearest)
{
	if (isnan(value))
		return 0;
	const long double absVal = fabsl(value);
	long double magnitude = floorl(absVal);
	if (nearest && (absVal - magnitude > 0.5L ||
	                (absVal - magnitude == 0.5L && fmodl(magnitude, 2) != 0)))
		++magnitude;
	return fminl(high, fmaxl(low, copysignl(magnitude, value)));
}

#define CONVERT(T, I, SUFFIX, BITS, U, LOW, HIGH) do { \
	for (unsigned trial = 0; trial < Cases; ++trial) { \
		const vDSP_Length n = trial % 18; \
		const vDSP_Stride is = stride(), os = stride(); \
		T in[Slots], cast[Slots]; \
		I truncated[Slots], nearest[Slots]; \
		for (unsigned j = 0; j < Slots; ++j) { \
			const double special[] = {0, -0.0, NAN, INFINITY, -INFINITY, FLT_TRUE_MIN, DBL_TRUE_MIN, \
			                          (double)(LOW), (double)(HIGH), INT_MAX, UINT_MAX, -0.5, 0.5}; \
			in[j] = (T)(trial % 8 ? sample() * (HIGH) : special[(trial + j) % (sizeof(special) / sizeof(*special))]); \
			truncated[j] = (I)7; nearest[j] = (I)7; cast[j] = (T)canary; \
		} \
		vDSP_vfix##U##BITS##SUFFIX(in + Origin, is, truncated + Origin, os, n); \
		vDSP_vfixr##U##BITS##SUFFIX(in + Origin, is, nearest + Origin, os, n); \
		vDSP_vflt##U##BITS##SUFFIX(nearest + Origin, os, cast + Origin, is, n); \
		for (vDSP_Stride j = 0; j < Slots; ++j) { \
			const vDSP_Stride offset = j - Origin; \
			if (offset % os == 0 && offset / os >= 0 && (vDSP_Length)(offset / os) < n) { \
				const T x = in[Origin + (offset / os) * is]; \
				check(&integerModel, "vfix", truncated[j], quantize(x, LOW, HIGH, 0), 1); \
				check(&integerModel, "vfixr", nearest[j], quantize(x, LOW, HIGH, 1), 1); \
				check(&integerModel, "vflt", cast[Origin + (offset / os) * is], (T)quantize(x, LOW, HIGH, 1), 1); \
			} else { \
				require(truncated[j] == (I)7 && nearest[j] == (I)7, "vfix wrote outside the output"); \
			} \
			if (offset % is || offset / is < 0 || (vDSP_Length)(offset / is) >= n) \
				require(cast[j] == (T)canary, "vflt wrote outside the output"); \
		} \
	} \
} while (0)

#define CONVERT_ALL(T,S) \
	CONVERT(T,char,S,8,,SCHAR_MIN,SCHAR_MAX); \
	CONVERT(T,short,S,16,,SHRT_MIN,SHRT_MAX); \
	CONVERT(T,int,S,32,,INT_MIN,INT_MAX); \
	CONVERT(T,unsigned char,S,8,u,0,UCHAR_MAX); \
	CONVERT(T,unsigned short,S,16,u,0,USHRT_MAX); \
	CONVERT(T,unsigned int,S,32,u,0,UINT_MAX)

static void conversions(void)
{
	CONVERT_ALL(float,);
	CONVERT_ALL(double,D);
}

static void traps(void)
{
	const float input[] = {-4, -2, 0, 2, 4};
	const float lower = -2.5f, upper = 2.5f;
	float out[7] = {(float)canary, 0, 0, 0, 0, 0, (float)canary};
	vDSP_vclip(input, 1, &lower, &upper, out + 5, -1, 5);
	for (int i = 0; i < 5; ++i)
		check(&vectorFloat, "vclip", out[5 - i], fminl(fmaxl(input[i], lower), upper), 1);
	vDSP_vthr(input, 1, &lower, out + 1, 1, 5);
	check(&vectorFloat, "vthr", out[1], lower, 1);
	vDSP_vthres(input, 1, &lower, out + 1, 1, 5);
	check(&vectorFloat, "vthres", out[1], 0, 1);
	const vDSP_Length indices[] = {5, 2, 1};
	vDSP_vgathr(input, indices, 1, out + 1, 2, 3);
	check(&vectorFloat, "vgathr", out[1], 4, 1);
	check(&vectorFloat, "vgathr", out[3], -2, 1);
	check(&vectorFloat, "vgathr", out[5], -4, 1);
	require(out[0] == canary && out[6] == canary, "traps guard");

	float coords[] = {3, 4, 0, -2, -3, 0};
	vDSP_polar(coords, 2, coords, 2, 3);
	check(&vectorFloat, "polar radius", coords[0], 5, 1);
	check(&vectorFloat, "polar angle", coords[1], atan2l(4, 3), 1);
	vDSP_rect(coords, 2, coords, 2, 3);
	check(&vectorFloat, "rect x", coords[0], 3, 1);
	check(&vectorFloat, "rect y", coords[1], 4, 1);

	float ar = 2, ai = 3, br = 5, bi = 7, cr = 11, ci = 13, r = 0, j = 0;
	const DSPSplitComplex a = {&ar, &ai}, b = {&br, &bi}, c = {&cr, &ci}, dst = {&r, &j};
	vDSP_zvcma(&a, 1, &b, 1, &c, 1, &dst, 1, 1);
	check(&vectorFloat, "zvcma real", r, 42, 1);
	check(&vectorFloat, "zvcma imaginary", j, 12, 1);
	vDSP_zvmul(&a, 1, &b, 1, &dst, 1, 1, -1);
	check(&vectorFloat, "zvmul conjugated real", r, 31, 1);
	check(&vectorFloat, "zvmul conjugated imaginary", j, -1, 1);
	vDSP_zvmul(&a, 1, &b, 1, &dst, 1, 1, 1);
	check(&vectorFloat, "zvmul ordinary real", r, -11, 1);
	check(&vectorFloat, "zvmul ordinary imaginary", j, 29, 1);
}

#define MATRIX(T, S, G) \
static void matrices##S(void) \
{ \
	for (unsigned trial = 0; trial < Cases; ++trial) { \
		const vDSP_Length rows = trial % 6, columns = randomWord() % 6, inner = randomWord() % 6; \
		const vDSP_Stride is = stride(), ks = stride(), os = stride(); \
		T abuf[Slots], bbuf[Slots], outbuf[Slots]; \
		T *a = abuf + Origin, *b = bbuf + Origin, *out = outbuf + Origin; \
		for (unsigned i = 0; i < Slots; ++i) { \
			abuf[i] = (T)sample(); bbuf[i] = (T)sample(); outbuf[i] = (T)canary; \
		} \
		FN(mmul,S)(a, is, b, ks, out, os, rows, columns, inner); \
		for (vDSP_Length r = 0; r < rows; ++r) { \
			for (vDSP_Length c = 0; c < columns; ++c) { \
				long double ref = 0; \
				for (vDSP_Length k = 0; k < inner; ++k) { \
					const long double left = a[(vDSP_Stride)(r * inner + k) * is]; \
					const long double right = b[(vDSP_Stride)(k * columns + c) * ks]; \
					ref = fmal(left, right, ref); \
				} \
				check(&G, "mmul", out[(vDSP_Stride)(r * columns + c) * os], ref, 1); \
			} \
		} \
		for (vDSP_Stride i = 0; i < Slots; ++i) { \
			const vDSP_Stride j = i - Origin; \
			if (j % os || j / os < 0 || (vDSP_Length)(j / os) >= rows * columns) \
				require(outbuf[i] == (T)canary, "mmul guard"); \
		} \
	} \
}
MATRIX(float, , matrixFloat)
MATRIX(double, D, matrixDouble)

typedef struct { long double re, im; } Pair;

/* Definition of the DFT. Walk each row's equally spaced complex roots by
 * recurrence, periodically resynchronizing on the unit circle. */
static void directDFT(const Pair *in, Pair *out, size_t n)
{
	for (size_t k = 0; k < n; ++k) {
		const long double angle = -2 * pi * k / n;
		const long double c = cosl(angle), s = sinl(angle);
		long double sumRe = 0, sumIm = 0, real = 1, imag = 0;
		for (size_t j = 0; j < n; ++j) {
			if ((j & 255) == 0) {
				const long double phase = -2 * pi * ((k * j) % n) / n;
				real = cosl(phase);
				imag = sinl(phase);
			}
			sumRe += in[j].re * real - in[j].im * imag;
			sumIm += in[j].re * imag + in[j].im * real;
			const long double next = real * c - imag * s;
			imag = real * s + imag * c;
			real = next;
		}
		out[k] = (Pair){sumRe, sumIm};
	}
}

#define CHECK_FFT(T,S,SPLIT,SETUP,G) \
static void fftModel##S(unsigned exponent, unsigned radix, const Pair *in, const Pair *expected, vDSP_Stride step) \
{ \
	const vDSP_Length n = ((vDSP_Length)1 << exponent) * radix; \
	const size_t distance = (size_t)(step < 0 ? -step : step); \
	const size_t slots = n * distance + 2; \
	T *buf = malloc(4 * slots * sizeof(*buf)); \
	SETUP setup = FN(create_fftsetup,S)(exponent, radix == 1 ? kFFTRadix2 : radix == 3 ? kFFTRadix3 : kFFTRadix5); \
	if (!buf || !setup) { \
		require(0, "could not allocate FFT case"); free(buf); FN(destroy_fftsetup,S)(setup); return; \
	} \
	T *start = buf + (step < 0 ? (n - 1) * distance + 1 : 1); \
	const SPLIT input = {start, start + slots}, out = {start + 2 * slots, start + 3 * slots}; \
	for (int direction = -1; direction <= 1; direction += 2) { \
		for (size_t i = 0; i < 4 * slots; ++i) \
			buf[i] = (T)canary; \
		for (vDSP_Length i = 0; i < n; ++i) { \
			const vDSP_Stride j = (vDSP_Stride)i * step; \
			input.realp[j] = (T)in[i].re; input.imagp[j] = (T)in[i].im; \
		} \
		if (radix == 1) \
			FN(fft_zop,S)(setup, &input, step, &out, step, exponent, direction); \
		else if (radix == 3) \
			FN(fft3_zop,S)(setup, &input, step, &out, step, exponent, direction); \
		else \
			FN(fft5_zop,S)(setup, &input, step, &out, step, exponent, direction); \
		for (vDSP_Length i = 0; i < n; ++i) { \
			const vDSP_Stride j = (vDSP_Stride)i * step; \
			const Pair element = expected[direction > 0 || i == 0 ? i : n - i]; \
			check(&G, "complex FFT real", out.realp[j], element.re, n); \
			check(&G, "complex FFT imaginary", out.imagp[j], element.im, n); \
		} \
		for (size_t j = 0; j < slots; ++j) \
			if (j == 0 || j > slots - distance - 1 || (j - 1) % distance) \
				require(buf[2 * slots + j] == (T)canary && buf[3 * slots + j] == (T)canary, "FFT guard"); \
	} \
	FN(destroy_fftsetup,S)(setup); \
	free(buf); \
}
CHECK_FFT(float, , DSPSplitComplex, FFTSetup, fftFloat)
CHECK_FFT(double, D, DSPDoubleSplitComplex, FFTSetupD, fftDouble)

static void fftModels(void)
{
	const size_t capacity = 5 * (1u << 12);
	Pair *input = malloc(capacity * sizeof(*input));
	Pair *result = malloc(capacity * sizeof(*result));
	if (!input || !result) {
		require(0, "could not allocate DFT model vectors");
		free(input); free(result);
		return;
	}
	for (unsigned trial = 0; trial < Cases + 12; ++trial) {
		const unsigned exponent = trial < Cases ? trial % 5 + 1 : trial - Cases + 1;
		for (unsigned radix = 1; radix <= 5; radix += 2) {
			const size_t n = radix * (1u << exponent);
			for (size_t i = 0; i < n; ++i)
				input[i] = (Pair){sample(), sample()};
			directDFT(input, result, n);
			const vDSP_Stride step = trial < Cases ? stride() : 1;
			fftModel(exponent, radix, input, result, step);
			fftModelD(exponent, radix, input, result, step);
		}
	}
	free(result);
	free(input);
}

static void dctModels(void)
{
	for (unsigned trial = 0; trial < Cases; ++trial) {
		const vDSP_Length n = (vDSP_Length)16 << (trial % 3);
		for (int type = vDSP_DCT_II; type <= vDSP_DCT_IV; ++type) {
			float input[64], out[66];
			out[0] = out[n + 1] = (float)canary;
			for (vDSP_Length i = 0; i < n; ++i)
				out[i + 1] = input[i] = (float)sample();
			vDSP_DFT_Setup setup = vDSP_DCT_CreateSetup(NULL, n, (vDSP_DCT_Type)type);
			if (!setup) {
				require(0, "DCT setup");
				continue;
			}
			vDSP_DCT_Execute(setup, trial & 1 ? input : out + 1, out + 1);
			for (vDSP_Length k = 0; k < n; ++k) {
				long double result = type == vDSP_DCT_III ? input[0] / 2.0L : 0;
				for (vDSP_Length j = type == vDSP_DCT_III ? 1 : 0; j < n; ++j) {
					const long double time = j + (type == vDSP_DCT_III ? 0 : 0.5L);
					const long double frequency = k + (type == vDSP_DCT_II ? 0 : 0.5L);
					result += input[j] * cosl(pi * time * frequency / n);
				}
				check(&dctFloat, "DCT", out[k + 1], result, fmaxl(1, fabsl(result)));
			}
			require(out[0] == canary && out[n + 1] == canary, "DCT guard");
			vDSP_DFT_DestroySetup(setup);
		}
	}
}

static void filters(void)
{
	const double coefficients[] = {1, 0.25, 0.125, -0.375, 0.0625};
	for (unsigned trial = 0; trial < Cases; ++trial) {
		double in[Slots], out[Slots], copied[Slots];
		const vDSP_Stride is = stride(), os = stride();
		const double *input[] = {in + Origin};
		double *output[] = {out + Origin}, *duplicate[] = {copied + Origin};
		const vDSP_Length n = trial % 18;
		for (unsigned i = 0; i < Slots; ++i) {
			in[i] = sample(); out[i] = canary; copied[i] = canary;
		}
		vDSP_biquadm_SetupD setup = vDSP_biquadm_CreateSetupD(coefficients, 1, 1);
		vDSP_biquadm_SetupD other = vDSP_biquadm_CreateSetupD(coefficients, 1, 1);
		if (!setup || !other) {
			require(0, "biquadm setup");
			vDSP_biquadm_DestroySetupD(other);
			vDSP_biquadm_DestroySetupD(setup);
			continue;
		}
		const vDSP_Length split = n / 2;
		vDSP_biquadmD(setup, input, is, output, os, split);
		vDSP_biquadm_CopyStateD(other, setup);
		const double *tail[] = {input[0] + (vDSP_Stride)split * is};
		double *outTail[] = {output[0] + (vDSP_Stride)split * os};
		double *copyTail[] = {duplicate[0] + (vDSP_Stride)split * os};
		vDSP_biquadmD(setup, tail, is, outTail, os, n - split);
		vDSP_biquadmD(other, tail, is, copyTail, os, n - split);
		for (vDSP_Length i = 0; i < n; ++i) {
			const vDSP_Stride j = (vDSP_Stride)i;
			long double expected = input[0][j * is];
			if (i >= 1)
				expected += coefficients[1] * input[0][(j - 1) * is] - coefficients[3] * output[0][(j - 1) * os];
			if (i >= 2)
				expected += coefficients[2] * input[0][(j - 2) * is] - coefficients[4] * output[0][(j - 2) * os];
			check(&biquadDouble, "biquadmD", output[0][j * os], expected, 1);
			if (i >= split)
				check(&biquadDouble, "biquadmD copied state", duplicate[0][j * os], expected, 1);
		}
		vDSP_biquadm_ResetStateD(other);
		vDSP_biquadmD(other, input, is, duplicate, os, n);
		for (vDSP_Stride i = 0; i < Slots; ++i) {
			const vDSP_Stride j = i - Origin;
			if (j % os || j / os < 0 || (vDSP_Length)(j / os) >= n)
				require(out[i] == canary && copied[i] == canary, "biquadm guard");
			else
				check(&biquadDouble, "biquadmD reset", copied[i], out[i], 1);
		}
		vDSP_biquadm_DestroySetupD(other);
		vDSP_biquadm_DestroySetupD(setup);
	}
}

#define COMPLEX_MODEL(T,S,SPLIT,G) \
static void complexVectors##S(void) \
{ \
	for (unsigned trial = 0; trial < Cases; ++trial) { \
		const vDSP_Length n = trial % 18; \
		const vDSP_Stride aStep = stride(), bStep = stride(), cStep = stride(), oStep = stride(); \
		T source[6][Slots], outR[Slots], outI[Slots]; \
		const SPLIT a = {source[0] + Origin, source[1] + Origin}; \
		const SPLIT b = {source[2] + Origin, source[3] + Origin}; \
		const SPLIT c = {source[4] + Origin, source[5] + Origin}; \
		const SPLIT out = {outR + Origin, outI + Origin}; \
		for (unsigned j = 0; j < Slots; ++j) { \
			for (unsigned k = 0; k < 6; ++k) \
				source[k][j] = (T)(sample() + (k == 2 ? 1.125 : 0)); \
		} \
		for (unsigned op = 0; op < 14; ++op) { \
			for (unsigned j = 0; j < Slots; ++j) \
				outR[j] = outI[j] = (T)canary; \
			switch (op) { \
			case 0: FN(zvmov,S)(&a, aStep, &out, oStep, n); break; \
			case 1: FN(zvneg,S)(&a, aStep, &out, oStep, n); break; \
			case 2: FN(zvconj,S)(&a, aStep, &out, oStep, n); break; \
			case 3: FN(zvadd,S)(&a, aStep, &b, bStep, &out, oStep, n); break; \
			case 4: FN(zvsub,S)(&a, aStep, &b, bStep, &out, oStep, n); break; \
			case 5: FN(zvdiv,S)(&b, bStep, &a, aStep, &out, oStep, n); break; \
			case 6: FN(zvcmul,S)(&a, aStep, &b, bStep, &out, oStep, n); break; \
			case 7: FN(zvmul,S)(&a, aStep, &b, bStep, &out, oStep, n, trial & 1 ? -1 : 1); break; \
			case 8: FN(zvma,S)(&a, aStep, &b, bStep, &c, cStep, &out, oStep, n); break; \
			case 9: FN(zvcma,S)(&a, aStep, &b, bStep, &c, cStep, &out, oStep, n); break; \
			case 10: FN(zrvadd,S)(&a, aStep, b.realp, bStep, &out, oStep, n); break; \
			case 11: FN(zrvsub,S)(&a, aStep, b.realp, bStep, &out, oStep, n); break; \
			case 12: FN(zrvmul,S)(&a, aStep, b.realp, bStep, &out, oStep, n); break; \
			case 13: FN(zrvdiv,S)(&a, aStep, b.realp, bStep, &out, oStep, n); break; \
			} \
			for (vDSP_Length j = 0; j < n; ++j) { \
				const vDSP_Stride k = (vDSP_Stride)j; \
				const long double complex x = a.realp[k * aStep] + a.imagp[k * aStep] * I; \
				const long double complex y = b.realp[k * bStep] + b.imagp[k * bStep] * I; \
				const long double complex z = c.realp[k * cStep] + c.imagp[k * cStep] * I; \
				long double complex result = 0; \
				switch (op) { \
				case 0: result = x; break; \
				case 1: result = -x; break; \
				case 2: result = conjl(x); break; \
				case 3: result = x + y; break; \
				case 4: result = x - y; break; \
				case 5: result = x / y; break; \
				case 6: result = conjl(x) * y; break; \
				case 7: result = (trial & 1 ? conjl(x) : x) * y; break; \
				case 8: result = x * y + z; break; \
				case 9: result = conjl(x) * y + z; break; \
				case 10: result = x + creall(y); break; \
				case 11: result = x - creall(y); break; \
				case 12: result = x * creall(y); break; \
				case 13: result = x / creall(y); break; \
				} \
				check(&G, "split complex real", out.realp[k * oStep], creall(result), fmaxl(1, fabsl(creall(result)))); \
				check(&G, "split complex imaginary", out.imagp[k * oStep], cimagl(result), fmaxl(1, fabsl(cimagl(result)))); \
			} \
			for (vDSP_Stride j = 0; j < Slots; ++j) { \
				const vDSP_Stride k = j - Origin; \
				if (k % oStep || k / oStep < 0 || (vDSP_Length)(k / oStep) >= n) \
					require(outR[j] == (T)canary && outI[j] == (T)canary, "complex vector guard"); \
			} \
		} \
	} \
}
COMPLEX_MODEL(float, , DSPSplitComplex, vectorFloat)
COMPLEX_MODEL(double, D, DSPDoubleSplitComplex, vectorDouble)

#define REAL_FFT_MODEL(T,S,SPLIT,SETUP,G) \
static void realFFTModel##S(void) \
{ \
	Pair input[1024], reference[1024]; \
	T r[3074], j[3074], bufferR[1024], bufferI[1024]; \
	for (unsigned trial = 0; trial < Cases + 10; ++trial) { \
		const unsigned exponent = trial < Cases ? trial % 5 + 1 : trial - Cases + 1; \
		const vDSP_Length n = (vDSP_Length)1 << exponent; \
		const vDSP_Stride step = stride(), pitch = step < 0 ? -step : step; \
		const vDSP_Stride first = step > 0 ? 1 : 1 + ((vDSP_Stride)n / 2 - 1) * pitch; \
		const SPLIT data = {r + first, j + first}; \
		const SPLIT scratch = {bufferR, bufferI}; \
		SETUP setup = FN(create_fftsetup,S)(exponent, kFFTRadix2); \
		if (!setup) { require(0, "real FFT setup"); continue; } \
		for (size_t i = 0; i < sizeof(r) / sizeof(*r); ++i) \
			r[i] = j[i] = (T)canary; \
		for (vDSP_Length i = 0; i < n; ++i) \
			input[i] = (Pair){sample(), 0}; \
		for (vDSP_Length i = 0; i < n / 2; ++i) { \
			const vDSP_Stride index = (vDSP_Stride)i * step; \
			data.realp[index] = (T)input[2 * i].re; \
			data.imagp[index] = (T)input[2 * i + 1].re; \
		} \
		directDFT(input, reference, n); \
		FN(fft_zript,S)(setup, &data, step, &scratch, exponent, kFFTDirection_Forward); \
		for (vDSP_Length i = 0; i < n / 2; ++i) { \
			const vDSP_Stride index = (vDSP_Stride)i * step; \
			check(&G, "forward real FFT, real", data.realp[index], 2 * reference[i].re, n); \
			check(&G, "forward real FFT, imaginary", data.imagp[index], 2 * (i ? reference[i].im : reference[n / 2].re), n); \
		} \
		FN(fft_zript,S)(setup, &data, step, &scratch, exponent, kFFTDirection_Inverse); \
		for (vDSP_Length i = 0; i < n / 2; ++i) { \
			const vDSP_Stride index = (vDSP_Stride)i * step; \
			check(&G, "inverse real FFT, even", data.realp[index], 2 * n * input[2 * i].re, n); \
			check(&G, "inverse real FFT, odd", data.imagp[index], 2 * n * input[2 * i + 1].re, n); \
		} \
		for (vDSP_Stride i = 0; i < (vDSP_Stride)(sizeof(r) / sizeof(*r)); ++i) \
			if (i == 0 || (i - 1) % pitch || i > first + (step > 0 ? ((vDSP_Stride)n / 2 - 1) * pitch : 0)) \
				require(r[i] == (T)canary && j[i] == (T)canary, "real FFT guard"); \
		FN(destroy_fftsetup,S)(setup); \
	} \
}
REAL_FFT_MODEL(float, , DSPSplitComplex, FFTSetup, fftFloat)
REAL_FFT_MODEL(double, D, DSPDoubleSplitComplex, FFTSetupD, fftDouble)

static void fft2DModels(void)
{
	enum { W = 8, H = 4 };
	for (unsigned trial = 0; trial < Cases; ++trial) {
		Pair in[W * H];
		double r[W * H + 2], j[W * H + 2], outR[W * H + 2], outI[W * H + 2];
		double bufferR[W * H], bufferI[W * H];
		r[0] = r[W * H + 1] = j[0] = j[W * H + 1] = canary;
		outR[0] = outR[W * H + 1] = outI[0] = outI[W * H + 1] = canary;
		const DSPDoubleSplitComplex data = {r + 1, j + 1}, out = {outR + 1, outI + 1};
		const DSPDoubleSplitComplex buffer = {bufferR, bufferI};
		for (unsigned i = 0; i < W * H; ++i) {
			in[i] = (Pair){sample(), sample()};
			data.realp[i] = (double)in[i].re;
			data.imagp[i] = (double)in[i].im;
		}
		FFTSetupD setup = vDSP_create_fftsetupD(3, kFFTRadix2);
		if (!setup) { require(0, "FFT2D setup"); continue; }
		vDSP_fft2d_zoptD(setup, &data, 1, W, &out, 1, W, &buffer, 3, 2, kFFTDirection_Forward);
		for (unsigned y = 0; y < H; ++y) {
			for (unsigned x = 0; x < W; ++x) {
				long double re = 0, im = 0;
				for (unsigned b = 0; b < H; ++b) {
					for (unsigned a = 0; a < W; ++a) {
						const long double angle = -2 * pi * ((long double)x * a / W + (long double)y * b / H);
						const Pair value = in[b * W + a];
						re += value.re * cosl(angle) - value.im * sinl(angle);
						im += value.re * sinl(angle) + value.im * cosl(angle);
					}
				}
				check(&fftDouble, "2D FFT real", out.realp[y * W + x], re, W * H);
				check(&fftDouble, "2D FFT imaginary", out.imagp[y * W + x], im, W * H);
			}
		}
		require(outR[0] == canary && outR[W * H + 1] == canary, "2D FFT real guard");
		require(outI[0] == canary && outI[W * H + 1] == canary, "2D FFT imaginary guard");
		vDSP_destroy_fftsetupD(setup);
	}
}

static void doubleDFTModel(void)
{
	enum { Max = 320 };
	Pair input[Max], reference[Max];
	double re[Max + 2], im[Max + 2];
	double even[Max + 2], odd[Max + 2];
	for (unsigned trial = 0; trial < Cases; ++trial) {
		const vDSP_Length radix = 2 * (trial % 3) + 1;
		const vDSP_Length n = radix * ((vDSP_Length)1 << (trial % 4 + 3));

		for (vDSP_Length i = 0; i < n; ++i)
			input[i] = (Pair){sample(), sample()};
		directDFT(input, reference, n);
		for (int direction = -1; direction <= 1; direction += 2) {
			vDSP_DFT_SetupD setup = vDSP_DFT_zop_CreateSetupD(NULL, n, (vDSP_DFT_Direction)direction);
			if (!setup) { require(0, "could not create complex DFT setup"); continue; }
			for (vDSP_Length i = 0; i < n; ++i) {
				re[i + 1] = (double)input[i].re;
				im[i + 1] = (double)input[i].im;
			}
			re[0] = im[0] = re[n + 1] = im[n + 1] = canary;
			vDSP_DFT_ExecuteD(setup, re + 1, im + 1, re + 1, im + 1);
			for (vDSP_Length i = 0; i < n; ++i) {
				const Pair expected = reference[direction > 0 || !i ? i : n - i];
				check(&fftDouble, "in-place DFT real", re[i + 1], expected.re, n);
				check(&fftDouble, "in-place DFT imaginary", im[i + 1], expected.im, n);
			}
			require(re[0] == canary && re[n + 1] == canary && im[0] == canary && im[n + 1] == canary,
			        "complex DFT guard");
			vDSP_DFT_DestroySetupD(setup);
		}
		for (vDSP_Length i = 0; i < n; ++i)
			input[i].im = 0;
		directDFT(input, reference, n);
		const vDSP_Length half = n / 2;
		vDSP_DFT_SetupD forward = vDSP_DFT_zrop_CreateSetupD(NULL, n, vDSP_DFT_FORWARD);
		vDSP_DFT_SetupD inverse = vDSP_DFT_zrop_CreateSetupD(forward, n, vDSP_DFT_INVERSE);
		if (!forward || !inverse) {
			require(0, "could not create real DFT setup");
			vDSP_DFT_DestroySetupD(inverse);
			vDSP_DFT_DestroySetupD(forward);
			continue;
		}
		for (vDSP_Length i = 0; i < half; ++i) {
			even[i + 1] = (double)input[2 * i].re;
			odd[i + 1] = (double)input[2 * i + 1].re;
		}
		re[0] = im[0] = re[half + 1] = im[half + 1] = canary;
		even[0] = odd[0] = even[half + 1] = odd[half + 1] = canary;
		vDSP_DFT_ExecuteD(forward, even + 1, odd + 1, re + 1, im + 1);
		for (vDSP_Length i = 0; i < half; ++i) {
			check(&fftDouble, "real forward DFT real", re[i + 1], 2 * reference[i].re, n);
			check(&fftDouble, "real forward DFT imaginary", im[i + 1],
			      2 * (i ? reference[i].im : reference[half].re), n);
		}
		vDSP_DFT_ExecuteD(inverse, re + 1, im + 1, even + 1, odd + 1);
		for (vDSP_Length i = 0; i < half; ++i) {
			check(&fftDouble, "real inverse DFT even", even[i + 1], 2 * n * input[2 * i].re, n);
			check(&fftDouble, "real inverse DFT odd", odd[i + 1], 2 * n * input[2 * i + 1].re, n);
		}
		require(re[0] == canary && re[half + 1] == canary && im[0] == canary && im[half + 1] == canary,
		        "real forward DFT guard");
		require(even[0] == canary && even[half + 1] == canary && odd[0] == canary && odd[half + 1] == canary,
		        "real inverse DFT guard");
		vDSP_DFT_DestroySetupD(inverse);
		vDSP_DFT_DestroySetupD(forward);
	}
}

int main(void)
{
	vectors();
	vectorsD();
	conversions();
	traps();
	complexVectors();
	complexVectorsD();
	matrices();
	matricesD();
	fftModels();
	realFFTModel();
	realFFTModelD();
	fft2DModels();
	doubleDFTModel();
	dctModels();
	filters();
	const Group *const groups[] = {
		&vectorFloat, &vectorDouble, &integerModel, &matrixFloat, &matrixDouble,
		&fftFloat, &fftDouble, &dctFloat, &biquadDouble,
	};
	for (size_t i = 0; i < sizeof(groups) / sizeof(*groups); ++i)
		printf("%s: %lu checks, tolerance %.8Lg, largest error %.8Lg\n",
		       groups[i]->name, groups[i]->tests, groups[i]->tolerance, groups[i]->worst);
	printf("vDSP model: %u failures\n", errors);
	return errors != 0;
}
