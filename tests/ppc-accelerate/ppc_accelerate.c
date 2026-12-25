// Copyright (C) 2026 Lubos Dolezel
// A C program for 32-bit PowerPC (Mac OS X 10.5) that loads, with dlopen(RTLD_NOW), the CoreAudio component and vecLib
// (by the path of the top-level symlink, which programs built for old releases record) and Accelerate, and calls
// vDSP, vForce, BLAS, LAPACK and vImage functions through them with known results. The values are small integers or
// ones that have exact binary representations, so that they are compared exactly (the FFT and vForce ones with a
// tolerance). Prints a line for each check and, at the end, PASS or the number of failures.
#include <dlfcn.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef unsigned long vDSP_Length;
typedef long vDSP_Stride;
typedef struct { float *realp; float *imagp; } DSPSplitComplex;
typedef struct { void *data; unsigned long height, width; size_t rowBytes; } vImage_Buffer;

static int failures;

static void check(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

static void *load(const char *path)
{
	void *handle = dlopen(path, RTLD_NOW);
	if (handle == NULL)
		printf("%s\n", dlerror());
	check(path, handle != NULL);
	return handle;
}

#define SYMBOL(handle, name) \
	name = dlsym(handle, #name); \
	check("dlsym " #name, name != NULL); \
	if (name == NULL) return 1

int main(void)
{
	void (*vDSP_vadd)(const float *, vDSP_Stride, const float *, vDSP_Stride, float *, vDSP_Stride, vDSP_Length);
	void (*vDSP_sve)(const float *, vDSP_Stride, float *, vDSP_Length);
	void (*vDSP_dotpr)(const float *, vDSP_Stride, const float *, vDSP_Stride, float *, vDSP_Length);
	void (*vDSP_maxvi)(const float *, vDSP_Stride, float *, vDSP_Length *, vDSP_Length);
	void *(*vDSP_create_fftsetup)(vDSP_Length, int);
	void (*vDSP_fft_zip)(void *, const DSPSplitComplex *, vDSP_Stride, vDSP_Length, int);
	void (*vDSP_destroy_fftsetup)(void *);
	void (*vvsinf)(float *, const float *, const int *);
	float (*cblas_sdot)(int, const float *, int, const float *, int);
	void (*cblas_sgemv)(int, int, int, int, float, const float *, int, const float *, int, float, float *, int);
	void (*sposv_)(const char *, const int *, const int *, float *, const int *, float *, const int *, int *);
	long (*vImageConvert_Planar8toPlanarF)(const vImage_Buffer *, const vImage_Buffer *, float, float, uint32_t);
	long (*vImagePremultiplyData_ARGB16U)(const vImage_Buffer *, const vImage_Buffer *, uint32_t);
	long (*vImageConvert_ARGB8888toRGB565)(const vImage_Buffer *, const vImage_Buffer *, uint32_t);
	void *component, *veclib, *accelerate;

	component = load("/System/Library/Components/CoreAudio.component/Contents/MacOS/CoreAudio");
	veclib = load("/System/Library/Frameworks/vecLib.framework/Versions/A/vecLib");
	accelerate = load("/System/Library/Frameworks/Accelerate.framework/Versions/A/Accelerate");
	if (component == NULL || veclib == NULL || accelerate == NULL)
		return 1;

	SYMBOL(veclib, vDSP_vadd);
	SYMBOL(veclib, vDSP_sve);
	SYMBOL(veclib, vDSP_dotpr);
	SYMBOL(veclib, vDSP_maxvi);
	SYMBOL(veclib, vDSP_create_fftsetup);
	SYMBOL(veclib, vDSP_fft_zip);
	SYMBOL(veclib, vDSP_destroy_fftsetup);
	SYMBOL(veclib, vvsinf);
	SYMBOL(veclib, cblas_sdot);
	SYMBOL(veclib, cblas_sgemv);
	SYMBOL(veclib, sposv_);
	SYMBOL(accelerate, vImageConvert_Planar8toPlanarF);
	SYMBOL(accelerate, vImagePremultiplyData_ARGB16U);
	SYMBOL(accelerate, vImageConvert_ARGB8888toRGB565);

	{
		float a[5] = { 1, 2, 3, 4, 5 }, b[5] = { 10, 20, 30, 40, 50 }, c[5], sum = 0, dot = 0, max = 0;
		vDSP_Length at = 0;
		vDSP_vadd(a, 1, b, 1, c, 1, 5);
		check("vDSP_vadd", c[0] == 11 && c[1] == 22 && c[2] == 33 && c[3] == 44 && c[4] == 55);
		vDSP_sve(c, 1, &sum, 5);
		check("vDSP_sve", sum == 165);
		vDSP_dotpr(a, 1, b, 1, &dot, 5);
		check("vDSP_dotpr", dot == 550);
		vDSP_maxvi(b, 1, &max, &at, 5);
		check("vDSP_maxvi", max == 50 && at == 4);
		check("cblas_sdot", cblas_sdot(5, a, 1, b, 1) == 550);
	}

	{
		// the transform of 1, 0, -1, 0, ... (a cosine of a quarter of the sample rate) has the value 4 at bins 2 and 6
		float re[8] = { 1, 0, -1, 0, 1, 0, -1, 0 }, im[8] = { 0 };
		DSPSplitComplex split = { re, im };
		void *setup = vDSP_create_fftsetup(3, 0);
		int i, ok = setup != NULL;
		if (setup != NULL) {
			vDSP_fft_zip(setup, &split, 1, 3, 1);
			for (i = 0; i < 8; i++)
				ok &= fabsf(re[i] - (i == 2 || i == 6 ? 4.0f : 0.0f)) < 1e-5f && fabsf(im[i]) < 1e-5f;
			vDSP_destroy_fftsetup(setup);
		}
		check("vDSP_fft_zip", ok);
	}

	{
		float in[3] = { 0, 1.5707963f, -1.5707963f }, out[3];
		int count = 3;
		vvsinf(out, in, &count);
		check("vvsinf", fabsf(out[0]) < 1e-6f && fabsf(out[1] - 1) < 1e-6f && fabsf(out[2] + 1) < 1e-6f);
	}

	{
		// row-major 2x2 matrix times vector
		float a[4] = { 1, 2, 3, 4 }, x[2] = { 5, 6 }, y[2] = { 0, 0 };
		cblas_sgemv(101, 111, 2, 2, 1.0f, a, 2, x, 1, 0.0f, y, 1);
		check("cblas_sgemv", y[0] == 17 && y[1] == 39);
	}

	{
		// 2x + y = 3, x + 3y = 5 (symmetric positive definite) has x = 0.8, y = 1.4
		float a[4] = { 2, 1, 1, 3 }, b[2] = { 3, 5 };
		int n = 2, one = 1, info = -1;
		sposv_("U", &n, &one, a, &n, b, &n, &info);
		check("sposv_", info == 0 && fabsf(b[0] - 0.8f) < 1e-6f && fabsf(b[1] - 1.4f) < 1e-6f);
	}

	{
		uint8_t in[4] = { 0, 51, 102, 255 };
		float out[4];
		vImage_Buffer src = { in, 1, 4, 4 }, dst = { out, 1, 4, 16 };
		long error = vImageConvert_Planar8toPlanarF(&src, &dst, 255.0f, 0.0f, 0);
		check("vImageConvert_Planar8toPlanarF", error == 0 && out[0] == 0 && fabsf(out[1] - 51) < 1e-4f
			&& fabsf(out[2] - 102) < 1e-4f && out[3] == 255);
	}

	{
		// the elements of 16 bit pixels are in the byte order of the host, big-endian here
		uint16_t in[4] = { 32768, 65535, 1000, 0 }, out[4];
		vImage_Buffer src = { in, 1, 1, 8 }, dst = { out, 1, 1, 8 };
		long error = vImagePremultiplyData_ARGB16U(&src, &dst, 0);
		check("vImagePremultiplyData_ARGB16U", error == 0 && out[0] == 32768 && out[1] == 32768 && out[2] == 500 && out[3] == 0);
	}

	{
		uint8_t in[8] = { 255, 255, 0, 0, 255, 0, 0, 255 };
		uint16_t out[2];
		vImage_Buffer src = { in, 1, 2, 8 }, dst = { out, 1, 2, 4 };
		long error = vImageConvert_ARGB8888toRGB565(&src, &dst, 0);
		check("vImageConvert_ARGB8888toRGB565", error == 0 && out[0] == 0xf800 && out[1] == 0x001f);
	}

	if (failures == 0)
		printf("PASS\n");
	else
		printf("FAIL: %d checks\n", failures);
	return failures != 0;
}
