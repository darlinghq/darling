/*
 * Copyright (c) 2002 Apple Computer, Inc. All rights reserved.
 *
 * @APPLE_LICENSE_HEADER_START@
 * 
 * The contents of this file constitute Original Code as defined in and
 * are subject to the Apple Public Source License Version 1.1 (the
 * "License").  You may not use this file except in compliance with the
 * License.  Please obtain a copy of the License at
 * http://www.apple.com/publicsource and read it before using this file.
 * 
 * This Original Code and all software distributed under the License are
 * distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND, EITHER
 * EXPRESS OR IMPLIED, AND APPLE HEREBY DISCLAIMS ALL SUCH WARRANTIES,
 * INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE OR NON-INFRINGEMENT.  Please see the
 * License for the specific language governing rights and limitations
 * under the License.
 * 
 * @APPLE_LICENSE_HEADER_END@
 */
#ifndef __MATH_H__
#define __MATH_H__

#if (defined(__ppc__) || defined(__ppc64__))
#include "architecture/ppc/math.h"
#elif (defined (__i386__) || defined( __x86_64__ ))
#include "architecture/i386/math.h"
#elif defined(__arm__) || defined(__arm64__)
#include "architecture/arm/math.h"
#else
#error Unknown architecture
#endif

#include <sys/cdefs.h>

__BEGIN_DECLS

struct __float2 { float __sinval; float __cosval; };
struct __double2 { double __sinval; double __cosval; };

extern struct __float2 __sincosf_stret(float v);
extern struct __double2 __sincos_stret(double v);
extern struct __float2 __sincospif_stret(float v);
extern struct __double2 __sincospi_stret(double v);

extern float __sinpif(float);
extern double __sinpi(double);
extern float __cospif(float);
extern double __cospi(double);
extern float __tanpif(float);
extern double __tanpi(double);

extern float __exp10f(float);
extern double __exp10(double);

/* C23: rounds halfway cases to even, in any rounding direction */
extern double roundeven(double);
extern float roundevenf(float);

__END_DECLS

#endif /* __MATH_H__ */
