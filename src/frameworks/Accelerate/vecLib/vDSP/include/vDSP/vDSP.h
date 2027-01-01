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

typedef struct DSPComplex {
	float real;
	float imag;
} DSPComplex;

typedef struct DSPSplitComplex {
	float* realp;
	float* imagp;
} DSPSplitComplex;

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
typedef struct vDSP_DFT_SetupStruct* vDSP_DFT_Setup;

typedef enum vDSP_DFT_Direction {
	vDSP_DFT_FORWARD = +1,
	vDSP_DFT_INVERSE = -1,
} vDSP_DFT_Direction;
typedef struct vDSP_biquad_SetupStruct* vDSP_biquad_Setup;
typedef struct vDSP_biquad_SetupStructD* vDSP_biquad_SetupD;
typedef struct vDSP_biquadm_SetupStruct* vDSP_biquadm_Setup;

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

void* vDSP_DCT_CreateSetup(void);
void* vDSP_DCT_Execute(void);
void* vDSP_DFT_CreateSetup(void);
void vDSP_DFT_DestroySetup(vDSP_DFT_Setup __Setup);
void* vDSP_DFT_DestroySetupD(void);
void vDSP_DFT_Execute(vDSP_DFT_Setup __Setup, const float* __Ir, const float* __Ii, float* __Or, float* __Oi);
void* vDSP_DFT_ExecuteD(void);
void* vDSP_DFT_zop(void);
vDSP_DFT_Setup vDSP_DFT_zop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction);
void* vDSP_DFT_zop_CreateSetupD(void);
vDSP_DFT_Setup vDSP_DFT_zrop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction);
void* vDSP_DFT_zrop_CreateSetupD(void);
void* vDSP_FFT16_copv(void);
void* vDSP_FFT16_zopv(void);
void* vDSP_FFT32_copv(void);
void* vDSP_FFT32_zopv(void);
void vDSP_biquad(vDSP_biquad_Setup __Setup, float* __Delay, const float* __X, vDSP_Stride __IX, float* __Y, vDSP_Stride __IY, vDSP_Length __N);
void vDSP_biquadD(vDSP_biquad_SetupD __Setup, double* __Delay, const double* __X, vDSP_Stride __IX, double* __Y, vDSP_Stride __IY, vDSP_Length __N);
vDSP_biquad_Setup vDSP_biquad_CreateSetup(const double* __Coefficients, vDSP_Length __M);
vDSP_biquad_SetupD vDSP_biquad_CreateSetupD(const double* __Coefficients, vDSP_Length __M);
void vDSP_biquad_DestroySetup(vDSP_biquad_Setup __Setup);
void vDSP_biquad_SetCoefficientsDouble(vDSP_biquad_Setup __Setup, const double* __Coefficients, vDSP_Length __Start_sec, vDSP_Length __Nsec);
void vDSP_biquad_DestroySetupD(vDSP_biquad_SetupD __Setup);
void vDSP_biquadm(vDSP_biquadm_Setup __Setup, const float* const* __X, vDSP_Stride __IX, float* const* __Y, vDSP_Stride __IY, vDSP_Length __N);
void* vDSP_biquadmD(void);
void vDSP_biquadm_CopyState(vDSP_biquadm_Setup __Dest, const struct vDSP_biquadm_SetupStruct* __Src);
void* vDSP_biquadm_CopyStateD(void);
vDSP_biquadm_Setup vDSP_biquadm_CreateSetup(const double* __Coeffs, vDSP_Length __M, vDSP_Length __N);
void* vDSP_biquadm_CreateSetupD(void);
void vDSP_biquadm_DestroySetup(vDSP_biquadm_Setup __Setup);
void* vDSP_biquadm_DestroySetupD(void);
void vDSP_biquadm_ResetState(vDSP_biquadm_Setup __Setup);
void* vDSP_biquadm_ResetStateD(void);
void vDSP_biquadm_SetActiveFilters(vDSP_biquadm_Setup __Setup, const bool* __FilterStates);
void vDSP_biquadm_SetCoefficientsDouble(vDSP_biquadm_Setup __Setup, const double* __Coeffs, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetCoefficientsSingle(vDSP_biquadm_Setup __Setup, const float* __Coeffs, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetTargetsDouble(vDSP_biquadm_Setup __Setup, const double* __Targets, float __Interp_rate, float __Interp_threshold, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void vDSP_biquadm_SetTargetsSingle(vDSP_biquadm_Setup __Setup, const float* __Targets, float __Interp_rate, float __Interp_threshold, vDSP_Length __Start_sec, vDSP_Length __Start_chn, vDSP_Length __Nsec, vDSP_Length __Nchn);
void* vDSP_blkman_window(void);
void* vDSP_blkman_windowD(void);
void vDSP_convD(const double* __A, vDSP_Stride __IA, const double* __F, vDSP_Stride __IF, double* __C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
void* vDSP_create_fftsetupD(void);
void* vDSP_ctozD(void);
void* vDSP_desamp(void);
void* vDSP_desampD(void);
void* vDSP_destroy_fftsetupD(void);
void vDSP_distancesq(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, float* C, vDSP_Length N);
void vDSP_distancesqD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, double* C, vDSP_Length N);
void* vDSP_dotpr2(void);
void* vDSP_dotpr2D(void);
void* vDSP_dotpr2_s1_15(void);
void* vDSP_dotpr2_s8_24(void);
void* vDSP_dotpr_s1_15(void);
void* vDSP_dotpr_s8_24(void);
void* vDSP_f3x3(void);
void* vDSP_f3x3D(void);
void* vDSP_f5x5(void);
void* vDSP_f5x5D(void);
void* vDSP_fft2d_zip(void);
void* vDSP_fft2d_zipD(void);
void* vDSP_fft2d_zipt(void);
void* vDSP_fft2d_ziptD(void);
void* vDSP_fft2d_zop(void);
void* vDSP_fft2d_zopD(void);
void* vDSP_fft2d_zopt(void);
void* vDSP_fft2d_zoptD(void);
void* vDSP_fft2d_zrip(void);
void* vDSP_fft2d_zripD(void);
void* vDSP_fft2d_zript(void);
void* vDSP_fft2d_zriptD(void);
void* vDSP_fft2d_zrop(void);
void* vDSP_fft2d_zropD(void);
void* vDSP_fft2d_zropt(void);
void* vDSP_fft2d_zroptD(void);
void* vDSP_fft3_zop(void);
void* vDSP_fft3_zopD(void);
void* vDSP_fft5_zop(void);
void* vDSP_fft5_zopD(void);
void vDSP_fft_zip(FFTSetup __Setup, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void* vDSP_fft_zipD(void);
void* vDSP_fft_zipt(void);
void* vDSP_fft_ziptD(void);
void* vDSP_fft_zop(void);
void* vDSP_fft_zopD(void);
void* vDSP_fft_zopt(void);
void* vDSP_fft_zoptD(void);
void* vDSP_fft_zripD(void);
void* vDSP_fft_zript(void);
void* vDSP_fft_zriptD(void);
void* vDSP_fft_zrop(void);
void* vDSP_fft_zropD(void);
void* vDSP_fft_zropt(void);
void* vDSP_fft_zroptD(void);
void* vDSP_fftm_zip(void);
void* vDSP_fftm_zipD(void);
void* vDSP_fftm_zipt(void);
void* vDSP_fftm_ziptD(void);
void* vDSP_fftm_zop(void);
void* vDSP_fftm_zopD(void);
void* vDSP_fftm_zopt(void);
void* vDSP_fftm_zoptD(void);
void* vDSP_fftm_zrip(void);
void* vDSP_fftm_zripD(void);
void* vDSP_fftm_zript(void);
void* vDSP_fftm_zriptD(void);
void* vDSP_fftm_zrop(void);
void* vDSP_fftm_zropD(void);
void* vDSP_fftm_zropt(void);
void* vDSP_fftm_zroptD(void);
void* vDSP_hamm_window(void);
void* vDSP_hamm_windowD(void);
void* vDSP_hann_window(void);
void* vDSP_hann_windowD(void);
void* vDSP_imgfir(void);
void* vDSP_imgfirD(void);
void* vDSP_maxmgvD(void);
void* vDSP_maxmgvi(void);
void* vDSP_maxmgviD(void);
void* vDSP_meamgv(void);
void* vDSP_meamgvD(void);
void* vDSP_minmgv(void);
void* vDSP_minmgvD(void);
void* vDSP_minmgvi(void);
void* vDSP_minmgviD(void);
void* vDSP_mmov(void);
void* vDSP_mmovD(void);
void* vDSP_mmul(void);
void* vDSP_mmulD(void);
void* vDSP_mtrans(void);
void* vDSP_mtransD(void);
void* vDSP_normalize(void);
void* vDSP_normalizeD(void);
void* vDSP_nzcros(void);
void* vDSP_nzcrosD(void);
void* vDSP_polar(void);
void* vDSP_polarD(void);
void* vDSP_rect(void);
void* vDSP_rectD(void);
void* vDSP_svdiv(void);
void* vDSP_svdivD(void);
void* vDSP_sve_svesq(void);
void* vDSP_sve_svesqD(void);
void* vDSP_svesqD(void);
void* vDSP_vaam(void);
void* vDSP_vaamD(void);
void* vDSP_vabsi(void);
void* vDSP_vaddi(void);
void* vDSP_vaddsub(void);
void* vDSP_vaddsubD(void);
void* vDSP_vam(void);
void* vDSP_vamD(void);
void* vDSP_vasbm(void);
void* vDSP_vasbmD(void);
void* vDSP_vasm(void);
void* vDSP_vasmD(void);
void* vDSP_vavlin(void);
void* vDSP_vavlinD(void);
void* vDSP_vclipc(void);
void* vDSP_vclipcD(void);
void* vDSP_vcmprs(void);
void* vDSP_vcmprsD(void);
void vDSP_vdbcon(const float* __A, vDSP_Stride __IA, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N, unsigned int __F);
void* vDSP_vdbconD(void);
void vDSP_vdist(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, float* C, vDSP_Stride IC, vDSP_Length N);
void vDSP_vdistD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, double* C, vDSP_Stride IC, vDSP_Length N);
void* vDSP_vdivi(void);
void vDSP_vdpsp(const double* __A, vDSP_Stride __IA, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void* vDSP_venvlp(void);
void* vDSP_venvlpD(void);
void* vDSP_veqvi(void);
void* vDSP_vfilli(void);
void* vDSP_vfix16(void);
void* vDSP_vfix16D(void);
void* vDSP_vfix32(void);
void* vDSP_vfix32D(void);
void* vDSP_vfix8(void);
void* vDSP_vfix8D(void);
void* vDSP_vfixr16(void);
void* vDSP_vfixr16D(void);
void* vDSP_vfixr32(void);
void* vDSP_vfixr32D(void);
void* vDSP_vfixr8(void);
void* vDSP_vfixr8D(void);
void* vDSP_vfixru16(void);
void* vDSP_vfixru16D(void);
void* vDSP_vfixru32(void);
void* vDSP_vfixru32D(void);
void* vDSP_vfixru8(void);
void* vDSP_vfixru8D(void);
void* vDSP_vfixu16(void);
void* vDSP_vfixu16D(void);
void* vDSP_vfixu32(void);
void* vDSP_vfixu32D(void);
void* vDSP_vfixu8(void);
void* vDSP_vfixu8D(void);
void* vDSP_vflt16(void);
void* vDSP_vflt16D(void);
void* vDSP_vflt24(void);
void* vDSP_vflt32(void);
void* vDSP_vflt32D(void);
void* vDSP_vflt8(void);
void* vDSP_vflt8D(void);
void* vDSP_vfltsm24(void);
void* vDSP_vfltsmu24(void);
void* vDSP_vfltu16(void);
void* vDSP_vfltu16D(void);
void* vDSP_vfltu24(void);
void* vDSP_vfltu32(void);
void* vDSP_vfltu32D(void);
void* vDSP_vfltu8(void);
void* vDSP_vfltu8D(void);
void* vDSP_vfrac(void);
void* vDSP_vfracD(void);
void* vDSP_vgathr(void);
void* vDSP_vgathrD(void);
void* vDSP_vgathra(void);
void* vDSP_vgathraD(void);
void vDSP_vgen(const float* __A, const float* __B, float* __C, vDSP_Stride __IC, vDSP_Length __N);
void* vDSP_vgenD(void);
void* vDSP_vgenp(void);
void* vDSP_vgenpD(void);
void* vDSP_viclip(void);
void* vDSP_viclipD(void);
void* vDSP_vindex(void);
void* vDSP_vindexD(void);
void vDSP_vintb(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, const float* C, float* D, vDSP_Stride ID, vDSP_Length N);
void vDSP_vintbD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, const double* C, double* D, vDSP_Stride ID, vDSP_Length N);
void* vDSP_vlim(void);
void* vDSP_vlimD(void);
void vDSP_vlint(const float* A, const float* B, vDSP_Stride IB, float* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length M);
void vDSP_vlintD(const double* A, const double* B, vDSP_Stride IB, double* C, vDSP_Stride IC, vDSP_Length N, vDSP_Length M);
void* vDSP_vmaxmg(void);
void* vDSP_vmaxmgD(void);
void* vDSP_vminmg(void);
void* vDSP_vminmgD(void);
void* vDSP_vmma(void);
void* vDSP_vmmaD(void);
void* vDSP_vmmsb(void);
void* vDSP_vmmsbD(void);
void* vDSP_vmsb(void);
void* vDSP_vmsbD(void);
void vDSP_vpoly(const float* __A, vDSP_Stride __IA, const float* __B, vDSP_Stride __IB, float* __C, vDSP_Stride __IC, vDSP_Length __N, vDSP_Length __P);
void* vDSP_vpolyD(void);
void vDSP_vpythg(const float* A, vDSP_Stride IA, const float* B, vDSP_Stride IB, const float* C, vDSP_Stride IC, const float* D, vDSP_Stride ID, float* E, vDSP_Stride IE, vDSP_Length N);
void vDSP_vpythgD(const double* A, vDSP_Stride IA, const double* B, vDSP_Stride IB, const double* C, vDSP_Stride IC, const double* D, vDSP_Stride ID, double* E, vDSP_Stride IE, vDSP_Length N);
void* vDSP_vqint(void);
void* vDSP_vqintD(void);
void* vDSP_vrampmul(void);
void vDSP_vrampmul2(const float* __I0, const float* __I1, vDSP_Stride __IS, float* __Start, const float* __Step, float* __O0, float* __O1, vDSP_Stride __OS, vDSP_Length __N);
void* vDSP_vrampmul2D(void);
void* vDSP_vrampmul2_s1_15(void);
void* vDSP_vrampmul2_s8_24(void);
void* vDSP_vrampmulD(void);
void* vDSP_vrampmul_s1_15(void);
void* vDSP_vrampmul_s8_24(void);
void* vDSP_vrampmuladd(void);
void vDSP_vrampmuladd2(const float* __I0, const float* __I1, vDSP_Stride __IS, float* __Start, const float* __Step, float* __O0, float* __O1, vDSP_Stride __OS, vDSP_Length __N);
void* vDSP_vrampmuladd2D(void);
void* vDSP_vrampmuladd2_s1_15(void);
void* vDSP_vrampmuladd2_s8_24(void);
void* vDSP_vrampmuladdD(void);
void* vDSP_vrampmuladd_s1_15(void);
void* vDSP_vrampmuladd_s8_24(void);
void* vDSP_vrsum(void);
void* vDSP_vrsumD(void);
void* vDSP_vsaddi(void);
void* vDSP_vsbm(void);
void* vDSP_vsbmD(void);
void* vDSP_vsbsbm(void);
void* vDSP_vsbsbmD(void);
void* vDSP_vsbsm(void);
void* vDSP_vsbsmD(void);
void* vDSP_vsdivi(void);
void* vDSP_vsimps(void);
void* vDSP_vsimpsD(void);
void* vDSP_vsmfix24(void);
void* vDSP_vsmfixu24(void);
void* vDSP_vsmsa(void);
void* vDSP_vsmsaD(void);
void* vDSP_vsmsb(void);
void* vDSP_vsmsbD(void);
void* vDSP_vsort(void);
void* vDSP_vsortD(void);
void* vDSP_vsorti(void);
void* vDSP_vsortiD(void);
void vDSP_vspdp(const float* __A, vDSP_Stride __IA, double* __C, vDSP_Stride __IC, vDSP_Length __N);
void* vDSP_vssq(void);
void* vDSP_vssqD(void);
void* vDSP_vswap(void);
void* vDSP_vswapD(void);
void* vDSP_vswmax(void);
void* vDSP_vswmaxD(void);
void* vDSP_vswsum(void);
void* vDSP_vswsumD(void);
void* vDSP_vtabi(void);
void* vDSP_vtabiD(void);
void* vDSP_vthres(void);
void* vDSP_vthresD(void);
void* vDSP_vthrsc(void);
void* vDSP_vthrscD(void);
void* vDSP_vtmerg(void);
void* vDSP_vtmergD(void);
void* vDSP_vtrapz(void);
void* vDSP_vtrapzD(void);
void* vDSP_wiener(void);
void* vDSP_wienerD(void);
void* vDSP_zaspec(void);
void* vDSP_zaspecD(void);
void* vDSP_zcoher(void);
void* vDSP_zcoherD(void);
void* vDSP_zconv(void);
void* vDSP_zconvD(void);
void* vDSP_zcspec(void);
void* vDSP_zcspecD(void);
void* vDSP_zdotpr(void);
void* vDSP_zdotprD(void);
void* vDSP_zidotpr(void);
void* vDSP_zidotprD(void);
void* vDSP_zmma(void);
void* vDSP_zmmaD(void);
void* vDSP_zmms(void);
void* vDSP_zmmsD(void);
void* vDSP_zmmul(void);
void* vDSP_zmmulD(void);
void* vDSP_zmsm(void);
void* vDSP_zmsmD(void);
void* vDSP_zrdesamp(void);
void* vDSP_zrdesampD(void);
void* vDSP_zrdotpr(void);
void* vDSP_zrdotprD(void);
void* vDSP_zrvadd(void);
void* vDSP_zrvaddD(void);
void* vDSP_zrvdiv(void);
void* vDSP_zrvdivD(void);
void* vDSP_zrvmul(void);
void* vDSP_zrvmulD(void);
void* vDSP_zrvsub(void);
void* vDSP_zrvsubD(void);
void* vDSP_ztocD(void);
void* vDSP_ztrans(void);
void* vDSP_ztransD(void);
void* vDSP_zvabs(void);
void* vDSP_zvabsD(void);
void* vDSP_zvadd(void);
void* vDSP_zvaddD(void);
void* vDSP_zvcma(void);
void* vDSP_zvcmaD(void);
void* vDSP_zvcmul(void);
void* vDSP_zvcmulD(void);
void* vDSP_zvconj(void);
void* vDSP_zvconjD(void);
void* vDSP_zvdiv(void);
void* vDSP_zvdivD(void);
void* vDSP_zvfill(void);
void* vDSP_zvfillD(void);
void* vDSP_zvma(void);
void* vDSP_zvmaD(void);
void vDSP_zvmags(const DSPSplitComplex *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void* vDSP_zvmagsD(void);
void* vDSP_zvmgsa(void);
void* vDSP_zvmgsaD(void);
void* vDSP_zvmmaa(void);
void* vDSP_zvmmaaD(void);
void* vDSP_zvmov(void);
void* vDSP_zvmovD(void);
void* vDSP_zvmulD(void);
void* vDSP_zvneg(void);
void* vDSP_zvnegD(void);
void* vDSP_zvphas(void);
void* vDSP_zvphasD(void);
void* vDSP_zvsma(void);
void* vDSP_zvsmaD(void);
void* vDSP_zvsub(void);
void* vDSP_zvsubD(void);
void* vDSP_zvzsml(void);
void* vDSP_zvzsmlD(void);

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
void* create_fftsetupD(void);
void ctoz(const DSPComplex *__C, vDSP_Stride __IC, const DSPSplitComplex *__Z, vDSP_Stride __IZ, vDSP_Length __N);
void* ctozD(void);
void destroy_fftsetup(FFTSetup __setup);
void* destroy_fftsetupD(void);
void dotpr(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Length __N);
void dotprD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Length __N);
void* f3x3(void);
void* f3x3D(void);
void* f5x5(void);
void* f5x5D(void);
void* fft2d_zip(void);
void* fft2d_zipD(void);
void* fft2d_zipt(void);
void* fft2d_ziptD(void);
void* fft2d_zop(void);
void* fft2d_zopD(void);
void* fft2d_zopt(void);
void* fft2d_zoptD(void);
void* fft2d_zrip(void);
void* fft2d_zripD(void);
void* fft2d_zript(void);
void* fft2d_zriptD(void);
void* fft2d_zrop(void);
void* fft2d_zropD(void);
void* fft2d_zropt(void);
void* fft2d_zroptD(void);
void* fft3_zop(void);
void* fft3_zopD(void);
void* fft5_zop(void);
void* fft5_zopD(void);
void* fft_cip(void);
void* fft_cipt(void);
void* fft_cop(void);
void* fft_copt(void);
void fft_zip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void* fft_zipD(void);
void* fft_zipt(void);
void* fft_ziptD(void);
void* fft_zop(void);
void* fft_zopD(void);
void* fft_zopt(void);
void* fft_zoptD(void);
void fft_zrip(FFTSetup __Setup, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction);
void* fft_zripD(void);
void* fft_zript(void);
void* fft_zriptD(void);
void* fft_zrop(void);
void* fft_zropD(void);
void* fft_zropt(void);
void* fft_zroptD(void);
void* fftm_zip(void);
void* fftm_zipD(void);
void* fftm_zipt(void);
void* fftm_ziptD(void);
void* fftm_zop(void);
void* fftm_zopD(void);
void* fftm_zopt(void);
void* fftm_zoptD(void);
void* fftm_zrip(void);
void* fftm_zripD(void);
void* fftm_zript(void);
void* fftm_zriptD(void);
void* fftm_zrop(void);
void* fftm_zropD(void);
void* fftm_zropt(void);
void* fftm_zroptD(void);
void* imgfir(void);
void* imgfirD(void);
void* mmul(void);
void* mmulD(void);
void* mtrans(void);
void* mtransD(void);
void vadd(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vaddD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void* vam(void);
void* vamD(void);
void vmul(const float *__A, vDSP_Stride __IA, const float *__B, vDSP_Stride __IB, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vmulD(const double *__A, vDSP_Stride __IA, const double *__B, vDSP_Stride __IB, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsmul(const float *__A, vDSP_Stride __IA, const float *__B, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsmulD(const double *__A, vDSP_Stride __IA, const double *__B, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsq(const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsqD(const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void* vssq(void);
void* vssqD(void);
void vsub(const float *__B, vDSP_Stride __IB, const float *__A, vDSP_Stride __IA, float *__C, vDSP_Stride __IC, vDSP_Length __N);
void vsubD(const double *__B, vDSP_Stride __IB, const double *__A, vDSP_Stride __IA, double *__C, vDSP_Stride __IC, vDSP_Length __N);
void* zconv(void);
void* zconvD(void);
void* zdotpr(void);
void* zdotprD(void);
void* zidotpr(void);
void* zidotprD(void);
void* zmma(void);
void* zmmaD(void);
void* zmms(void);
void* zmmsD(void);
void* zmmul(void);
void* zmmulD(void);
void* zmsm(void);
void* zmsmD(void);
void* zrdotpr(void);
void* zrdotprD(void);
void* zrvadd(void);
void* zrvaddD(void);
void* zrvmul(void);
void* zrvmulD(void);
void* zrvsub(void);
void* zrvsubD(void);
void ztoc(const DSPSplitComplex *__Z, vDSP_Stride __IZ, DSPComplex *__C, vDSP_Stride __IC, vDSP_Length __N);
void* ztocD(void);
void* zvadd(void);
void* zvaddD(void);
void* zvcma(void);
void* zvcmaD(void);
void zvmul(const DSPSplitComplex *__A, vDSP_Stride __IA, const DSPSplitComplex *__B, vDSP_Stride __IB, const DSPSplitComplex *__C, vDSP_Stride __IC, vDSP_Length __N, int __Conjugate);
void* zvmulD(void);
void* zvsub(void);
void* zvsubD(void);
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
