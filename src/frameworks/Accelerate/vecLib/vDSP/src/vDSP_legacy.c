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

/*  vDSP_create_fftsetupD - the vDSP_create_fftsetupD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* create_fftsetupD(void)
{
	if (verbose) puts("STUB: create_fftsetupD called");
	return NULL;
}

/**  32-bit-era name of vDSP_ctoz(); see Apple's vecLib/vDSP_translate.h. */
void ctoz(const DSPComplex *__C, vDSP_Stride __IC, const DSPSplitComplex *__Z, vDSP_Stride __IZ, vDSP_Length __N)
{
	vDSP_ctoz(__C, __IC, __Z, __IZ, __N);
}

/*  vDSP_ctozD - the vDSP_ctozD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* ctozD(void)
{
	if (verbose) puts("STUB: ctozD called");
	return NULL;
}

/**  32-bit-era name of vDSP_destroy_fftsetup(); see Apple's vecLib/vDSP_translate.h. */
void destroy_fftsetup(FFTSetup __setup)
{
	vDSP_destroy_fftsetup(__setup);
}

/*  vDSP_destroy_fftsetupD - the vDSP_destroy_fftsetupD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* destroy_fftsetupD(void)
{
	if (verbose) puts("STUB: destroy_fftsetupD called");
	return NULL;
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

/*  vDSP_f3x3 - the vDSP_f3x3 is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* f3x3(void)
{
	if (verbose) puts("STUB: f3x3 called");
	return NULL;
}

/*  vDSP_f3x3D - the vDSP_f3x3D is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* f3x3D(void)
{
	if (verbose) puts("STUB: f3x3D called");
	return NULL;
}

/*  vDSP_f5x5 - the vDSP_f5x5 is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* f5x5(void)
{
	if (verbose) puts("STUB: f5x5 called");
	return NULL;
}

/*  vDSP_f5x5D - the vDSP_f5x5D is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* f5x5D(void)
{
	if (verbose) puts("STUB: f5x5D called");
	return NULL;
}

/*  vDSP_fft2d_zip - the vDSP_fft2d_zip is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zip(void)
{
	if (verbose) puts("STUB: fft2d_zip called");
	return NULL;
}

/*  vDSP_fft2d_zipD - the vDSP_fft2d_zipD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zipD(void)
{
	if (verbose) puts("STUB: fft2d_zipD called");
	return NULL;
}

/*  vDSP_fft2d_zipt - the vDSP_fft2d_zipt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zipt(void)
{
	if (verbose) puts("STUB: fft2d_zipt called");
	return NULL;
}

/*  vDSP_fft2d_ziptD - the vDSP_fft2d_ziptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_ziptD(void)
{
	if (verbose) puts("STUB: fft2d_ziptD called");
	return NULL;
}

/*  vDSP_fft2d_zop - the vDSP_fft2d_zop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zop(void)
{
	if (verbose) puts("STUB: fft2d_zop called");
	return NULL;
}

/*  vDSP_fft2d_zopD - the vDSP_fft2d_zopD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zopD(void)
{
	if (verbose) puts("STUB: fft2d_zopD called");
	return NULL;
}

/*  vDSP_fft2d_zopt - the vDSP_fft2d_zopt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zopt(void)
{
	if (verbose) puts("STUB: fft2d_zopt called");
	return NULL;
}

/*  vDSP_fft2d_zoptD - the vDSP_fft2d_zoptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zoptD(void)
{
	if (verbose) puts("STUB: fft2d_zoptD called");
	return NULL;
}

/*  vDSP_fft2d_zrip - the vDSP_fft2d_zrip is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zrip(void)
{
	if (verbose) puts("STUB: fft2d_zrip called");
	return NULL;
}

/*  vDSP_fft2d_zripD - the vDSP_fft2d_zripD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zripD(void)
{
	if (verbose) puts("STUB: fft2d_zripD called");
	return NULL;
}

/*  vDSP_fft2d_zript - the vDSP_fft2d_zript is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zript(void)
{
	if (verbose) puts("STUB: fft2d_zript called");
	return NULL;
}

/*  vDSP_fft2d_zriptD - the vDSP_fft2d_zriptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zriptD(void)
{
	if (verbose) puts("STUB: fft2d_zriptD called");
	return NULL;
}

/*  vDSP_fft2d_zrop - the vDSP_fft2d_zrop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zrop(void)
{
	if (verbose) puts("STUB: fft2d_zrop called");
	return NULL;
}

/*  vDSP_fft2d_zropD - the vDSP_fft2d_zropD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zropD(void)
{
	if (verbose) puts("STUB: fft2d_zropD called");
	return NULL;
}

/*  vDSP_fft2d_zropt - the vDSP_fft2d_zropt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zropt(void)
{
	if (verbose) puts("STUB: fft2d_zropt called");
	return NULL;
}

/*  vDSP_fft2d_zroptD - the vDSP_fft2d_zroptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft2d_zroptD(void)
{
	if (verbose) puts("STUB: fft2d_zroptD called");
	return NULL;
}

/*  vDSP_fft3_zop - the vDSP_fft3_zop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft3_zop(void)
{
	if (verbose) puts("STUB: fft3_zop called");
	return NULL;
}

/*  vDSP_fft3_zopD - the vDSP_fft3_zopD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft3_zopD(void)
{
	if (verbose) puts("STUB: fft3_zopD called");
	return NULL;
}

/*  vDSP_fft5_zop - the vDSP_fft5_zop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft5_zop(void)
{
	if (verbose) puts("STUB: fft5_zop called");
	return NULL;
}

/*  vDSP_fft5_zopD - the vDSP_fft5_zopD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft5_zopD(void)
{
	if (verbose) puts("STUB: fft5_zopD called");
	return NULL;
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

/*  vDSP_fft_zipD - the vDSP_fft_zipD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zipD(void)
{
	if (verbose) puts("STUB: fft_zipD called");
	return NULL;
}

/*  vDSP_fft_zipt - the vDSP_fft_zipt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zipt(void)
{
	if (verbose) puts("STUB: fft_zipt called");
	return NULL;
}

/*  vDSP_fft_ziptD - the vDSP_fft_ziptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_ziptD(void)
{
	if (verbose) puts("STUB: fft_ziptD called");
	return NULL;
}

/*  vDSP_fft_zop - the vDSP_fft_zop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zop(void)
{
	if (verbose) puts("STUB: fft_zop called");
	return NULL;
}

/*  vDSP_fft_zopD - the vDSP_fft_zopD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zopD(void)
{
	if (verbose) puts("STUB: fft_zopD called");
	return NULL;
}

/*  vDSP_fft_zopt - the vDSP_fft_zopt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zopt(void)
{
	if (verbose) puts("STUB: fft_zopt called");
	return NULL;
}

/*  vDSP_fft_zoptD - the vDSP_fft_zoptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zoptD(void)
{
	if (verbose) puts("STUB: fft_zoptD called");
	return NULL;
}

/**  32-bit-era name of vDSP_fft_zrip(); see Apple's vecLib/vDSP_translate.h. */
void fft_zrip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction)
{
	vDSP_fft_zrip(__Setup, __C, __IC, __Log2N, __Direction);
}

