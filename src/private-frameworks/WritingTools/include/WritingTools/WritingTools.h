/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef WRITINGTOOLS_H
#define WRITINGTOOLS_H

#import <Foundation/Foundation.h>

#ifndef WRITINGTOOLS_EXPORT
#define WRITINGTOOLS_EXPORT __attribute__((visibility("default")))
#endif

extern WRITINGTOOLS_EXPORT NSString * const BaseResponseKey;
extern WRITINGTOOLS_EXPORT NSString * const InputContextHistoryKey;
extern WRITINGTOOLS_EXPORT NSString * const SelectedEntryKey;
extern WRITINGTOOLS_EXPORT NSString * const WTWritingToolsPreservedAttributeName;

/* GUESS: exact reference version values/format unrecorded; placeholder stub values. */
extern WRITINGTOOLS_EXPORT double WritingToolsVersionNumber;
extern WRITINGTOOLS_EXPORT const unsigned char WritingToolsVersionString[];

WRITINGTOOLS_EXPORT
@interface WTAvailability : NSObject
@end

WRITINGTOOLS_EXPORT
@interface WTBSCompatibleAttributedString : NSObject
@end

WRITINGTOOLS_EXPORT
@interface WTContext : NSObject
@end

WRITINGTOOLS_EXPORT
@interface WTSession : NSObject
@end

WRITINGTOOLS_EXPORT
@interface WTSmartReplyConfiguration : NSObject
@end

WRITINGTOOLS_EXPORT
@interface WTTextSuggestion : NSObject
@end

#endif
