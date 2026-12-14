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
 * Clean-room bit-exact single-precision vector math implementations (vForce)
 * matching macOS ARM64 Accelerate/vecLib libvMisc to 0 ULP:
 *   vvexpf, vvlog2f, vvlog10f, vvtanhf (and their Fortran/uppercase aliases).
 *
 * Strictly derived via black-box numerical spectroscopy against the public
 * Accelerate <vecLib/vForce.h> interface. Safe for in-place (z == x) calls.
 */

#pragma STDC FP_CONTRACT OFF

#include <libvMisc/libvMisc.h>

#include <math.h>
#include <stdint.h>
#include <string.h>

static inline float vm_u2f(uint32_t u)
{
	float f;
	memcpy(&f, &u, sizeof(f));
	return f;
}

static inline uint32_t vm_f2u(float f)
{
	uint32_t u;
	memcpy(&u, &f, sizeof(u));
	return u;
}

/* =========================================================================
 * vvexpf — floor-reduced degree-6 FMA Horner on [0, ln 2)
 * ========================================================================= */

static inline float vm_scale_exp2_f32(float p, int32_t ki)
{
	if (ki > 127)
	{
		float s1 = vm_u2f((uint32_t)(64 + 127) << 23);
		float s2 = vm_u2f((uint32_t)((ki - 64) + 127) << 23);
		return (p * s1) * s2;
	}
	if (ki < -126)
	{
		float s1 = vm_u2f((uint32_t)(-64 + 127) << 23);
		float s2 = vm_u2f((uint32_t)((ki + 64) + 127) << 23);
		return (p * s1) * s2;
	}
	return p * vm_u2f((uint32_t)(ki + 127) << 23);
}

static inline float vm_vvexpf_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax >= 0x7f800000u)
	{
		if (ax > 0x7f800000u)
			return x + x;
		return (ux & 0x80000000u) ? 0.0f : vm_u2f(0x7f800000u);
	}
	if (x > vm_u2f(0x42b17217u))
		return vm_u2f(0x7f800000u);
	if (x < vm_u2f(0xc2cff1b4u))
		return 0.0f;

	const float inv_ln2 = vm_u2f(0x3fb8aa3bu);
	const float ln2_hi  = vm_u2f(0x3f318000u);
	const float ln2_lo  = vm_u2f(0xb95e8083u);
	const float c2      = vm_u2f(0x3f000001u);
	const float c3      = vm_u2f(0x3e2aa92bu);
	const float c4      = vm_u2f(0x3d2aee9au);
	const float c5      = vm_u2f(0x3c045bfbu);
	const float c6      = vm_u2f(0x3aea6bc0u);

	float kf = floorf(x * inv_ln2);
	int32_t ki = (int32_t)kf;
	float r = fmaf(-kf, ln2_lo, fmaf(-kf, ln2_hi, x));

	float p = fmaf(c6, r, c5);
	p = fmaf(p, r, c4);
	p = fmaf(p, r, c3);
	p = fmaf(p, r, c2);
	p = fmaf(p, r, 1.0f);
	p = fmaf(p, r, 1.0f);
	return vm_scale_exp2_f32(p, ki);
}

void vvexpf(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvexpf_scalar(x[i]);
}

void vvexpf_(float* z, const float* x, const int* n) { vvexpf(z, x, n); }
void VVEXPF(float* z, const float* x, const int* n)  { vvexpf(z, x, n); }
void VVEXPF_(float* z, const float* x, const int* n) { vvexpf(z, x, n); }

/* =========================================================================
 * vvlog2f & vvlog10f — 9-entry Gal table + Estrin polynomial (0 / 2^32)
 * ========================================================================= */

static const uint32_t VM_VVLOG2_INVC[9] = {
	0x3fba8debu, 0x3faad23bu, 0x3f9d7339u, 0x3f92c6acu, 0x3f8827e9u,
	0x3f800000u, 0x3f642f47u, 0x3f4d34fau, 0x3f3a8debu
};

static const uint32_t VM_VVLOG2_T[9] = {
	0xbf0b1fb1u, 0xbed52af4u, 0xbe98f5dcu, 0xbe4a3655u, 0xbdb68248u,
	0x00000000u, 0x3e29ecacu, 0x3ea35c65u, 0x3ee9c09eu
};

