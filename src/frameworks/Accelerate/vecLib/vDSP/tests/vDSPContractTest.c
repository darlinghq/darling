/*
 This file is part of Darling.
 Copyright (C) 2027 Lubos Dolezel
*/

#include <vDSP/vDSP.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static const long double tau = 6.283185307179586476925286766559005768L;

static void near(const char *test, double got, double expected, double tolerance)
{
	if ((isnan(got) && isnan(expected)) || got == expected)
		return;
	if (!isfinite(got) || fabs(got - expected) > tolerance) {
		if (failures < 20)
			fprintf(stderr, "%s got %.12g, expected %.12g\n", test, got, expected);
		++failures;
	}
}

static void testObservedVectors(void)
{
	float a[] = {-4, -2, -1, 0, 0.5f, 4};
	float o[20];
	double d[] = {-4, -2, -1, 0, 0.5, 4}, p[20];
	const float fweight = 4, flo = 0, fhi = 2;
	const double weight = 4, lo = 0, hi = 2;
	vDSP_maxmgvD(d, 1, p, 0);
	near("empty maxmgvD", p[0], 0, 0);
	vDSP_minmgv(a, 1, o, 0);
	vDSP_minmgvD(d, 1, p, 0);
	near("empty minmgv", o[0], INFINITY, 0);
	near("empty minmgvD", p[0], INFINITY, 0);

	o[0] = 99;
	p[0] = 99;
	vDSP_vavlin(a, 1, &fweight, o, 1, 1);
	vDSP_vavlinD(d, 1, &weight, p, 1, 1);
	near("vavlin", o[0], 78.4, 4e-6);
	near("vavlinD", p[0], 78.4, 1e-13);
	vDSP_viclip(a, 1, &flo, &fhi, o, 1, 6);
	vDSP_viclipD(d, 1, &lo, &hi, p, 1, 6);
	const double clipped[] = {-4,-2,-1,0,2,4};
	for (int i = 0; i < 6; ++i) {
		near("viclip", o[i], clipped[i], 0);
		near("viclipD", p[i], clipped[i], 0);
	}

	float fractions[] = {-2, -0.0f, INFINITY, -INFINITY};
	double fractionsD[] = {-2, -0.0, INFINITY, -INFINITY};
	vDSP_vfrac(fractions, 1, o, 1, 4);
	vDSP_vfracD(fractionsD, 1, p, 1, 4);
	for (int i = 0; i < 4; ++i) {
		near("vfrac", o[i], i < 2 ? 0 : NAN, 0);
		near("vfracD", p[i], i < 2 ? 0 : NAN, 0);
		if (i < 2) {
			near("vfrac positive zero", signbit(o[i]) != 0, 0, 0);
			near("vfracD positive zero", signbit(p[i]) != 0, 0, 0);
		}
	}

	const float series[] = {1, INFINITY, 4, 8, 16, 32};
	const double seriesD[] = {1, INFINITY, 4, 8, 16, 32};
	for (int i = 0; i < 20; ++i) {
		o[i] = 91;
		p[i] = 91;
	}
	vDSP_vswsum(series, 1, o, 2, 4, 3);
	vDSP_vswsumD(seriesD, 1, p, 2, 4, 3);
	for (int i = 0; i < 4; ++i) {
		const double expected = i < 2 ? INFINITY : NAN;
		near("strided vswsum", o[2 * i], expected, 0);
		near("strided vswsumD", p[2 * i], expected, 0);
		near("strided vswsum guard", o[2 * i + 1], 91, 0);
		near("strided vswsumD guard", p[2 * i + 1], 91, 0);
	}
	vDSP_vswsum(series, 1, o, 1, 4, 3);
	vDSP_vswsumD(seriesD, 1, p, 1, 4, 3);
	near("contiguous vswsum recovery", o[2], 28, 0);
	near("contiguous vswsumD recovery", p[2], 28, 0);

	const float locations[] = {0, 2, 5}, values[] = {1, INFINITY, 7};
	const double locationsD[] = {0, 2, 5}, valuesD[] = {1, INFINITY, 7};
	vDSP_vgenp(values, 1, locations, 1, o, 1, 8, 3);
	vDSP_vgenpD(valuesD, 1, locationsD, 1, p, 1, 8, 3);
	const double piecewise[] = {1, INFINITY, INFINITY, NAN, NAN, NAN, 7, 7};
	for (int i = 0; i < 8; ++i) {
		near("vgenp", o[i], piecewise[i], 0);
		near("vgenpD", p[i], piecewise[i], 0);
	}

	const float crossings[] = {-4, 91, 2, 91, -1, 91, 1};
	const double dcrossings[] = {-4, 91, 2, 91, -1, 91, 1};
	vDSP_Length index, count;
	vDSP_nzcros(crossings, 2, 2, &index, &count, 4);
	near("strided crossing index",index,4,0);
	near("strided crossing count",count,2,0);
	vDSP_nzcrosD(dcrossings, 2, 5, &index, &count, 4);
	near("no crossing at requested count",index,0,0);
	near("insufficient crossing count",count,3,0);
}