/*  vDSP_fft_zripD - the vDSP_fft_zripD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zripD(void)
{
	if (verbose) puts("STUB: fft_zripD called");
	return NULL;
}

/*  vDSP_fft_zript - the vDSP_fft_zript is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zript(void)
{
	if (verbose) puts("STUB: fft_zript called");
	return NULL;
}

/*  vDSP_fft_zriptD - the vDSP_fft_zriptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zriptD(void)
{
	if (verbose) puts("STUB: fft_zriptD called");
	return NULL;
}

/*  vDSP_fft_zrop - the vDSP_fft_zrop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zrop(void)
{
	if (verbose) puts("STUB: fft_zrop called");
	return NULL;
}

/*  vDSP_fft_zropD - the vDSP_fft_zropD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zropD(void)
{
	if (verbose) puts("STUB: fft_zropD called");
	return NULL;
}

/*  vDSP_fft_zropt - the vDSP_fft_zropt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zropt(void)
{
	if (verbose) puts("STUB: fft_zropt called");
	return NULL;
}

/*  vDSP_fft_zroptD - the vDSP_fft_zroptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fft_zroptD(void)
{
	if (verbose) puts("STUB: fft_zroptD called");
	return NULL;
}

/*  vDSP_fftm_zip - the vDSP_fftm_zip is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zip(void)
{
	if (verbose) puts("STUB: fftm_zip called");
	return NULL;
}

/*  vDSP_fftm_zipD - the vDSP_fftm_zipD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zipD(void)
{
	if (verbose) puts("STUB: fftm_zipD called");
	return NULL;
}

/*  vDSP_fftm_zipt - the vDSP_fftm_zipt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zipt(void)
{
	if (verbose) puts("STUB: fftm_zipt called");
	return NULL;
}

/*  vDSP_fftm_ziptD - the vDSP_fftm_ziptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_ziptD(void)
{
	if (verbose) puts("STUB: fftm_ziptD called");
	return NULL;
}

/*  vDSP_fftm_zop - the vDSP_fftm_zop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zop(void)
{
	if (verbose) puts("STUB: fftm_zop called");
	return NULL;
}

/*  vDSP_fftm_zopD - the vDSP_fftm_zopD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zopD(void)
{
	if (verbose) puts("STUB: fftm_zopD called");
	return NULL;
}

/*  vDSP_fftm_zopt - the vDSP_fftm_zopt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zopt(void)
{
	if (verbose) puts("STUB: fftm_zopt called");
	return NULL;
}

/*  vDSP_fftm_zoptD - the vDSP_fftm_zoptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zoptD(void)
{
	if (verbose) puts("STUB: fftm_zoptD called");
	return NULL;
}

/*  vDSP_fftm_zrip - the vDSP_fftm_zrip is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zrip(void)
{
	if (verbose) puts("STUB: fftm_zrip called");
	return NULL;
}

/*  vDSP_fftm_zripD - the vDSP_fftm_zripD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zripD(void)
{
	if (verbose) puts("STUB: fftm_zripD called");
	return NULL;
}

/*  vDSP_fftm_zript - the vDSP_fftm_zript is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zript(void)
{
	if (verbose) puts("STUB: fftm_zript called");
	return NULL;
}

/*  vDSP_fftm_zriptD - the vDSP_fftm_zriptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zriptD(void)
{
	if (verbose) puts("STUB: fftm_zriptD called");
	return NULL;
}

/*  vDSP_fftm_zrop - the vDSP_fftm_zrop is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zrop(void)
{
	if (verbose) puts("STUB: fftm_zrop called");
	return NULL;
}

/*  vDSP_fftm_zropD - the vDSP_fftm_zropD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zropD(void)
{
	if (verbose) puts("STUB: fftm_zropD called");
	return NULL;
}

/*  vDSP_fftm_zropt - the vDSP_fftm_zropt is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zropt(void)
{
	if (verbose) puts("STUB: fftm_zropt called");
	return NULL;
}

/*  vDSP_fftm_zroptD - the vDSP_fftm_zroptD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* fftm_zroptD(void)
{
	if (verbose) puts("STUB: fftm_zroptD called");
	return NULL;
}

/*  vDSP_imgfir - the vDSP_imgfir is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* imgfir(void)
{
	if (verbose) puts("STUB: imgfir called");
	return NULL;
}

/*  vDSP_imgfirD - the vDSP_imgfirD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* imgfirD(void)
{
	if (verbose) puts("STUB: imgfirD called");
	return NULL;
}

/*  vDSP_mmul - the vDSP_mmul is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* mmul(void)
{
	if (verbose) puts("STUB: mmul called");
	return NULL;
}

/*  vDSP_mmulD - the vDSP_mmulD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* mmulD(void)
{
	if (verbose) puts("STUB: mmulD called");
	return NULL;
}

/*  vDSP_mtrans - the vDSP_mtrans is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* mtrans(void)
{
	if (verbose) puts("STUB: mtrans called");
	return NULL;
}

/*  vDSP_mtransD - the vDSP_mtransD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* mtransD(void)
{
	if (verbose) puts("STUB: mtransD called");
	return NULL;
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

/*  vDSP_vam - the vDSP_vam is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* vam(void)
{
	if (verbose) puts("STUB: vam called");
	return NULL;
}

/*  vDSP_vamD - the vDSP_vamD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* vamD(void)
{
	if (verbose) puts("STUB: vamD called");
	return NULL;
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

/*  vDSP_vssq - the vDSP_vssq is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* vssq(void)
{
	if (verbose) puts("STUB: vssq called");
	return NULL;
}

/*  vDSP_vssqD - the vDSP_vssqD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* vssqD(void)
{
	if (verbose) puts("STUB: vssqD called");
	return NULL;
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

/*  vDSP_zconv - the vDSP_zconv is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zconv(void)
{
	if (verbose) puts("STUB: zconv called");
	return NULL;
}

/*  vDSP_zconvD - the vDSP_zconvD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zconvD(void)
{
	if (verbose) puts("STUB: zconvD called");
	return NULL;
}

/*  vDSP_zdotpr - the vDSP_zdotpr is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zdotpr(void)
{
	if (verbose) puts("STUB: zdotpr called");
	return NULL;
}

/*  vDSP_zdotprD - the vDSP_zdotprD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zdotprD(void)
{
	if (verbose) puts("STUB: zdotprD called");
	return NULL;
}

/*  vDSP_zidotpr - the vDSP_zidotpr is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zidotpr(void)
{
	if (verbose) puts("STUB: zidotpr called");
	return NULL;
}

/*  vDSP_zidotprD - the vDSP_zidotprD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zidotprD(void)
{
	if (verbose) puts("STUB: zidotprD called");
	return NULL;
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

/*  vDSP_zmmul - the vDSP_zmmul is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmmul(void)
{
	if (verbose) puts("STUB: zmmul called");
	return NULL;
}

/*  vDSP_zmmulD - the vDSP_zmmulD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zmmulD(void)
{
	if (verbose) puts("STUB: zmmulD called");
	return NULL;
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

/*  vDSP_zrdotpr - the vDSP_zrdotpr is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrdotpr(void)
{
	if (verbose) puts("STUB: zrdotpr called");
	return NULL;
}

/*  vDSP_zrdotprD - the vDSP_zrdotprD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrdotprD(void)
{
	if (verbose) puts("STUB: zrdotprD called");
	return NULL;
}

/*  vDSP_zrvadd - the vDSP_zrvadd is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvadd(void)
{
	if (verbose) puts("STUB: zrvadd called");
	return NULL;
}

/*  vDSP_zrvaddD - the vDSP_zrvaddD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvaddD(void)
{
	if (verbose) puts("STUB: zrvaddD called");
	return NULL;
}

/*  vDSP_zrvmul - the vDSP_zrvmul is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvmul(void)
{
	if (verbose) puts("STUB: zrvmul called");
	return NULL;
}

/*  vDSP_zrvmulD - the vDSP_zrvmulD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvmulD(void)
{
	if (verbose) puts("STUB: zrvmulD called");
	return NULL;
}

/*  vDSP_zrvsub - the vDSP_zrvsub is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvsub(void)
{
	if (verbose) puts("STUB: zrvsub called");
	return NULL;
}

/*  vDSP_zrvsubD - the vDSP_zrvsubD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zrvsubD(void)
{
	if (verbose) puts("STUB: zrvsubD called");
	return NULL;
}

/**  32-bit-era name of vDSP_ztoc(); see Apple's vecLib/vDSP_translate.h. */
void ztoc(const DSPSplitComplex *__Z, vDSP_Stride __IZ, DSPComplex *__C, vDSP_Stride __IC, vDSP_Length __N)
{
	vDSP_ztoc(__Z, __IZ, __C, __IC, __N);
}

