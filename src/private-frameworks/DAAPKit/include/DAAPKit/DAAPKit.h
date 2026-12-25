/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DARLING_DAAPKIT_H
#define DARLING_DAAPKIT_H

#import <Foundation/Foundation.h>

/* Clean-room declarations derived from Rung 5 metadata (9 exports) and
   Rung 4 guest probe G-batch2-consts (class superclasses and string values).
   GUESS: string constants typed as NSString *const (vs CFStringRef; toll-free
   bridged). Error codes, userInfo keys, ivar layouts, selectors, properties,
   and C function signatures/ownership semantics are UNKNOWN. */

FOUNDATION_EXPORT NSString *const DKDAAPParserErrorDomain;
FOUNDATION_EXPORT NSString *const DKDAAPWriterErrorDomain;

/* UNKNOWN/GUESS (Rung 6): exact parameter types, arity, return type, and
   Copy-ownership rules are unverified; declared as void *(void) stubs
   returning NULL. */
FOUNDATION_EXPORT void *DKParseUtilitiesCopyStringFromBytes(void);
FOUNDATION_EXPORT void *NSStringFromDAAPCode(void);
FOUNDATION_EXPORT void *NSStringFromDAAPValueType(void);

__attribute__((visibility("default")))
@interface DKDAAPParser : NSObject
@end

__attribute__((visibility("default")))
@interface DKDAAPWriter : NSObject
@end

#endif