static void testImageZeroTaps(void)
{
	float img[64], out[65];
	double imgD[64], outD[65];
	const float taps3[9] = {0, -4, 3, 1, 1, 1, 1, 1, 1};
	const float taps5[25] = {0, -4, 3};
	const double tapsD[9] = {0, -4, 3, 1, 1, 1, 1, 1, 1};
	for (int i = 0; i < 64; ++i)
		img[i] = imgD[i] = 1;
	img[2] = imgD[2] = NAN;
	img[3] = imgD[3] = INFINITY;
	img[4] = imgD[4] = -INFINITY;
	out[64] = outD[64] = 91;
	vDSP_f3x3(img, 8, 8, taps3, out);
	near("f3x3 zero taps 0*NaN", out[11], -INFINITY, 0);
	near("f3x3 zero taps 0*Inf", out[12], INFINITY, 0);
	near("f3x3 zero taps 0*-Inf", out[13], 5, 0);
	vDSP_imgfir(img, 8, 8, taps3, out, 3, 3);
	near("imgfir zero taps", out[11], -INFINITY, 0);
	vDSP_f5x5(img, 8, 8, taps5, out);
	near("f5x5 zero taps", out[20], -INFINITY, 0);
	vDSP_f3x3D(imgD, 8, 8, tapsD, outD);
	near("f3x3D nonfinite", outD[11], NAN, 0);
	near("image output guard", out[64], 91, 0);
	near("image double output guard", outD[64], 91, 0);
}

#define LOOKUP(T, S, ERROR) \
static void testLookup##S(void) \
{ \
	T a[] = {-2, -1, 0, 1, 2, 3, 4}; \
	const T b[] = {2, 3, 4, 3, 2, 1, 0}, c[] = {3, 3, 2, 1, 2, 0, 1}; \
	const T *addresses[] = {a + 3, a + 1, a + 4, a + 2, a + 5}; \
	T out[17]; \
	for (int i = 0; i < 17; ++i) out[i] = 91; \
	vDSP_vgathra##S(addresses + 4, -2, out + 1, 2, 3); \
	near("pointer gather", out[1], 3, 0); near("pointer gather", out[3], 2, 0); \
	near("pointer gather", out[5], 1, 0); near("pointer gather guard", out[2], 91, 0); \
	vDSP_venvlp##S(a, 1, b, 1, c, 1, out, 1, 7); \
	T env[] = {3,3,2,1,2,0,0}; \
	for (int i = 0; i < 7; ++i) near("envelope", out[i], env[i], 0); \
	vDSP_vlim##S(a, 1, c + 3, b + 1, out, 1, 7); \
	for (int i = 0; i < 7; ++i) near("limit", out[i], i < 3 ? -3 : 3, 0); \
	vDSP_vtmerg##S(a, 1, b, 1, out, 1, 4); \
	near("merge start", out[0], -2, ERROR); near("merge interior", out[1], 1.0 / 3, ERROR); \
	near("merge interior", out[2], 8.0 / 3, ERROR); near("merge end", out[3], 3, ERROR); \
	vDSP_vtmerg##S(a, 1, b, 1, out, 1, 1); near("merge singleton", out[0], NAN, 0); \
	const T weights[] = {1, -2, 3}; T da = 99, db = 99; \
	vDSP_dotpr2##S(a+4, -2, b, 2, weights, 1, &da, &db, 3); \
	near("dotpr2 a", da, -4, 0); near("dotpr2 b", db, 0, 0); \
	const T table[] = {0, 1, 4, 9, 16, 25}; \
	const T positions[] = {-1, 0.5, 1, 1.75, 2, 2.25, 4}; \
	const T scale = 2, offset = -1; \
	vDSP_vtabi##S(positions, 1, &scale, &offset, table, 6, out, 1, 7); \
	const double linear[] = {0,0,1,6.5,9,12.5,25}; \
	for (int i = 0; i < 7; ++i) near("table interpolation", out[i], linear[i], ERROR); \
	vDSP_vqint##S(table, positions + 2, 1, out, 1, 5, 6); \
	for (int i = 0; i < 5; ++i) near("quadratic interpolation", out[i], positions[i+2] * positions[i+2], ERROR); \
}

