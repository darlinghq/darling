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

#ifndef _CORESPOTLIGHT_CSBASE_H_
#define _CORESPOTLIGHT_CSBASE_H_

#import <Foundation/Foundation.h>

#if !defined(CORESPOTLIGHT_EXPORT)
#ifdef __cplusplus
#define CORESPOTLIGHT_EXPORT extern "C" __attribute__((visibility("default")))
#else
#define CORESPOTLIGHT_EXPORT extern __attribute__((visibility("default")))
#endif
#endif

#ifndef CS_AVAILABLE
#define CS_AVAILABLE(mac, ios) NS_AVAILABLE(10_11, ios)
#endif

#ifndef CS_CLASS_AVAILABLE
#define CS_CLASS_AVAILABLE(mac, ios) __attribute__((visibility("default"))) NS_CLASS_AVAILABLE(10_11, ios)
#endif

#ifndef CS_DEPRECATED
#define CS_DEPRECATED(_macIntro, _macDep, _iosIntro, _iosDep, ...) NS_DEPRECATED(10_11, 10_11, _iosIntro, _iosDep, __VA_ARGS__)
#endif

#ifndef CS_TVOS_UNAVAILABLE
#define CS_TVOS_UNAVAILABLE __TVOS_PROHIBITED
#endif

#endif /* _CORESPOTLIGHT_CSBASE_H_ */
