/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 The 122 legacy (un-prefixed) vDSP names that Apple's libvDSP exports only in its
 i386 slice, because vecLib/vDSP.h includes <vecLib/vDSP_translate.h> for 32-bit
 builds and that header renames vDSP_fft3_zop to fft3_zop and so on.  A 32-bit
 program built against an SDK older than 10.11 therefore imports these names, so
 the i386 slice must export them exactly like Apple's does.

 The declarations are in include/vDSP/vDSP.h; this file holds the definitions.
 Mechanically derived; regenerate with the i386 export block of the SDK's libvDSP.tbd
 and the legacy prototypes in Apple's vecLib/vDSP.h, never by hand.
*/

#include <vDSP/vDSP.h>
#include <stdlib.h>
#include <stdio.h>

#if defined(__i386__)

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
	verbose = getenv("STUB_VERBOSE") != NULL;
}

/**  32-bit-era name of vDSP_conv(); see Apple's vecLib/vDSP_translate.h. */
void conv(const float *__A, vDSP_Stride __IA, const float *__F, vDSP_Stride __IF, float *__C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P)
{
	vDSP_conv(__A, __IA, __F, __IF, __C, __IC, __N, __P);
}

/**  32-bit-era name of vDSP_convD(); see Apple's vecLib/vDSP_translate.h. */
void convD(const double *__A, vDSP_Stride __IA, const double *__F, vDSP_Stride __IF, double *__C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P)
{
	vDSP_convD(__A, __IA, __F, __IF, __C, __IC, __N, __P);
}

/**  32-bit-era name of vDSP_create_fftsetup(); see Apple's vecLib/vDSP_translate.h. */
FFTSetup create_fftsetup(vDSP_Length __Log2n, FFTRadix __Radix)
{
	return vDSP_create_fftsetup(__Log2n, __Radix);
}

FFTSetupD create_fftsetupD(vDSP_Length log2n, FFTRadix radix)
{
	return vDSP_create_fftsetupD(log2n, radix);
}

/**  32-bit-era name of vDSP_ctoz(); see Apple's vecLib/vDSP_translate.h. */
void ctoz(const DSPComplex *__C, vDSP_Stride __IC, const DSPSplitComplex *__Z, vDSP_Stride __IZ, vDSP_Length __N)
{
	vDSP_ctoz(__C, __IC, __Z, __IZ, __N);
}

void ctozD(const DSPDoubleComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_ctozD(a, ia, out, iout, n);
}

/**  32-bit-era name of vDSP_destroy_fftsetup(); see Apple's vecLib/vDSP_translate.h. */
void destroy_fftsetup(FFTSetup __setup)
{
	vDSP_destroy_fftsetup(__setup);
}

void destroy_fftsetupD(FFTSetupD setup)
{
	vDSP_destroy_fftsetupD(setup);
}

/**  32-bit-era name of vDSP_dotpr(); see Apple's vecLib/vDSP_translate.h. */
void dotpr(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Length __N)
{
	vDSP_dotpr(__A, __IA, __B, __IB, __C, __N);
}

/**  32-bit-era name of vDSP_dotprD(); see Apple's vecLib/vDSP_translate.h. */
void dotprD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Length __N)
{
	vDSP_dotprD(__A, __IA, __B, __IB, __C, __N);
}

void f3x3(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out)
{
	vDSP_f3x3(a, rows, columns, kernel, out);
}

void f3x3D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out)
{
	vDSP_f3x3D(a, rows, columns, kernel, out);
}

void f5x5(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out)
{
	vDSP_f5x5(a, rows, columns, kernel, out);
}

void f5x5D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out)
{
	vDSP_f5x5D(a, rows, columns, kernel, out);
}

void fft2d_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zip(setup, data, idata, dataDistance, log2columns, log2rows, direction);
}

void fft2d_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zipD(setup, data, idata, dataDistance, log2columns, log2rows, direction);
}

void fft2d_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zipt(setup, data, idata, dataDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_ziptD(setup, data, idata, dataDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zop(setup, input, iinput, inputDistance, out, iout, outDistance, log2columns, log2rows, direction);
}

void fft2d_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zopD(setup, input, iinput, inputDistance, out, iout, outDistance, log2columns, log2rows, direction);
}