LOOKUP(float, , 1e-6)
LOOKUP(double, D, 1e-13)

static void testLookupAndMerge(void)
{
	testLookup();
	testLookupD();
	const int a[] = {-3, 1, 2, 3, INT_MAX}, b[] = {-3, 2, 2, 1, INT_MIN};
	int out[] = {13, 13, 13, 13, 13, 13};
	vDSP_veqvi(a, 1, b, 1, out, 1, 5);
	const int expected[] = {-1,-4,-1,-3,0,13};
	for (unsigned i = 0; i < sizeof(out) / sizeof(*out); ++i)
		near("bitwise equivalence", out[i], expected[i], 0);
}

#define FIXED_MODEL(T, S, H, L) \
static void fixed##S(void) \
{ \
	const T aa[] = {H, 0, -H, 0, 1, 0, -1, 0, 3, 0}, bb[] = {H/2, 0, H+1, 0, H, 0, H, 0, H, 0}; \
	const T wa[] = {2, 3, 4, 5, 6}; \
	T out[12], other[12], result, second; \
	vDSP_dotpr_##S(aa + 8, -2, bb + 8, -2, &result, 5); \
	near("fixed dot", result, -H / 4 + 1, 0); \
	vDSP_dotpr2_##S(aa, 2, bb, 2, wa, 1, &result, &second, 5); \
	near("fixed dotpr2 a", result, -1, 0); near("fixed dotpr2 b", second, 9, 0); \
	const T step = 0; \
	for (int f = 0; f < 4; ++f) { \
		for (int i = 0; i < 12; ++i) out[i] = other[i] = 97; \
		T start = H; \
		if (f == 0) vDSP_vrampmul_##S(aa,2,&start,&step,out+1,2,5); \
		if (f == 1) vDSP_vrampmuladd_##S(aa,2,&start,&step,out+1,2,5); \
		if (f == 2) vDSP_vrampmul2_##S(aa,bb,2,&start,&step,out+1,other+1,2,5); \
		if (f == 3) vDSP_vrampmuladd2_##S(aa,bb,2,&start,&step,out+1,other+1,2,5); \
		for (int i = 0; i < 5; ++i) { \
			near("fixed ramp first",out[2*i+1],floor(aa[2*i]/2.0) + (f % 2 ? 97 : 0),0); \
			near("fixed ramp second",other[2*i+1],f >= 2 ? floor(bb[2*i]/2.0) + (f % 2 ? 97 : 0) : 97,0); \
			near("fixed ramp stride guard",out[2*i],97,0); \
		} \
		near("fixed ramp unchanged gain",start,H,0); \
		near("fixed ramp end guard",out[11],97,0); \
	} \
	const T delta = 5; T start = L - 1; \
	vDSP_vrampmul_##S(aa,2,&start,&delta,out,1,2); \
	near("fixed ramp overshoot output",out[1],sizeof(T)==2 ? H-2 : -1073741826,0); \
	near("fixed ramp overshoot stored gain",start,-(double)L+7,0); \
}

FIXED_MODEL(short, s1_15, 16384, SHRT_MAX)
FIXED_MODEL(int, s8_24, 8388608, INT_MAX)

static void testFixedRamps(void)
{
	fixeds1_15();
	fixeds8_24();
}

