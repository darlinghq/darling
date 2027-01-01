/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <WritingTools/WritingTools.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "WritingTools.m must be compiled with MRC (-fno-objc-arc)"
#endif

WRITINGTOOLS_EXPORT NSString * const BaseResponseKey = @"BaseResponseKey";
WRITINGTOOLS_EXPORT NSString * const InputContextHistoryKey = @"InputContextHistoryKey";
WRITINGTOOLS_EXPORT NSString * const SelectedEntryKey = @"SelectedEntryKey";
WRITINGTOOLS_EXPORT NSString * const WTWritingToolsPreservedAttributeName = @"WTWritingToolsPreserved";

/* GUESS: exact reference version values/format unrecorded; placeholder stub values. */
WRITINGTOOLS_EXPORT double WritingToolsVersionNumber = 1.0;
WRITINGTOOLS_EXPORT const unsigned char WritingToolsVersionString[] = "1.0.0";

#define WT_FWD_CLASS(Cls) \
	WRITINGTOOLS_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

WT_FWD_CLASS(WTAvailability)
WT_FWD_CLASS(WTBSCompatibleAttributedString)
WT_FWD_CLASS(WTContext)
WT_FWD_CLASS(WTSession)
WT_FWD_CLASS(WTSmartReplyConfiguration)
WT_FWD_CLASS(WTTextSuggestion)
