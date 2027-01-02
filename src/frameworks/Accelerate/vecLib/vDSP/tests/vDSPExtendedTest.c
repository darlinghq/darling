/*
 This file is part of Darling.
 Copyright (C) 2027 Lubos Dolezel
*/

#if defined(__APPLE__)
#include <Accelerate/Accelerate.h>
#else
#include <vDSP/vDSP.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void near(const char *test, double got, double expected)
{
	if (!(fabs(got - expected) <= 1e-10)) {
		fprintf(stderr, "%s: %.17g, expected %.17g\n", test, got, expected);
		++failures;
	}
}

static void testStridedArithmetic(void)
{
	const double a[] = {2, -100, 8, -100, -16};
	const double b[] = {4, 2, 8};
	double out[] = {7, 7, 7, 7, 7, 7, 7};
	vDSP_vdivD(b, 1, a + 4, -2, out + 1, 2, 3);
	near("vdivD negative stride", out[1], -4);
	near("vdivD B before A", out[3], 4);
	near("vdivD fractional result", out[5], 0.25);
	for (int i = 0; i < 7; i += 2)
		near("vdivD output guard", out[i], 7);

	const double threshold = 3;
	vDSP_vthresD(a, 2, &threshold, out + 5, -2, 3);
	near("vthresD zero fill", out[5], 0);
	near("vthresD keeps values above threshold", out[3], 8);
	near("vthresD zero fill for negative input", out[1], 0);
	const vDSP_Length indices[] = {5, 1, 3};
	vDSP_vgathrD(a, indices, 1, out + 1, 2, 3);
	near("vgathrD index 5", out[1], -16);
	near("vgathrD index 1", out[3], 2);
	near("vgathrD index 3", out[5], 8);
}

static void testMatrix(void)
{
	const double a[] = {1, 2, 3, 4, 5, 6}, b[] = {2, 0, 0, 3, 5, 1};
	const double expected[] = {17, 9, 38, 21};
	double out[] = {0, 0, 0, 0, 123};
	vDSP_mmulD(a, 1, b, 1, out, 1, 2, 2, 3);
	for (int i = 0; i < 4; ++i)
		near("mmulD", out[i], expected[i]);
	near("mmulD output guard", out[4], 123);
}

static void testFFT(void)
{
	double ar[] = {1, 0, 2, 0, 3, 0, 4}, ai[7] = {0};
	double r[] = {0, 5, 0, 5, 0, 5, 0, 5}, im[] = {0, 5, 0, 5, 0, 5, 0, 5};
	const DSPDoubleSplitComplex in = {ar, ai}, out = {r, im};
	FFTSetupD setup = vDSP_create_fftsetupD(2, kFFTRadix2);
	if (!setup) {
		++failures;
		return;
	}
	vDSP_fft_zopD(setup, &in, 2, &out, 2, 2, kFFTDirection_Forward);
	const double re[] = {10, -2, -2, -2}, imag[] = {0, 2, 0, -2};
	for (int k = 0; k < 4; ++k) {
		near("fft_zopD real", r[2 * k], re[k]);
		near("fft_zopD imaginary", im[2 * k], imag[k]);
		near("fft_zopD real guard", r[2 * k + 1], 5);
		near("fft_zopD imaginary guard", im[2 * k + 1], 5);
	}
	vDSP_fft_zipD(setup, &out, 2, 2, kFFTDirection_Inverse);
	for (int k = 0; k < 4; ++k) {
		near("fft_zipD inverse real", r[2 * k], 4 * ar[2 * k]);
		near("fft_zipD inverse imaginary", im[2 * k], 0);
	}
	vDSP_destroy_fftsetupD(setup);
}

static void testRealFFT(void)
{
	double r[] = {1, 3, 91}, i[] = {2, 4, 91};
	const DSPDoubleSplitComplex in = {r, i};
	FFTSetupD setup = vDSP_create_fftsetupD(2, kFFTRadix2);
	if (!setup) {
		++failures;
		return;
	}
	vDSP_fft_zripD(setup, &in, 1, 2, kFFTDirection_Forward);
	near("real FFT doubled DC", r[0], 20);
	near("real FFT doubled Nyquist", i[0], -4);
	near("real FFT doubled real bin", r[1], -4);
	near("real FFT doubled imaginary bin", i[1], 4);
	vDSP_fft_zripD(setup, &in, 1, 2, kFFTDirection_Inverse);
	near("real FFT inverse even input 0", r[0], 8);
	near("real FFT inverse even input 2", r[1], 24);
	near("real FFT inverse odd input 1", i[0], 16);
	near("real FFT inverse odd input 3", i[1], 32);
	near("real FFT real guard", r[2], 91);
	near("real FFT imaginary guard", i[2], 91);
	vDSP_destroy_fftsetupD(setup);
}

int main(void)
{
	testStridedArithmetic();
	testMatrix();
	testFFT();
	testRealFFT();
	if (failures != 0)
		return EXIT_FAILURE;
	puts("PASS vDSP extended");
	return EXIT_SUCCESS;
}