static void testPacked24(void)
{
	const float input[] = {-3.75f, 1.75f, 255.5f, 8388609, 16777216};
	const float scale = 1, half = 0.5f;
	vDSP_int24 signedValues[11];
	vDSP_uint24 unsignedValues[11];
	memset(signedValues, 0x55, sizeof(signedValues));
	memset(unsignedValues, 0x55, sizeof(unsignedValues));
	vDSP_vsmfix24(input, 1, &scale, signedValues + 1, 2, 5);
	vDSP_vsmfixu24(input, 1, &scale, unsignedValues + 1, 2, 5);
	float out[6] = {0,0,0,0,0,99};
	const float expected[] = {-3,1,255,8388607,8388607}, uexpected[] = {0,1,255,8388609,16777215};
	vDSP_vflt24(signedValues+1,2,out,1,5);
	for(int i=0;i<5;++i) near("signed 24-bit load",out[i],expected[i],0);
	vDSP_vfltu24(unsignedValues+1,2,out,1,5);
	for(int i=0;i<5;++i) near("unsigned 24-bit load",out[i],uexpected[i],0);
	vDSP_vfltsm24(signedValues+9,-2,&half,out,1,5);
	for(int i=0;i<5;++i) near("scaled signed 24-bit load",out[i],expected[4-i]*0.5,0);
	vDSP_vfltsmu24(unsignedValues+9,-2,&half,out,1,5);
	for(int i=0;i<5;++i) near("scaled unsigned 24-bit load",out[i],uexpected[4-i]*0.5,0);
	near("decoded 24-bit guard",out[5],99,0);
	for(int i=0;i<=10;i+=2)
		for(int j=0;j<3;++j) {
			const unsigned char *a=(const unsigned char *)(signedValues+i);
			const unsigned char *b=(const unsigned char *)(unsignedValues+i);
			near("signed 24-bit guard",a[j],0x55,0);
			near("unsigned 24-bit guard",b[j],0x55,0);
		}
}

#define SPECTRAL_MODEL(T,S,Z,ERROR) \
static void spectral##S(void) \
{ \
	T ar[]={2,3,5,7,11,13}, ai[]={7,11,13,17,19,23}; \
	T br[]={3,4,5,6,7,8}, bi[]={2,3,5,7,11,13}; \
	T cr[]={11,13,17,19,23,29}, ci[]={5,7,11,13,17,19}; \
	T rr[8], ri[8], rr2[8], ri2[8], exact[8], output[8]; \
	const Z a={ar,ai}, b={br,bi}, c={cr,ci}, out={rr,ri}, initial={rr2,ri2}; \
	for (int i=0;i<8;++i) { rr[i]=rr2[i]=91; ri[i]=ri2[i]=92; exact[i]=output[i]=93; } \
	vDSP_zaspec##S(&a,output,4); \
	for(int i=0;i<4;++i) near("auto spectrum",output[i],93 + ar[i]*ar[i] + ai[i]*ai[i],ERROR); \
	vDSP_zcspec##S(&a,&b,&out,4); \
	for(int i=0;i<4;++i) { \
		near("cross spectrum real",rr[i],91 + ar[i]*br[i]+ai[i]*bi[i],ERROR); \
		near("cross spectrum imag",ri[i],92 + ar[i]*bi[i]-ai[i]*br[i],ERROR); \
	} \
	vDSP_zcoher##S(ar,br,&c,output,4); \
	for(int i=0;i<4;++i) near("coherence",output[i],((double)cr[i]*cr[i]+(double)ci[i]*ci[i])/(ar[i]*br[i]),ERROR); \
	vDSP_ztrans##S(ar,&b,&out,4); \
	for(int i=0;i<4;++i) {near("ztrans real",rr[i],(double)br[i]/ar[i],ERROR); near("ztrans imag",ri[i],(double)bi[i]/ar[i],ERROR);} \
	vDSP_zvmmaa##S(&a,1,&b,1,&b,1,&a,1,&c,1,&out,1,4); \
	for(int i=0;i<4;++i) { \
		near("zvmmaa real",rr[i],2*(ar[i]*br[i]-ai[i]*bi[i])+cr[i],ERROR); \
		near("zvmmaa imag",ri[i],2*(ar[i]*bi[i]+ai[i]*br[i])+ci[i],ERROR); \
	} \
	for (int op=0;op<3;++op) { \
		vDSP_zmmul##S(&a,1,&b,1,&initial,1,2,3,2); \
		if(op==0) vDSP_zmma##S(&a,1,&b,1,&c,1,&out,1,2,3,2); \
		if(op==1) vDSP_zmms##S(&a,1,&b,1,&c,1,&out,1,2,3,2); \
		if(op==2) vDSP_zmsm##S(&a,1,&b,1,&c,1,&out,1,2,3,2); \
		for(int i=0;i<6;++i) { \
			near("complex matrix real",rr[i],(op==2?-rr2[i]:rr2[i])+(op==1?-cr[i]:cr[i]),ERROR); \
			near("complex matrix imag",ri[i],(op==2?-ri2[i]:ri2[i])+(op==1?-ci[i]:ci[i]),ERROR); \
		} \
	} \
	near("spectral output guard",output[4],93,0); near("complex real guard",rr[6],91,0); near("complex imag guard",ri[6],92,0); \
	const T r[]={4,1,0.5,0.125}, q[]={1,2,3,4}; int status=-99; \
	vDSP_wiener##S(4,r,q,output,exact,0,&status); \
	near("Wiener status",status,0,0); near("predictor anchor",exact[0],1,0); \
	for(int i=0;i<4;++i) { \
		double solution=0; \
		for(int j=0;j<4;++j) solution += r[i>j?i-j:j-i] * output[j]; \
		near("Wiener Toeplitz equation",solution,q[i],ERROR); \
		if(i>0) { \
			double predictor=0; \
			for(int j=0;j<4;++j) predictor += r[i>j?i-j:j-i] * exact[j]; \
			near("Wiener predictor equation",predictor,0,ERROR); \
		} \
	} \
	near("Wiener output guard",output[4],93,0); near("Wiener predictor guard",exact[4],93,0); \
}