static inline float vm_vvlog2f_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax == 0u)
		return vm_u2f(0xff800000u);
	if (ax > 0x7f800000u || ux >= 0x80000000u)
		return vm_u2f(0x7fc00000u);
	if (ux == 0x7f800000u)
		return x;

	int32_t e = 0;
	if (ux < 0x00800000u)
	{
		x *= 0x1.0p+24f;
		ux = vm_f2u(x);
		e = -24;
	}

	uint32_t u_adj = ux - 0x3f3504f4u;
	e += (int32_t)u_adj >> 23;
	uint32_t um = (u_adj & 0x007fffffu) + 0x3f3504f4u;
	float m = vm_u2f(um);
	int idx = (int)(((um + 0x00080000u) >> 20) - 0x3f3u);

	float r = fmaf(m, vm_u2f(VM_VVLOG2_INVC[idx]), -1.0f);
	float r2 = r * r;
	float r5 = (r2 * r2) * r;
	float p03 = fmaf(r2, fmaf(r, vm_u2f(0xbeb92e1du), vm_u2f(0x3ef63993u)),
	                     fmaf(r, vm_u2f(0xbf38aa2du), vm_u2f(0x3fb8aa3bu)));
	float base = fmaf(r5, vm_u2f(0x3e920aa6u), (float)e + vm_u2f(VM_VVLOG2_T[idx]));
	return r * p03 + base;
}

static inline float vm_vvlog10f_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;

	if (ax == 0u)
		return vm_u2f(0xff800000u);
	if (ax > 0x7f800000u || ux >= 0x80000000u)
		return vm_u2f(0x7fc00000u);
	if (ux == 0x7f800000u)
		return x;
	return vm_u2f(0x3e9a209bu) * vm_vvlog2f_scalar(x);
}

void vvlog2f(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvlog2f_scalar(x[i]);
}

void vvlog2f_(float* z, const float* x, const int* n) { vvlog2f(z, x, n); }
void VVLOG2F(float* z, const float* x, const int* n)  { vvlog2f(z, x, n); }
void VVLOG2F_(float* z, const float* x, const int* n) { vvlog2f(z, x, n); }

void vvlog10f(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvlog10f_scalar(x[i]);
}

void vvlog10f_(float* z, const float* x, const int* n) { vvlog10f(z, x, n); }
void VVLOG10F(float* z, const float* x, const int* n)  { vvlog10f(z, x, n); }
void VVLOG10F_(float* z, const float* x, const int* n) { vvlog10f(z, x, n); }

/* =========================================================================
 * vvtanhf — vvexpm1f(2|x|) / (vvexpm1f(2|x|) + 2) (0 / 2^32)
 * ========================================================================= */

static inline float vm_vvexpm1f_pos(float u)
{
	const float inv_ln2 = vm_u2f(0x3fb8aa3bu);
	const float ln2_hi  = vm_u2f(0x3f317000u);
	const float ln2_lo  = vm_u2f(0x3805fdf4u);

	float kf = rintf(u * inv_ln2);
	int ki = (int)kf;
	float r = fmaf(-kf, ln2_lo, fmaf(-kf, ln2_hi, u));
	float r2 = r * r;

	float p = fmaf(r,
	          fmaf(r,
	          fmaf(r,
	          fmaf(r,
	          fmaf(r, vm_u2f(0x39506967u), vm_u2f(0x3ab743ceu)),
	                  vm_u2f(0x3c088908u)),
	                  vm_u2f(0x3d2aa9c1u)),
	                  vm_u2f(0x3e2aaaaau)),
	                  0.5f);
	p = fmaf(r2, p, r);
	if (ki == 0)
		return p;

	float scale = vm_u2f((uint32_t)((ki + 127) << 23));
	return fmaf(scale, 1.0f + p, -1.0f);
}

static inline float vm_vvtanhf_scalar(float x)
{
	uint32_t ux = vm_f2u(x);
	uint32_t ax = ux & 0x7fffffffu;
	uint32_t sgn = ux & 0x80000000u;

	if (ax >= 0x7f800000u)
	{
		if (ax > 0x7f800000u)
			return x + x;
		return vm_u2f(sgn | 0x3f800000u);
	}
	if (ax >= 0x41102cb4u)
		return vm_u2f(sgn | 0x3f800000u);
	if (ax < 0x333504f4u)
		return x;

	float fx = vm_u2f(ax);
	float m = vm_vvexpm1f_pos(2.0f * fx);
	float r = m / (m + 2.0f);
	return vm_u2f(vm_f2u(r) | sgn);
}

void vvtanhf(float* z, const float* x, const int* n)
{
	if (!z || !x || !n || *n <= 0)
		return;
	int count = *n;
	for (int i = 0; i < count; i++)
		z[i] = vm_vvtanhf_scalar(x[i]);
}

void vvtanhf_(float* z, const float* x, const int* n) { vvtanhf(z, x, n); }
void VVTANHF(float* z, const float* x, const int* n)  { vvtanhf(z, x, n); }
void VVTANHF_(float* z, const float* x, const int* n) { vvtanhf(z, x, n); }