/*  vDSP_ztocD - the vDSP_ztocD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* ztocD(void)
{
	if (verbose) puts("STUB: ztocD called");
	return NULL;
}

/*  vDSP_zvadd - the vDSP_zvadd is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvadd(void)
{
	if (verbose) puts("STUB: zvadd called");
	return NULL;
}

/*  vDSP_zvaddD - the vDSP_zvaddD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvaddD(void)
{
	if (verbose) puts("STUB: zvaddD called");
	return NULL;
}

/*  vDSP_zvcma - the vDSP_zvcma is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvcma(void)
{
	if (verbose) puts("STUB: zvcma called");
	return NULL;
}

/*  vDSP_zvcmaD - the vDSP_zvcmaD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvcmaD(void)
{
	if (verbose) puts("STUB: zvcmaD called");
	return NULL;
}

/**  32-bit-era name of vDSP_zvmul(); see Apple's vecLib/vDSP_translate.h. */
void zvmul(const DSPSplitComplex *__A, vDSP_Stride __IA, const DSPSplitComplex *__B, vDSP_Stride __IB, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate)
{
	vDSP_zvmul(__A, __IA, __B, __IB, __C, __IC, __N, __Conjugate);
}

/*  vDSP_zvmulD - the vDSP_zvmulD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvmulD(void)
{
	if (verbose) puts("STUB: zvmulD called");
	return NULL;
}

/*  vDSP_zvsub - the vDSP_zvsub is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvsub(void)
{
	if (verbose) puts("STUB: zvsub called");
	return NULL;
}

/*  vDSP_zvsubD - the vDSP_zvsubD is still a stub.  Stub, like its counterpart; forward to it once implemented. */
void* zvsubD(void)
{
	if (verbose) puts("STUB: zvsubD called");
	return NULL;
}

#endif  /* __i386__; Apple exports no legacy name in any other slice. */
