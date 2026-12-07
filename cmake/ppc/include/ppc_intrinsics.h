/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The PowerPC floating point intrinsics that Mac OS X's compiler offered in <ppc_intrinsics.h>
 * (__fabs, __fmadd, __setflm, ...), written with inline assembly for compilers that do not ship that
 * header. Only the ones the libraries of this tree use are provided.
 */
#ifndef DARLING_PPC_INTRINSICS_H
#define DARLING_PPC_INTRINSICS_H

#if !defined(__ppc__)
#error "ppc_intrinsics.h is for 32-bit PowerPC"
#endif

static inline double __fabs(double x)
{
	double r;
	__asm__ ("fabs %0, %1" : "=f" (r) : "f" (x));
	return r;
}

static inline double __fnabs(double x)
{
	double r;
	__asm__ ("fnabs %0, %1" : "=f" (r) : "f" (x));
	return r;
}

/* a >= 0 ? b : c */
static inline double __fsel(double a, double b, double c)
{
	double r;
	__asm__ ("fsel %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline float __fsels(float a, float b, float c)
{
	double r;
	__asm__ ("fsel %0, %1, %2, %3" : "=f" (r) : "f" ((double) a), "f" ((double) b), "f" ((double) c));
	return (float) r;
}

static inline double __fmadd(double a, double b, double c)
{
	double r;
	__asm__ ("fmadd %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline float __fmadds(float a, float b, float c)
{
	float r;
	__asm__ ("fmadds %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline double __fmsub(double a, double b, double c)
{
	double r;
	__asm__ ("fmsub %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline double __fnmadd(double a, double b, double c)
{
	double r;
	__asm__ ("fnmadd %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline double __fnmsub(double a, double b, double c)
{
	double r;
	__asm__ ("fnmsub %0, %1, %2, %3" : "=f" (r) : "f" (a), "f" (b), "f" (c));
	return r;
}

static inline double __fmul(double a, double b)
{
	double r;
	__asm__ ("fmul %0, %1, %2" : "=f" (r) : "f" (a), "f" (b));
	return r;
}

static inline double __fsqrt(double x)
{
	double r;
	__asm__ ("fsqrt %0, %1" : "=f" (r) : "f" (x));
	return r;
}

/* the floating point status and control register, as the bits of a double */
static inline double __mffs(void)
{
	double r;
	__asm__ volatile ("mffs %0" : "=f" (r));
	return r;
}

static inline void __mtfsf(int mask, double value)
{
	__asm__ volatile ("mtfsf %0, %1" : : "n" (255), "f" (value));
}

/* installs the register and returns what it held before */
static inline double __setflm(double value)
{
	double old = __mffs();
	__asm__ volatile ("mtfsf 255, %0" : : "f" (value));
	return old;
}

#endif