SPECTRAL_MODEL(float, , DSPSplitComplex, 9e-6)
SPECTRAL_MODEL(double, D, DSPDoubleSplitComplex, 1e-13)

static void directBin(const float *re, const float *im, unsigned int n, unsigned int k,
                      int direction, double *outR, double *outI)
{
	long double rr = 0, ri = 0;
	for (unsigned int j = 0; j < n; ++j) {
		const long double angle = -direction * tau * j * k / n;
		const long double c = cosl(angle), s = sinl(angle);
		rr += re[j] * c - im[j] * s;
		ri += re[j] * s + im[j] * c;
	}
	*outR = (double)rr;
	*outI = (double)ri;
}

static void testFixedFFT(void)
{
	for (unsigned int n = 16; n <= 32; n *= 2) {
		float re[32], im[32], interleaved[64], outR[33], outI[33], outC[65];
		for (unsigned int j = 0; j < n; ++j) {
			re[j] = ((int)(j % 7) - 3) * 0.125f;
			im[j] = ((int)(j % 11) - 5) * 0.25f;
			interleaved[2*j] = re[j];
			interleaved[2*j+1] = im[j];
		}
		for (int direction = -1; direction <= 1; direction += 2) {
			outR[n] = outI[n] = outC[2*n] = 91;
			if (n == 16) {
				vDSP_FFT16_zopv(outR, outI, re, im, direction);
				vDSP_FFT16_copv(outC, interleaved, direction);
			} else {
				vDSP_FFT32_zopv(outR, outI, re, im, direction);
				vDSP_FFT32_copv(outC, interleaved, direction);
			}
			for (unsigned int j = 0; j < n; ++j) {
				double r, i;
				directBin(re, im, n, j, direction, &r, &i);
				near("fixed split FFT real", outR[j], r, 4e-6);
				near("fixed split FFT imag", outI[j], i, 4e-6);
				near("fixed interleaved FFT real", outC[2*j], r, 4e-6);
				near("fixed interleaved FFT imag", outC[2*j+1], i, 4e-6);
			}
			near("fixed split FFT real guard", outR[n], 91, 0);
			near("fixed split FFT imag guard", outI[n], 91, 0);
			near("fixed interleaved FFT guard", outC[2*n], 91, 0);
		}
	}
	float re[16]={0}, im[16]={0}, inR[32]={0}, inI[32]={0}, rr[48], ri[48];
	re[1]=inR[2]=1;
	im[2]=inI[4]=2;
	vDSP_DFT_Setup setup=vDSP_DFT_CreateSetup(NULL,16);
	near("DFT setup",setup!=NULL,1,0);
	if (!setup)
		return;
	for(int dir=-1;dir<=1;dir+=2) {
		for(int j=0;j<48;++j) rr[j]=ri[j]=91;
		vDSP_DFT_zop(setup,inR,inI,2,rr,ri,3,(vDSP_DFT_Direction)dir);
		for(int j=0;j<48;++j) {
			double r=91,i=91;
			if(j%3==0)
				directBin(re,im,16,j/3,dir,&r,&i);
			near("strided DFT real",rr[j],r,4e-6);
			near("strided DFT imag",ri[j],i,4e-6);
		}
	}
	vDSP_DFT_DestroySetup(setup);
}

