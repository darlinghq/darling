/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _GAMEPLAYKIT_BASE_H_
#define _GAMEPLAYKIT_BASE_H_

#import <Foundation/Foundation.h>
#import <simd/simd.h>
#import <Availability.h>
#import <TargetConditionals.h>

#ifdef __cplusplus
#define GK_EXPORT extern "C" __attribute__((visibility("default")))
#else
#define GK_EXPORT extern __attribute__((visibility("default")))
#endif

#define GK_DEFAULT __attribute__((visibility("default")))

#define GK_BASE_AVAILABILITY NS_CLASS_AVAILABLE(10_11, 9_0)
#define GK_BASE_AVAILABILITY_2 NS_CLASS_AVAILABLE(10_12, 10_0)
#define GK_BASE_AVAILABILITY_3 NS_CLASS_AVAILABLE(10_13, 11_0)
#define GK_AVAILABLE __OSX_AVAILABLE_STARTING

#define GK_FORCE_INLINE __inline__ __attribute__((always_inline))
#define GK_LIKELY(x) __builtin_expect(!!(x), 1)
#define GK_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define GKInspectable __attribute__((annotate("gk_inspectable")))

#endif /* _GAMEPLAYKIT_BASE_H_ */