void fft2d_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zopt(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zoptD(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zrip(setup, data, idata, dataDistance, log2columns, log2rows, direction);
}

void fft2d_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zripD(setup, data, idata, dataDistance, log2columns, log2rows, direction);
}

void fft2d_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zript(setup, data, idata, dataDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zriptD(setup, data, idata, dataDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zrop(setup, input, iinput, inputDistance, out, iout, outDistance, log2columns, log2rows, direction);
}

void fft2d_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zropD(setup, input, iinput, inputDistance, out, iout, outDistance, log2columns, log2rows, direction);
}

void fft2d_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zropt(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2columns, log2rows, direction);
}

void fft2d_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction)
{
	vDSP_fft2d_zroptD(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2columns, log2rows, direction);
}

void fft3_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft3_zop(setup, input, iinput, out, iout, log2n, direction);
}

void fft3_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft3_zopD(setup, input, iinput, out, iout, log2n, direction);
}

void fft5_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft5_zop(setup, input, iinput, out, iout, log2n, direction);
}

void fft5_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft5_zopD(setup, input, iinput, out, iout, log2n, direction);
}

/*  vDSP_fft_cip - the Apple declared no prototype and there is no vDSP_ counterpart.  Stub, like its counterpart; forward to it once implemented. */
void* fft_cip(void)
{
	if (verbose) puts("STUB: fft_cip called");
	return NULL;
}

/*  vDSP_fft_cipt - the Apple declared no prototype and there is no vDSP_ counterpart.  Stub, like its counterpart; forward to it once implemented. */
void* fft_cipt(void)
{
	if (verbose) puts("STUB: fft_cipt called");
	return NULL;
}

/*  vDSP_fft_cop - the Apple declared no prototype and there is no vDSP_ counterpart.  Stub, like its counterpart; forward to it once implemented. */
void* fft_cop(void)
{
	if (verbose) puts("STUB: fft_cop called");
	return NULL;
}

/*  vDSP_fft_copt - the Apple declared no prototype and there is no vDSP_ counterpart.  Stub, like its counterpart; forward to it once implemented. */
void* fft_copt(void)
{
	if (verbose) puts("STUB: fft_copt called");
	return NULL;
}

/**  32-bit-era name of vDSP_fft_zip(); see Apple's vecLib/vDSP_translate.h. */
void fft_zip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction)
{
	vDSP_fft_zip(__Setup, __C, __IC, __Log2N, __Direction);
}

void fft_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zipD(setup, data, idata, log2n, direction);
}

void fft_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zipt(setup, data, idata, scratch, log2n, direction);
}

void fft_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_ziptD(setup, data, idata, scratch, log2n, direction);
}

void fft_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zop(setup, input, iinput, out, iout, log2n, direction);
}

void fft_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zopD(setup, input, iinput, out, iout, log2n, direction);
}

void fft_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zopt(setup, input, iinput, out, iout, scratch, log2n, direction);
}

void fft_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zoptD(setup, input, iinput, out, iout, scratch, log2n, direction);
}

/**  32-bit-era name of vDSP_fft_zrip(); see Apple's vecLib/vDSP_translate.h. */
void fft_zrip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction)
{
	vDSP_fft_zrip(__Setup, __C, __IC, __Log2N, __Direction);
}

void fft_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zripD(setup, data, idata, log2n, direction);
}

void fft_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zript(setup, data, idata, scratch, log2n, direction);
}

void fft_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zriptD(setup, data, idata, scratch, log2n, direction);
}

void fft_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zrop(setup, input, iinput, out, iout, log2n, direction);
}

void fft_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zropD(setup, input, iinput, out, iout, log2n, direction);
}

void fft_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zropt(setup, input, iinput, out, iout, scratch, log2n, direction);
}

void fft_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction)
{
	vDSP_fft_zroptD(setup, input, iinput, out, iout, scratch, log2n, direction);
}

void fftm_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zip(setup, data, idata, dataDistance, log2n, count, direction);
}

void fftm_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zipD(setup, data, idata, dataDistance, log2n, count, direction);
}

