/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <TailspinSymbolication/TailspinSymbolication.h>

#define TS_EXPORT __attribute__((visibility("default")))

TS_EXPORT NSString *const SymbolicationServerOptionKey_HasTextExec = @"hasTextExec";
TS_EXPORT NSString *const SymbolicationServerOptionKey_ShouldCacheSymbols = @"shouldCacheSymbols";
TS_EXPORT NSString *const SymbolicationServerOptionKey_UseDsymForUUID = @"useDsymForUUID";

TS_EXPORT NSString *const TSPSymbols_BinaryContainsTextExecKey = @"TEXT_EXEC";
TS_EXPORT NSString *const TSPSymbols_BinaryNameKey = @"Name";
TS_EXPORT NSString *const TSPSymbols_BinaryPathKey = @"Path";
TS_EXPORT NSString *const TSPSymbols_BinaryTextSizeKey = @"Size";
TS_EXPORT NSString *const TSPSymbols_BinaryVersionKey = @"BinaryVersion";
TS_EXPORT NSString *const TSPSymbols_BundleIdentifierKey = @"BundleID";
TS_EXPORT NSString *const TSPSymbols_BundleShortVersionKey = @"BundleShortVersion";
TS_EXPORT NSString *const TSPSymbols_BundleVersionKey = @"BundleVersion";
TS_EXPORT NSString *const TSPSymbols_InlineSymbolsKey = @"InlineSymbols";
TS_EXPORT NSString *const TSPSymbols_SymbolLengthKey = @"Length";
TS_EXPORT NSString *const TSPSymbols_SymbolNameKey = @"Name";
TS_EXPORT NSString *const TSPSymbols_SymbolOffsetKey = @"Offset";
TS_EXPORT NSString *const TSPSymbols_SymbolSourceColNumberKey = @"ColNumber";
TS_EXPORT NSString *const TSPSymbols_SymbolSourceFileNameKey = @"FileName";
TS_EXPORT NSString *const TSPSymbols_SymbolSourceLengthKey = @"SourceLength";
TS_EXPORT NSString *const TSPSymbols_SymbolSourceLineNumberKey = @"LineNumber";
TS_EXPORT NSString *const TSPSymbols_SymbolSourceOffsetKey = @"SourceOffset";
TS_EXPORT NSString *const TSPSymbols_SymbolsDictionaryKey = @"Symbols";
TS_EXPORT NSString *const TSPSymbols_UUIDKey = @"UUID_String";

TS_EXPORT const double TailspinSymbolicationVersionNumber = 250.2;
TS_EXPORT const unsigned char TailspinSymbolicationVersionString[] = "TailspinSymbolication-250.2.0";

@implementation TailspinSymbolicationClient
#if defined(__LP64__)
{
	void *_reserved;
}
#endif
@end

#undef TS_EXPORT
