/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _vDSP_H_
#define _vDSP_H_

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned long vDSP_Length;
typedef long vDSP_Stride;

typedef struct {
	unsigned char bytes[3];
} vDSP_int24;

typedef struct {
	unsigned char bytes[3];
} vDSP_uint24;

typedef struct DSPComplex {
	float real;
	float imag;
} DSPComplex;

typedef struct DSPSplitComplex {
	float* realp;
	float* imagp;
} DSPSplitComplex;

typedef struct DSPDoubleComplex {
	double real;
	double imag;
} DSPDoubleComplex;

typedef struct DSPDoubleSplitComplex {
	double *realp;
	double *imagp;
} DSPDoubleSplitComplex;

typedef int FFTDirection;
typedef int FFTRadix;

enum {
	kFFTDirection_Forward = +1,
	kFFTDirection_Inverse = -1,
};

enum {
	kFFTRadix2 = 0,
	kFFTRadix3 = 1,
	kFFTRadix5 = 2,
};

typedef struct OpaqueFFTSetup* FFTSetup;
typedef struct OpaqueFFTSetupD* FFTSetupD;
typedef struct vDSP_DFT_SetupStruct* vDSP_DFT_Setup;
typedef struct vDSP_DFT_SetupStructD* vDSP_DFT_SetupD;

typedef enum vDSP_DCT_Type {
	vDSP_DCT_II = 2,
	vDSP_DCT_III = 3,
	vDSP_DCT_IV = 4,
} vDSP_DCT_Type;

typedef enum vDSP_DFT_Direction {
	vDSP_DFT_FORWARD = +1,
	vDSP_DFT_INVERSE = -1,
} vDSP_DFT_Direction;
typedef struct vDSP_biquad_SetupStruct* vDSP_biquad_Setup;
typedef struct vDSP_biquad_SetupStructD* vDSP_biquad_SetupD;
typedef struct vDSP_biquadm_SetupStruct* vDSP_biquadm_Setup;
typedef struct vDSP_biquadm_SetupStructD* vDSP_biquadm_SetupD;