void fftm_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zipt(setup, data, idata, dataDistance, scratch, log2n, count, direction);
}

void fftm_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_ziptD(setup, data, idata, dataDistance, scratch, log2n, count, direction);
}

void fftm_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zop(setup, input, iinput, inputDistance, out, iout, outDistance, log2n, count, direction);
}

void fftm_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zopD(setup, input, iinput, inputDistance, out, iout, outDistance, log2n, count, direction);
}

void fftm_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zopt(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2n, count, direction);
}

void fftm_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zoptD(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2n, count, direction);
}

void fftm_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zrip(setup, data, idata, dataDistance, log2n, count, direction);
}

void fftm_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zripD(setup, data, idata, dataDistance, log2n, count, direction);
}

void fftm_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zript(setup, data, idata, dataDistance, scratch, log2n, count, direction);
}

void fftm_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zriptD(setup, data, idata, dataDistance, scratch, log2n, count, direction);
}

void fftm_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zrop(setup, input, iinput, inputDistance, out, iout, outDistance, log2n, count, direction);
}

void fftm_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zropD(setup, input, iinput, inputDistance, out, iout, outDistance, log2n, count, direction);
}

void fftm_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zropt(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2n, count, direction);
}

void fftm_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction)
{
	vDSP_fftm_zroptD(setup, input, iinput, inputDistance, out, iout, outDistance, scratch, log2n, count, direction);
}

void imgfir(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out, vDSP_Length height, vDSP_Length width)
{
	vDSP_imgfir(a, rows, columns, kernel, out, height, width);
}

void imgfirD(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out, vDSP_Length height, vDSP_Length width)
{
	vDSP_imgfirD(a, rows, columns, kernel, out, height, width);
}

void mmul(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	vDSP_mmul(a, ia, b, ib, out, iout, rows, columns, inner);
}

void mmulD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	vDSP_mmulD(a, ia, b, ib, out, iout, rows, columns, inner);
}

void mtrans(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows)
{
	vDSP_mtrans(a, ia, out, iout, columns, rows);
}

void mtransD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows)
{
	vDSP_mtransD(a, ia, out, iout, columns, rows);
}

/**  32-bit-era name of vDSP_vadd(); see Apple's vecLib/vDSP_translate.h. */
void vadd(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vadd(__A, __IA, __B, __IB, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vaddD(); see Apple's vecLib/vDSP_translate.h. */
void vaddD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vaddD(__A, __IA, __B, __IB, __C, __IC, __N);
}

void vam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_vam(a, ia, b, ib, c, ic, out, iout, n);
}

void vamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_vamD(a, ia, b, ib, c, ic, out, iout, n);
}

