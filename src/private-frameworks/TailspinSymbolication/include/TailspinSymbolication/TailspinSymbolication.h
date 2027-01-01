/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef TAILSPIN_SYMBOLICATION_H
#define TAILSPIN_SYMBOLICATION_H

#import <Foundation/Foundation.h>

#define TS_EXPORT __attribute__((visibility("default")))

TS_EXPORT extern NSString *const SymbolicationServerOptionKey_HasTextExec;
TS_EXPORT extern NSString *const SymbolicationServerOptionKey_ShouldCacheSymbols;
TS_EXPORT extern NSString *const SymbolicationServerOptionKey_UseDsymForUUID;

TS_EXPORT extern NSString *const TSPSymbols_BinaryContainsTextExecKey;
TS_EXPORT extern NSString *const TSPSymbols_BinaryNameKey;
TS_EXPORT extern NSString *const TSPSymbols_BinaryPathKey;
TS_EXPORT extern NSString *const TSPSymbols_BinaryTextSizeKey;
TS_EXPORT extern NSString *const TSPSymbols_BinaryVersionKey;
TS_EXPORT extern NSString *const TSPSymbols_BundleIdentifierKey;
TS_EXPORT extern NSString *const TSPSymbols_BundleShortVersionKey;
TS_EXPORT extern NSString *const TSPSymbols_BundleVersionKey;
TS_EXPORT extern NSString *const TSPSymbols_InlineSymbolsKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolLengthKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolNameKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolOffsetKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolSourceColNumberKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolSourceFileNameKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolSourceLengthKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolSourceLineNumberKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolSourceOffsetKey;
TS_EXPORT extern NSString *const TSPSymbols_SymbolsDictionaryKey;
TS_EXPORT extern NSString *const TSPSymbols_UUIDKey;

TS_EXPORT extern const double TailspinSymbolicationVersionNumber;
TS_EXPORT extern const unsigned char TailspinSymbolicationVersionString[];

TS_EXPORT
@interface TailspinSymbolicationClient : NSObject
#if !defined(__LP64__)
{
@private
	void *_reserved;
}
#endif
@end

#undef TS_EXPORT

#endif