void vDSP_vadd(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vaddD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsub(const float* __B, vDSP_Stride __IB, const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsubD(const double* __B, vDSP_Stride __IB, const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vmul(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vmulD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsmul(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsmulD(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsadd(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsaddD(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsma(const float* __A, vDSP_Stride __IA, const float* __B, const float* __C, vDSP_Stride __IC, float* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vsmaD(const double* __A, vDSP_Stride __IA, const double* __B, const double* __C, vDSP_Stride __IC, double* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vsmsma(const float* __A, vDSP_Stride __IA, const float* __B, const float* __C, vDSP_Stride __IC, const float* __D, float* __E, vDSP_Stride __IE, vDSP_Length __N);
void vDSP_vsmsmaD(const double* __A, vDSP_Stride __IA, const double* __B, const double* __C, vDSP_Stride __IC, const double* __D, double* __E, vDSP_Stride __IE, vDSP_Length __N);
void vDSP_svesq(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_vclip(const float* __A, vDSP_Stride __IA, const float* __B, const float* __C, float* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vclipD(const double* __A, vDSP_Stride __IA, const double* __B, const double* __C, double* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_maxmgv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_conv(const float* __A, vDSP_Stride __IA, const float* __F, vDSP_Stride __IF, float* __C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
void vDSP_deq22(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_deq22D(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vdiv(const float* __B, vDSP_Stride __IB, const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vdivD(const double* __B, vDSP_Stride __IB, const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsdiv(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsdivD(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vneg(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vnegD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vabs(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vabsD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vnabs(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vnabsD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsq(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vsqD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vma(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, const float* __C, vDSP_Stride __IC, float* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vmaD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, const double* __C, vDSP_Stride __IC, double* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vmsa(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, const float* __C, float* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vmsaD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, const double* __C, double* __D, vDSP_Stride __ID, vDSP_Length __N);
void vDSP_vmax(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vmaxD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vmin(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vminD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vthr(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vthrD(const double* __A, vDSP_Stride __IA, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vfill(const float* __A, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vfillD(const double* __A, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vclr(float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vclrD(double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vramp(const float* __A, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vrampD(const double* __A, const double* __B, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vrvrs(float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vrvrsD(double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_sve(const float* __A, vDSP_Stride __I, float* __C, vDSP_Length __N);
void vDSP_sveD(const double* __A, vDSP_Stride __I, double* __C, vDSP_Length __N);
void vDSP_svemg(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_svemgD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_svs(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_svsD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_maxv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_maxvD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_minv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_minvD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_maxvi(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length* __I, vDSP_Length __N);
void vDSP_maxviD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length* __I, vDSP_Length __N);
void vDSP_minvi(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length* __I, vDSP_Length __N);
void vDSP_minviD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length* __I, vDSP_Length __N);
void vDSP_meanv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_meanvD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_measqv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_measqvD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_rmsqv(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_rmsqvD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_mvessq(const float* __A, vDSP_Stride __IA, float* __C, vDSP_Length __N);
void vDSP_mvessqD(const double* __A, vDSP_Stride __IA, double* __C, vDSP_Length __N);
void vDSP_dotpr(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Length __N);
void vDSP_dotprD(const double* __A, vDSP_Stride __IA, const double* __B, vDSP_Stride __IB, double* __C, vDSP_Length __N);
void vDSP_ctoz(const DSPComplex* __C, vDSP_Stride __IC, const DSPSplitComplex* __Z, vDSP_Stride __IZ, vDSP_Length __N);
void vDSP_ztoc(const DSPSplitComplex* __Z, vDSP_Stride __IZ, DSPComplex* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_zvmul(const DSPSplitComplex* __A, vDSP_Stride __IA, const DSPSplitComplex* __B, vDSP_Stride __IB, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate);
FFTSetup vDSP_create_fftsetup(vDSP_Length __Log2n, FFTRadix __Radix);
void vDSP_destroy_fftsetup(FFTSetup __setup);
void vDSP_fft_zrip(FFTSetup __Setup, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);

vDSP_DFT_Setup vDSP_DCT_CreateSetup(vDSP_DFT_Setup previous, vDSP_Length length, vDSP_DCT_Type type);
void vDSP_DCT_Execute(const struct vDSP_DFT_SetupStruct *setup, const float *input, float *output);
vDSP_DFT_Setup vDSP_DFT_CreateSetup(vDSP_DFT_Setup previous, vDSP_Length length);
void vDSP_DFT_DestroySetup(vDSP_DFT_Setup __Setup);
void vDSP_DFT_DestroySetupD(vDSP_DFT_SetupD setup);
void vDSP_DFT_Execute(const struct vDSP_DFT_SetupStruct *__Setup, const float* __Ir, const float* __Ii, float* __Or, float* __Oi);
void vDSP_DFT_ExecuteD(const struct vDSP_DFT_SetupStructD *setup, const double *ir, const double *ii, double *re, double *im);
void vDSP_DFT_zop(const struct vDSP_DFT_SetupStruct *setup, const float *inputReal, const float *inputImag, vDSP_Stride inputStride, float *outputReal, float *outputImag, vDSP_Stride outputStride, vDSP_DFT_Direction direction);
vDSP_DFT_Setup vDSP_DFT_zop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction);
vDSP_DFT_SetupD vDSP_DFT_zop_CreateSetupD(vDSP_DFT_SetupD previous, vDSP_Length length, vDSP_DFT_Direction direction);
vDSP_DFT_Setup vDSP_DFT_zrop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction);
vDSP_DFT_SetupD vDSP_DFT_zrop_CreateSetupD(vDSP_DFT_SetupD previous, vDSP_Length length, vDSP_DFT_Direction direction);
void vDSP_FFT16_copv(float *output, const float *input, FFTDirection direction);
void vDSP_FFT16_zopv(float *outputReal, float *outputImag, const float *inputReal, const float *inputImag, FFTDirection direction);
void vDSP_FFT32_copv(float *output, const float *input, FFTDirection direction);
void vDSP_FFT32_zopv(float *outputReal, float *outputImag, const float *inputReal, const float *inputImag, FFTDirection direction);
void vDSP_biquad(const struct vDSP_biquad_SetupStruct * __Setup, float* __Delay, const float* __X, vDSP_Stride __IX, float* __Y, vDSP_Stride __IY, vDSP_Length __N);
void vDSP_biquadD(const struct vDSP_biquad_SetupStructD * __Setup, double* __Delay, const double* __X, vDSP_Stride __IX, double* __Y, vDSP_Stride __IY, vDSP_Length __N);
vDSP_biquad_Setup vDSP_biquad_CreateSetup(const double* __Coefficients, vDSP_Length __M);
vDSP_biquad_SetupD vDSP_biquad_CreateSetupD(const double* __Coefficients, vDSP_Length __M);
void vDSP_biquad_DestroySetup(vDSP_biquad_Setup __Setup);
void vDSP_biquad_SetCoefficientsDouble(vDSP_biquad_Setup __Setup, const double* __Coefficients, vDSP_Length __Start_sec, vDSP_Length __Nsec);
void vDSP_biquad_DestroySetupD(vDSP_biquad_SetupD __Setup);
void vDSP_biquadm(vDSP_biquadm_Setup __Setup, const float** __X, vDSP_Stride __IX, float** __Y, vDSP_Stride __IY, vDSP_Length __N);
void vDSP_biquadmD(vDSP_biquadm_SetupD setup, const double * *input, vDSP_Stride inputStride, double * *output, vDSP_Stride outputStride, vDSP_Length n);
void vDSP_biquadm_CopyState(vDSP_biquadm_Setup __Dest, const struct vDSP_biquadm_SetupStruct* __Src);
void vDSP_biquadm_CopyStateD(vDSP_biquadm_SetupD dest, const struct vDSP_biquadm_SetupStructD *src);
vDSP_biquadm_Setup vDSP_biquadm_CreateSetup(const double* __Coeffs, vDSP_Length __M, vDSP_Length __N);
vDSP_biquadm_SetupD vDSP_biquadm_CreateSetupD(const double *coeffs, vDSP_Length sections, vDSP_Length channels);
void vDSP_biquadm_DestroySetup(vDSP_biquadm_Setup __Setup);
void vDSP_biquadm_DestroySetupD(vDSP_biquadm_SetupD setup);
void vDSP_biquadm_ResetState(vDSP_biquadm_Setup __Setup);
void vDSP_biquadm_ResetStateD(vDSP_biquadm_SetupD setup);
void vDSP_biquadm_SetActiveFilters(vDSP_biquadm_Setup __Setup, const bool* __FilterStates);
void vDSP_biquadm_SetCoefficientsDouble(vDSP_biquadm_Setup __Setup, const double* __Coeffs, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetCoefficientsSingle(vDSP_biquadm_Setup __Setup, const float* __Coeffs, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetTargetsDouble(vDSP_biquadm_Setup __Setup, const double* __Targets, float __Interp_rate, float __Interp_threshold, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetTargetsSingle(vDSP_biquadm_Setup __Setup, const float* __Targets, float __Interp_rate, float __Interp_threshold, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
enum {
	vDSP_HANN_DENORM = 0,
	vDSP_HALF_WINDOW = 1,
	vDSP_HANN_NORM = 2,
};

void vDSP_blkman_window(float *out, vDSP_Length n, int flag);
void vDSP_blkman_windowD(double *out, vDSP_Length n, int flag);
void vDSP_convD(const double* __A, vDSP_Stride __IA, const double* __F, vDSP_Stride __IF, double* __C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
FFTSetupD vDSP_create_fftsetupD(vDSP_Length log2n, FFTRadix radix);
void vDSP_ctozD(const DSPDoubleComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_desamp(const float *a, vDSP_Stride factor, const float *filter, float *out, vDSP_Length n, vDSP_Length taps);
void vDSP_desampD(const double *a, vDSP_Stride factor, const double *filter, double *out, vDSP_Length n, vDSP_Length taps);
void vDSP_destroy_fftsetupD(FFTSetupD setup);
void vDSP_distancesq(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, float* C, vDSP_Length N);
void vDSP_distancesqD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, double* C, vDSP_Length N);
void vDSP_dotpr2(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *weights, vDSP_Stride iw, float *outA, float *outB, vDSP_Length n);
void vDSP_dotpr2D(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *weights, vDSP_Stride iw, double *outA, double *outB, vDSP_Length n);
void vDSP_dotpr2_s1_15(const short *a, vDSP_Stride ia, const short *b, vDSP_Stride ib, const short *weights, vDSP_Stride iw, short *outA, short *outB, vDSP_Length n);
void vDSP_dotpr2_s8_24(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib, const int *weights, vDSP_Stride iw, int *outA, int *outB, vDSP_Length n);
void vDSP_dotpr_s1_15(const short *a, vDSP_Stride ia, const short *b, vDSP_Stride ib, short *out, vDSP_Length n);
void vDSP_dotpr_s8_24(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib, int *out, vDSP_Length n);
void vDSP_f3x3(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out);
void vDSP_f3x3D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out);
void vDSP_f5x5(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out);
void vDSP_f5x5D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out);
void vDSP_fft2d_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft2d_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void vDSP_fft3_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft3_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft5_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft5_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zip(FFTSetup __Setup, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void vDSP_fft_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fft_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void vDSP_fftm_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_fftm_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void vDSP_hamm_window(float *out, vDSP_Length n, int flag);
void vDSP_hamm_windowD(double *out, vDSP_Length n, int flag);
void vDSP_hann_window(float *out, vDSP_Length n, int flag);
void vDSP_hann_windowD(double *out, vDSP_Length n, int flag);
void vDSP_imgfir(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out, vDSP_Length height, vDSP_Length width);
void vDSP_imgfirD(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out, vDSP_Length height, vDSP_Length width);
void vDSP_maxmgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n);
void vDSP_maxmgvi(const float *a, vDSP_Stride ia, float *out, vDSP_Length *index, vDSP_Length n);
void vDSP_maxmgviD(const double *a, vDSP_Stride ia, double *out, vDSP_Length *index, vDSP_Length n);
void vDSP_meamgv(const float *a, vDSP_Stride ia, float *out, vDSP_Length n);
void vDSP_meamgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n);
void vDSP_minmgv(const float *a, vDSP_Stride ia, float *out, vDSP_Length n);
void vDSP_minmgvD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n);
void vDSP_minmgvi(const float *a, vDSP_Stride ia, float *out, vDSP_Length *index, vDSP_Length n);
void vDSP_minmgviD(const double *a, vDSP_Stride ia, double *out, vDSP_Length *index, vDSP_Length n);
void vDSP_mmov(const float *a, float *out, vDSP_Length columns, vDSP_Length rows, vDSP_Length aWidth, vDSP_Length outWidth);
void vDSP_mmovD(const double *a, double *out, vDSP_Length columns, vDSP_Length rows, vDSP_Length aWidth, vDSP_Length outWidth);
void vDSP_mmul(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_mmulD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_mtrans(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows);
void vDSP_mtransD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows);
void vDSP_normalize(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, float *mean, float *deviation, vDSP_Length n);
void vDSP_normalizeD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, double *mean, double *deviation, vDSP_Length n);
void vDSP_nzcros(const float *a, vDSP_Stride ia, vDSP_Length limit, vDSP_Length *index, vDSP_Length *count, vDSP_Length n);
void vDSP_nzcrosD(const double *a, vDSP_Stride ia, vDSP_Length limit, vDSP_Length *index, vDSP_Length *count, vDSP_Length n);
void vDSP_polar(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_polarD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_rect(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_rectD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_svdiv(const float *a, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_svdivD(const double *a, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_sve_svesq(const float *a, vDSP_Stride ia, float *sum, float *squares, vDSP_Length n);
void vDSP_sve_svesqD(const double *a, vDSP_Stride ia, double *sum, double *squares, vDSP_Length n);
void vDSP_svesqD(const double *a, vDSP_Stride ia, double *out, vDSP_Length n);
void vDSP_vaam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vaamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vabsi(const int *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vaddi(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vaddsub(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *sum, vDSP_Stride isum, float *diff, vDSP_Stride idiff, vDSP_Length n);
void vDSP_vaddsubD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *sum, vDSP_Stride isum, double *diff, vDSP_Stride idiff, vDSP_Length n);
void vDSP_vam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vasbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vasbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vasm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vasmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vavlin(const float *a, vDSP_Stride ia, const float *weight, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vavlinD(const double *a, vDSP_Stride ia, const double *weight, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vclipc(const float *a, vDSP_Stride ia, const float *lower, const float *upper, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length *below, vDSP_Length *above);
void vDSP_vclipcD(const double *a, vDSP_Stride ia, const double *lower, const double *upper, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length *below, vDSP_Length *above);
void vDSP_vcmprs(const float *a, vDSP_Stride ia, const float *mask, vDSP_Stride imask, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vcmprsD(const double *a, vDSP_Stride ia, const double *mask, vDSP_Stride imask, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vdbcon(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N, unsigned int __F);
void vDSP_vdbconD(const double *a, vDSP_Stride ia, const double *reference, double *out, vDSP_Stride iout, vDSP_Length n, unsigned int flag);
void vDSP_vdist(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, float* C, vDSP_Stride IC, vDSP_Length N);
void vDSP_vdistD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, double* C, vDSP_Stride IC, vDSP_Length N);
void vDSP_vdivi(const int *b, vDSP_Stride ib, const int *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vdpsp(const double* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_venvlp(const float *a, vDSP_Stride ia, const float *lower, vDSP_Stride ilower, const float *upper, vDSP_Stride iupper, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_venvlpD(const double *a, vDSP_Stride ia, const double *lower, vDSP_Stride ilower, const double *upper, vDSP_Stride iupper, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_veqvi(const int *a, vDSP_Stride ia, const int *b, vDSP_Stride ib, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfilli(const int *a, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix16(const float *a, vDSP_Stride ia, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix16D(const double *a, vDSP_Stride ia, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix32(const float *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix32D(const double *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix8(const float *a, vDSP_Stride ia, char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfix8D(const double *a, vDSP_Stride ia, char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr16(const float *a, vDSP_Stride ia, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr16D(const double *a, vDSP_Stride ia, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr32(const float *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr32D(const double *a, vDSP_Stride ia, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr8(const float *a, vDSP_Stride ia, char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixr8D(const double *a, vDSP_Stride ia, char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru16(const float *a, vDSP_Stride ia, unsigned short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru16D(const double *a, vDSP_Stride ia, unsigned short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru32(const float *a, vDSP_Stride ia, unsigned int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru32D(const double *a, vDSP_Stride ia, unsigned int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru8(const float *a, vDSP_Stride ia, unsigned char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixru8D(const double *a, vDSP_Stride ia, unsigned char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu16(const float *a, vDSP_Stride ia, unsigned short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu16D(const double *a, vDSP_Stride ia, unsigned short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu32(const float *a, vDSP_Stride ia, unsigned int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu32D(const double *a, vDSP_Stride ia, unsigned int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu8(const float *a, vDSP_Stride ia, unsigned char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfixu8D(const double *a, vDSP_Stride ia, unsigned char *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt16(const short *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt16D(const short *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt24(const vDSP_int24 *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt32(const int *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt32D(const int *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt8(const char *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vflt8D(const char *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltsm24(const vDSP_int24 *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltsmu24(const vDSP_uint24 *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu16(const unsigned short *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu16D(const unsigned short *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu24(const vDSP_uint24 *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu32(const unsigned int *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu32D(const unsigned int *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu8(const unsigned char *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfltu8D(const unsigned char *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfrac(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vfracD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgathr(const float *a, const vDSP_Length *indices, vDSP_Stride iindices, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgathrD(const double *a, const vDSP_Length *indices, vDSP_Stride iindices, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgathra(const float *const *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgathraD(const double *const *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgen(const float* __A, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vgenD(const double *a, const double *b, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vgenp(const float *a, vDSP_Stride ia, const float *positions, vDSP_Stride ipositions, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length m);
void vDSP_vgenpD(const double *a, vDSP_Stride ia, const double *positions, vDSP_Stride ipositions, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length m);
void vDSP_viclip(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_viclipD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vindex(const float *a, const float *indices, vDSP_Stride iindices, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vindexD(const double *a, const double *indices, vDSP_Stride iindices, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vintb(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, const float* C, float* D, vDSP_Stride ID, vDSP_Length N);
void vDSP_vintbD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, const double* C, double* D, vDSP_Stride ID, vDSP_Length N);
void vDSP_vlim(const float *a, vDSP_Stride ia, const float *threshold, const float *limit, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vlimD(const double *a, vDSP_Stride ia, const double *threshold, const double *limit, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vlint(const float* A, const float* B, vDSP_Stride IB, float* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length M);
void vDSP_vlintD(const double* A, const double* B, vDSP_Stride IB, double* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length M);
void vDSP_vmaxmg(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmaxmgD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vminmg(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vminmgD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmma(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmmaD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmmsb(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmmsbD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmsb(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vmsbD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vpoly(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
void vDSP_vpolyD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length degree);
void vDSP_vpythg(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, const float* C, vDSP_Stride IC, const float* D, vDSP_Stride ID, float* E, vDSP_Stride IE, vDSP_Length N);
void vDSP_vpythgD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, const double* C, vDSP_Stride IC, const double* D, vDSP_Stride ID, double* E, vDSP_Stride IE, vDSP_Length N);
void vDSP_vqint(const float *table, const float *positions, vDSP_Stride ipositions, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length tableLength);
void vDSP_vqintD(const double *table, const double *positions, vDSP_Stride ipositions, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length tableLength);
void vDSP_vrampmul(const float *a, vDSP_Stride ia, float *start, const float *step, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmul2(const float* __I0, const float* __I1, vDSP_Stride __IS, float* __Start, const float* __Step, float* __O0, float* __O1, vDSP_Stride __OS, vDSP_Length __N);
void vDSP_vrampmul2D(const double *a, const double *b, vDSP_Stride stride, double *start, const double *step, double *outA, double *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmul2_s1_15(const short *a, const short *b, vDSP_Stride stride, short *start, const short *step, short *outA, short *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmul2_s8_24(const int *a, const int *b, vDSP_Stride stride, int *start, const int *step, int *outA, int *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmulD(const double *a, vDSP_Stride ia, double *start, const double *step, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmul_s1_15(const short *a, vDSP_Stride ia, short *start, const short *step, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmul_s8_24(const int *a, vDSP_Stride ia, int *start, const int *step, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmuladd(const float *a, vDSP_Stride ia, float *start, const float *step, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmuladd2(const float* __I0, const float* __I1, vDSP_Stride __IS, float* __Start, const float* __Step, float* __O0, float* __O1, vDSP_Stride __OS, vDSP_Length __N);
void vDSP_vrampmuladd2D(const double *a, const double *b, vDSP_Stride stride, double *start, const double *step, double *outA, double *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmuladd2_s1_15(const short *a, const short *b, vDSP_Stride stride, short *start, const short *step, short *outA, short *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmuladd2_s8_24(const int *a, const int *b, vDSP_Stride stride, int *start, const int *step, int *outA, int *outB, vDSP_Stride outStride, vDSP_Length n);
void vDSP_vrampmuladdD(const double *a, vDSP_Stride ia, double *start, const double *step, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmuladd_s1_15(const short *a, vDSP_Stride ia, short *start, const short *step, short *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrampmuladd_s8_24(const int *a, vDSP_Stride ia, int *start, const int *step, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrsum(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vrsumD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsaddi(const int *a, vDSP_Stride ia, const int *b, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbsbm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, const float *d, vDSP_Stride id, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbsbmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, const double *d, vDSP_Stride id, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbsm(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsbsmD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsdivi(const int *a, vDSP_Stride ia, const int *b, int *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsimps(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsimpsD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmfix24(const float *a, vDSP_Stride ia, const float *scale, vDSP_int24 *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmfixu24(const float *a, vDSP_Stride ia, const float *scale, vDSP_uint24 *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmsa(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmsaD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmsb(const float *a, vDSP_Stride ia, const float *b, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsmsbD(const double *a, vDSP_Stride ia, const double *b, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vsort(float *values, vDSP_Length n, int order);
void vDSP_vsortD(double *values, vDSP_Length n, int order);
void vDSP_vsorti(const float *values, vDSP_Length *indices, vDSP_Length *scratch, vDSP_Length n, int order);
void vDSP_vsortiD(const double *values, vDSP_Length *indices, vDSP_Length *scratch, vDSP_Length n, int order);
void vDSP_vspdp(const float* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_vssq(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vssqD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vswap(float *a, vDSP_Stride ia, float *b, vDSP_Stride ib, vDSP_Length n);
void vDSP_vswapD(double *a, vDSP_Stride ia, double *b, vDSP_Stride ib, vDSP_Length n);
void vDSP_vswmax(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window);
void vDSP_vswmaxD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window);
void vDSP_vswsum(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window);
void vDSP_vswsumD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length window);
void vDSP_vtabi(const float *positions, vDSP_Stride ipositions, const float *scale, const float *offset, const float *table, vDSP_Length tableLength, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vtabiD(const double *positions, vDSP_Stride ipositions, const double *scale, const double *offset, const double *table, vDSP_Length tableLength, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vthres(const float *a, vDSP_Stride ia, const float *b, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vthresD(const double *a, vDSP_Stride ia, const double *b, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vthrsc(const float *a, vDSP_Stride ia, const float *b, const float *c, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vthrscD(const double *a, vDSP_Stride ia, const double *b, const double *c, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vtmerg(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vtmergD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vtrapz(const float *a, vDSP_Stride ia, const float *scale, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_vtrapzD(const double *a, vDSP_Stride ia, const double *scale, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_wiener(vDSP_Length n, const float *autocorrelation, const float *crossCorrelation, float *out, float *auxiliary, int mode, int *status);
void vDSP_wienerD(vDSP_Length n, const double *autocorrelation, const double *crossCorrelation, double *out, double *auxiliary, int mode, int *status);
void vDSP_zaspec(const DSPSplitComplex *a, float *out, vDSP_Length n);
void vDSP_zaspecD(const DSPDoubleSplitComplex *a, double *out, vDSP_Length n);
void vDSP_zcoher(const float *autoA, const float *autoB, const DSPSplitComplex *cross, float *out, vDSP_Length n);
void vDSP_zcoherD(const double *autoA, const double *autoB, const DSPDoubleSplitComplex *cross, double *out, vDSP_Length n);
void vDSP_zconv(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *filter, vDSP_Stride ifilter, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps);
void vDSP_zconvD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *filter, vDSP_Stride ifilter, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps);
void vDSP_zcspec(const DSPSplitComplex *a, const DSPSplitComplex *b, const DSPSplitComplex *out, vDSP_Length n);
void vDSP_zcspecD(const DSPDoubleSplitComplex *a, const DSPDoubleSplitComplex *b, const DSPDoubleSplitComplex *out, vDSP_Length n);
void vDSP_zdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void vDSP_zdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void vDSP_zidotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void vDSP_zidotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void vDSP_zmma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmms(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmmsD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmmul(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmsm(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zmsmD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void vDSP_zrdesamp(const DSPSplitComplex *a, vDSP_Stride factor, const float *filter, const DSPSplitComplex *out, vDSP_Length n, vDSP_Length taps);
void vDSP_zrdesampD(const DSPDoubleSplitComplex *a, vDSP_Stride factor, const double *filter, const DSPDoubleSplitComplex *out, vDSP_Length n, vDSP_Length taps);
void vDSP_zrdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void vDSP_zrdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void vDSP_zrvadd(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvdiv(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvdivD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvmul(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvsub(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zrvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_ztocD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, DSPDoubleComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_ztrans(const float *divisor, const DSPSplitComplex *a, const DSPSplitComplex *out, vDSP_Length n);
void vDSP_ztransD(const double *divisor, const DSPDoubleSplitComplex *a, const DSPDoubleSplitComplex *out, vDSP_Length n);
void vDSP_zvabs(const DSPSplitComplex *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvabsD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvadd(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvcma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvcmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvcmul(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvcmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvconj(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvconjD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvdiv(const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvdivD(const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvfill(const DSPSplitComplex *a, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvfillD(const DSPDoubleSplitComplex *a, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmags(const DSPSplitComplex *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vDSP_zvmagsD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmgsa(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmgsaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmmaa(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *d, vDSP_Stride id, const DSPSplitComplex *e, vDSP_Stride ie, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmmaaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *d, vDSP_Stride id, const DSPDoubleSplitComplex *e, vDSP_Stride ie, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmov(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmovD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, int conjugate);
void vDSP_zvneg(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvnegD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvphas(const DSPSplitComplex *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvphasD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvsma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvsmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvsub(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvzsml(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void vDSP_zvzsmlD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);

/*  BEGIN vDSP legacy names (mirrors Apple's vecLib/vDSP_translate.h) */
/*
	The 32-bit-era names of the routines above.  In a 32-bit build, Apple's
	vecLib/vDSP.h includes <vecLib/vDSP_translate.h>, which is 122 lines of
	'#define vDSP_fft3_zop fft3_zop' and the like: the caller then imports the
	un-prefixed name.  Apple's libvDSP therefore exports these 122 names in its
	i386 slice (and only there), which is what a 32-bit macOS program binds
	against; see src/vDSP_legacy.c.  Declared here for all architectures, defined
	for i386 only.
*/
void conv(const float *__A, vDSP_Stride __IA, const float *__F, vDSP_Stride __IF, float *__C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
void convD(const double *__A, vDSP_Stride __IA, const double *__F, vDSP_Stride __IF, double *__C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
FFTSetup create_fftsetup(vDSP_Length __Log2n, FFTRadix __Radix);
FFTSetupD create_fftsetupD(vDSP_Length log2n, FFTRadix radix);
void ctoz(const DSPComplex *__C, vDSP_Stride __IC, const DSPSplitComplex *__Z, vDSP_Stride __IZ, vDSP_Length __N);
void ctozD(const DSPDoubleComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void destroy_fftsetup(FFTSetup __setup);
void destroy_fftsetupD(FFTSetupD setup);
void dotpr(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Length __N);
void dotprD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Length __N);
void f3x3(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out);
void f3x3D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out);
void f5x5(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out);
void f5x5D(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out);
void fft2d_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft2d_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2columns, vDSP_Length log2rows, FFTDirection direction);
void fft3_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft3_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft5_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft5_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void* fft_cip(void);
void* fft_cipt(void);
void* fft_cop(void);
void* fft_copt(void);
void fft_zip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void fft_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction);
void fft_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zrip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void fft_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Length log2n, FFTDirection direction);
void fft_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length log2n, FFTDirection direction);
void fft_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, const DSPSplitComplex *out, vDSP_Stride iout, const DSPSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fft_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, const DSPDoubleSplitComplex *out, vDSP_Stride iout, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, FFTDirection direction);
void fftm_zip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zipD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zipt(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_ziptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zopD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zopt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zoptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zrip(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zripD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zript(FFTSetup setup, const DSPSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zriptD(FFTSetupD setup, const DSPDoubleSplitComplex *data, vDSP_Stride idata, vDSP_Stride dataDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zrop(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zropD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zropt(FFTSetup setup, const DSPSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void fftm_zroptD(FFTSetupD setup, const DSPDoubleSplitComplex *input, vDSP_Stride iinput, vDSP_Stride inputDistance, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Stride outDistance, const DSPDoubleSplitComplex *scratch, vDSP_Length log2n, vDSP_Length count, FFTDirection direction);
void imgfir(const float *a, vDSP_Length rows, vDSP_Length columns, const float *kernel, float *out, vDSP_Length height, vDSP_Length width);
void imgfirD(const double *a, vDSP_Length rows, vDSP_Length columns, const double *kernel, double *out, vDSP_Length height, vDSP_Length width);
void mmul(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, float *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void mmulD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, double *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void mtrans(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows);
void mtransD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length columns, vDSP_Length rows);
void vadd(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vaddD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vam(const float *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const float *c, vDSP_Stride ic, float *out, vDSP_Stride iout, vDSP_Length n);
void vamD(const double *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const double *c, vDSP_Stride ic, double *out, vDSP_Stride iout, vDSP_Length n);
void vmul(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vmulD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsmul(const float *__A, vDSP_Stride __IA, const float *__B, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsmulD(const double *__A, vDSP_Stride __IA, const double *__B, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsq(const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsqD(const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vssq(const float *a, vDSP_Stride ia, float *out, vDSP_Stride iout, vDSP_Length n);
void vssqD(const double *a, vDSP_Stride ia, double *out, vDSP_Stride iout, vDSP_Length n);
void vsub(const float *__B, vDSP_Stride __IB, const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsubD(const double *__B, vDSP_Stride __IB, const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void zconv(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *filter, vDSP_Stride ifilter, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps);
void zconvD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *filter, vDSP_Stride ifilter, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, vDSP_Length taps);
void zdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void zdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void zidotpr(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void zidotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void* zmma(void);
void* zmmaD(void);
void* zmms(void);
void* zmmsD(void);
void zmmul(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void zmmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length rows, vDSP_Length columns, vDSP_Length inner);
void* zmsm(void);
void* zmsmD(void);
void zrdotpr(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Length n);
void zrdotprD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Length n);
void zrvadd(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zrvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zrvmul(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zrvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zrvsub(const DSPSplitComplex *a, vDSP_Stride ia, const float *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zrvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const double *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void ztoc(const DSPSplitComplex *__Z, vDSP_Stride __IZ, DSPComplex *__C, vDSP_Stride __IC, vDSP_Length __N);
void ztocD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, DSPDoubleComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvadd(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvaddD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvcma(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *c, vDSP_Stride ic, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvcmaD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *c, vDSP_Stride ic, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvmul(const DSPSplitComplex *__A, vDSP_Stride __IA, const DSPSplitComplex *__B, vDSP_Stride __IB, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate);
void zvmulD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n, int conjugate);
void zvsub(const DSPSplitComplex *a, vDSP_Stride ia, const DSPSplitComplex *b, vDSP_Stride ib, const DSPSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
void zvsubD(const DSPDoubleSplitComplex *a, vDSP_Stride ia, const DSPDoubleSplitComplex *b, vDSP_Stride ib, const DSPDoubleSplitComplex *out, vDSP_Stride iout, vDSP_Length n);
typedef DSPComplex COMPLEX;
typedef DSPSplitComplex COMPLEX_SPLIT;
#define FFT_RADIX2 kFFTRadix2
#define FFT_RADIX3 kFFTRadix3
#define FFT_RADIX5 kFFTRadix5
#define FFT_FORWARD kFFTDirection_Forward
#define FFT_INVERSE kFFTDirection_Inverse
/*  END vDSP legacy names */

#ifdef __cplusplus
}
#endif

#endif