/**  32-bit-era name of vDSP_vmul(); see Apple's vecLib/vDSP_translate.h. */
void vmul(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vmul(__A, __IA, __B, __IB, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vmulD(); see Apple's vecLib/vDSP_translate.h. */
void vmulD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vmulD(__A, __IA, __B, __IB, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vsmul(); see Apple's vecLib/vDSP_translate.h. */
void vsmul(const float *__A, vDSP_Stride __IA, const float *__B, float *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsmul(__A, __IA, __B, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vsmulD(); see Apple's vecLib/vDSP_translate.h. */
void vsmulD(const double *__A, vDSP_Stride __IA, const double *__B, double *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsmulD(__A, __IA, __B, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vsq(); see Apple's vecLib/vDSP_translate.h. */
void vsq(const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsq(__A, __IA, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vsqD(); see Apple's vecLib/vDSP_translate.h. */
void vsqD(const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsqD(__A, __IA, __C, __IC, __N);
}

void vssq(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_vssq(a, ia, out, iout, n);
}

void vssqD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_vssqD(a, ia, out, iout, n);
}

/**  32-bit-era name of vDSP_vsub(); see Apple's vecLib/vDSP_translate.h. */
void vsub(const float *__B, vDSP_Stride __IB, const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsub(__B, __IB, __A, __IA, __C, __IC, __N);
}

/**  32-bit-era name of vDSP_vsubD(); see Apple's vecLib/vDSP_translate.h. */
void vsubD(const double *__B, vDSP_Stride __IB, const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_vsubD(__B, __IB, __A, __IA, __C, __IC, __N);
}

void zconv(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *filter, vDSP_Stride ifilter, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps)
{
	vDSP_zconv(a, ia, filter, ifilter, out, iout, n, taps);
}

void zconvD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *filter, vDSP_Stride ifilter, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps)
{
	vDSP_zconvD(a, ia, filter, ifilter, out, iout, n, taps);
}

void zdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	vDSP_zdotpr(a, ia, b, ib, out, n);
}

void zdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	vDSP_zdotprD(a, ia, b, ib, out, n);
}

void zidotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	vDSP_zidotpr(a, ia, b, ib, out, n);
}

void zidotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	vDSP_zidotprD(a, ia, b, ib, out, n);
}

/*  vDSP_zmma - the vDSP_zmma is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmma(void)
{
	if (verbose) puts("STUB: zmma called");
	return NULL;
}

/*  vDSP_zmmaD - the vDSP_zmmaD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmmaD(void)
{
	if (verbose) puts("STUB: zmmaD called");
	return NULL;
}

/*  vDSP_zmms - the vDSP_zmms is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmms(void)
{
	if (verbose) puts("STUB: zmms called");
	return NULL;
}

/*  vDSP_zmmsD - the vDSP_zmmsD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmmsD(void)
{
	if (verbose) puts("STUB: zmmsD called");
	return NULL;
}

void zmmul(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	vDSP_zmmul(a, ia, b, ib, out, iout, rows, columns, inner);
}

void zmmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner)
{
	vDSP_zmmulD(a, ia, b, ib, out, iout, rows, columns, inner);
}

/*  vDSP_zmsm - the vDSP_zmsm is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmsm(void)
{
	if (verbose) puts("STUB: zmsm called");
	return NULL;
}

/*  vDSP_zmsmD - the vDSP_zmsmD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmsmD(void)
{
	if (verbose) puts("STUB: zmsmD called");
	return NULL;
}

void zrdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n)
{
	vDSP_zrdotpr(a, ia, b, ib, out, n);
}

void zrdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n)
{
	vDSP_zrdotprD(a, ia, b, ib, out, n);
}

void zrvadd(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvadd(a, ia, b, ib, out, iout, n);
}

void zrvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvaddD(a, ia, b, ib, out, iout, n);
}

void zrvmul(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvmul(a, ia, b, ib, out, iout, n);
}

void zrvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvmulD(a, ia, b, ib, out, iout, n);
}

void zrvsub(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvsub(a, ia, b, ib, out, iout, n);
}

void zrvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zrvsubD(a, ia, b, ib, out, iout, n);
}

/**  32-bit-era name of vDSP_ztoc(); see Apple's vecLib/vDSP_translate.h. */
void ztoc(const DSPSplitComplex *__Z, vDSP_Stride __IZ, DSPComplex *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_ztoc(__Z, __IZ, __C, __IC, __N);
}

void ztocD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, DSPDoubleComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_ztocD(a, ia, out, iout, n);
}

void zvadd(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvadd(a, ia, b, ib, out, iout, n);
}

void zvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvaddD(a, ia, b, ib, out, iout, n);
}

void zvcma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvcma(a, ia, b, ib, c, ic, out, iout, n);
}

void zvcmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvcmaD(a, ia, b, ib, c, ic, out, iout, n);
}

/**  32-bit-era name of vDSP_zvmul(); see Apple's vecLib/vDSP_translate.h. */
void zvmul(const DSPSplitComplex *__A, vDSP_Stride __IA, const DSPSplitComplex *__B, vDSP_Stride __IB, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate)
{
	vDSP_zvmul(__A, __IA, __B, __IB, __C, __IC, __N, __Conjugate);
}

void zvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, int conjugate)
{
	vDSP_zvmulD(a, ia, b, ib, out, iout, n, conjugate);
}

void zvsub(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvsub(a, ia, b, ib, out, iout, n);
}

void zvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n)
{
	vDSP_zvsubD(a, ia, b, ib, out, iout, n);
}

#endif  /* __i386__; Apple exports no legacy name in any other slice. */