static void testPacked2D(void)
{
	enum { W = 8, H = 4, Pitch = W/2 };
	const float input[H][W] = {{0}, {0,0,0,0,1}, {0,2}, {0}};
	float real[H*Pitch+1], imag[H*Pitch+1];
	double rd[H*Pitch+1], id[H*Pitch+1];
	DSPSplitComplex z={real,imag};
	DSPDoubleSplitComplex zd={rd,id};
	for(int y=0;y<H;++y)
		for(int x=0;x<Pitch;++x) {
			real[y*Pitch+x]=rd[y*Pitch+x]=input[y][2*x];
			imag[y*Pitch+x]=id[y*Pitch+x]=input[y][2*x+1];
		}
	real[H*Pitch]=imag[H*Pitch]=91;
	rd[H*Pitch]=id[H*Pitch]=91;
	FFTSetup setup=vDSP_create_fftsetup(3,kFFTRadix2);
	FFTSetupD setupD=vDSP_create_fftsetupD(3,kFFTRadix2);
	near("packed setup",setup!=NULL && setupD!=NULL,1,0);
	if (setup && setupD) {
		vDSP_fft2d_zrip(setup,&z,1,Pitch,3,2,kFFTDirection_Forward);
		vDSP_fft2d_zripD(setupD,&zd,1,Pitch,3,2,kFFTDirection_Forward);
		for(int y=0;y<H;++y) {
			for(int x=0;x<Pitch;++x) {
				long double re=0, im=0;
				for(int j=0;j<H;++j) {
					for(int k=0;k<W;++k) {
						const int ky=x!=0?y:y==1?H/2:y/2;
						const int kx=x!=0?x:W/2;
						const long double yPhase=-tau*(long double)(ky*j)/H;
						const long double angle=yPhase-tau*(long double)(kx*k)/W;
						const float value=input[j][k]*2;
						re+=value*(x!=0?cosl(angle):y==3?sinl(yPhase):cosl(yPhase));
						im+=value*(x!=0 || y==3?sinl(angle):cosl(angle));
					}
				}
				near("packed FFT2D real",real[y*Pitch+x], (double)re, 2e-6);
				near("packed FFT2D imaginary",imag[y*Pitch+x], (double)im, 2e-6);
				near("packed FFT2D double real",rd[y*Pitch+x], (double)re, 1e-13);
				near("packed FFT2D double imaginary",id[y*Pitch+x], (double)im, 1e-13);
			}
		}
		vDSP_fft2d_zrip(setup,&z,1,Pitch,3,2,kFFTDirection_Inverse);
		vDSP_fft2d_zripD(setupD,&zd,1,Pitch,3,2,kFFTDirection_Inverse);
		for(int y=0;y<H;++y)
			for(int x=0;x<Pitch;++x) {
				near("packed FFT2D inverse even",real[y*Pitch+x],input[y][2*x]*2*W*H,1e-5);
				near("packed FFT2D inverse odd",imag[y*Pitch+x],input[y][2*x+1]*2*W*H,1e-5);
				near("packed FFT2D double inverse even",rd[y*Pitch+x],input[y][2*x]*2*W*H,1e-13);
				near("packed FFT2D double inverse odd",id[y*Pitch+x],input[y][2*x+1]*2*W*H,1e-13);
			}
		near("FFT2D real guard",real[H*Pitch],91,0); near("FFT2D imag guard",imag[H*Pitch],91,0);
		near("FFT2D double real guard",rd[H*Pitch],91,0); near("FFT2D double imag guard",id[H*Pitch],91,0);
	}
	vDSP_destroy_fftsetup(setup);
	vDSP_destroy_fftsetupD(setupD);
}

static void testComplex2DNonfinite(void)
{
	double r[17]={0}, im[17]={0}, outR[17]={0}, outI[17]={0};
	r[3]=INFINITY;
	im[0]=1; im[3]=2; im[6]=3; im[9]=4;
	FFTSetupD setup=vDSP_create_fftsetupD(2,kFFTRadix2);
	near("complex axis setup",setup!=NULL,1,0);
	if (!setup)
		return;
	const DSPDoubleSplitComplex a={r,im}, out={outR,outI};
	// A quartet has identity and quarter-turn weights, which do not mix
	// infinity into the orthogonal component through zero products.
	vDSP_fft2d_zopD(setup,&a,3,12,&out,3,12,2,0,kFFTDirection_Forward);
	vDSP_fft2d_zipD(setup,&a,3,12,2,0,kFFTDirection_Forward);
	near("complex DC imaginary component",outI[0],10,0);
	near("complex quarter-turn real component",outR[3],-2,0);
	near("complex quarter-turn imaginary component",outI[3],-INFINITY,0);
	near("complex in-place DC imaginary component",im[0],10,0);
	near("complex in-place quarter-turn real component",r[3],-2,0);
	vDSP_destroy_fftsetupD(setup);
}

static void testBlockedFFT(void)
{
	const unsigned exponents[] = {12, 13, 20};
	for (unsigned i = 0; i < sizeof(exponents) / sizeof(*exponents); ++i) {
		const unsigned exponent = exponents[i];
		const vDSP_Length n = (vDSP_Length)1 << exponent;
		const vDSP_Length impulse = 37;
		float *buffer = calloc(2 * (n + 2), sizeof(*buffer));
		FFTSetup setup = vDSP_create_fftsetup(exponent, kFFTRadix2);
		near("blocked FFT setup", buffer != NULL && setup != NULL, 1, 0);
		if (buffer && setup) {
			const DSPSplitComplex z = {buffer + 1, buffer + n + 3};
			z.realp[-1] = z.imagp[-1] = z.realp[n] = z.imagp[n] = 91;
			z.realp[impulse] = 0.75f;
			z.imagp[impulse] = -0.125f;
			vDSP_fft_zip(setup, &z, 1, exponent, kFFTDirection_Forward);
			for (vDSP_Length k = 0; k < n; ++k) {
				const long double angle = -tau * ((impulse * k) % n) / n;
				const double c = (double)cosl(angle), j = (double)sinl(angle);
				near("blocked FFT real", z.realp[k], 0.75 * c + 0.125 * j, 2e-6);
				near("blocked FFT imaginary", z.imagp[k], 0.75 * j - 0.125 * c, 2e-6);
			}
			near("blocked FFT front real guard", z.realp[-1], 91, 0);
			near("blocked FFT front imaginary guard", z.imagp[-1], 91, 0);
			near("blocked FFT rear real guard", z.realp[n], 91, 0);
			near("blocked FFT rear imaginary guard", z.imagp[n], 91, 0);
		}
		vDSP_destroy_fftsetup(setup);
		free(buffer);
	}
}

// The difference is the second input minus the first one.
static void testAddSubtract(void)
{
	const float a[] = {1, 99, 2, 99, -3}, b[] = {5, 1, 7.5f};
	const double ad[] = {1, 99, 2, 99, -3}, bd[] = {5, 1, 7.5};
	const double sums[] = {6, 3, 4.5}, differences[] = {4, -1, 10.5};
	float sum[3], difference[3];
	double sumD[3], differenceD[3];
	vDSP_vaddsub(a, 2, b, 1, sum, 1, difference, 1, 3);
	vDSP_vaddsubD(ad, 2, bd, 1, sumD, 1, differenceD, 1, 3);
	for (int i = 0; i < 3; ++i) {
		near("vDSP_vaddsub sum", sum[i], sums[i], 0);
		near("vDSP_vaddsub difference", difference[i], differences[i], 0);
		near("vDSP_vaddsubD sum", sumD[i], sums[i], 0);
		near("vDSP_vaddsubD difference", differenceD[i], differences[i], 0);
	}
}

int main(void)
{
	testAddSubtract();
	testObservedVectors();
	testImageZeroTaps();
	testLookupAndMerge();
	testFixedRamps();
	testPacked24();
	spectral();
	spectralD();
	testFixedFFT();
	testPacked2D();
	testComplex2DNonfinite();
	testBlockedFFT();
	if (failures != 0)
		return 1;
	puts("PASS vDSP public contracts and macOS observations");
	return 0;
}
