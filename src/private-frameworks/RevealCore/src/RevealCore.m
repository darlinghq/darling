/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <RevealCore/RevealCore.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "RevealCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define RV_EXPORT __attribute__((visibility("default")))

RV_EXPORT NSString *const RVContextTypeSceneThumbnailKey = @"RVContextTypeSceneThumbnailKey";
RV_EXPORT NSString *const RVReportAnIssueMetadataPreviewImage = @"RVReportAnIssueMetadataPreviewImage";

/* GUESS: exact version values unknown. */
RV_EXPORT double RevealCoreVersionNumber = 1.0;
RV_EXPORT const unsigned char RevealCoreVersionString[] = "@(#)PROGRAM:RevealCore\n";

#define RV_FWD_CLASS(Cls) \
	@implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

RV_FWD_CLASS(RVDocumentContext)
RV_FWD_CLASS(RVItem)
RV_FWD_CLASS(RVQuery)
RV_FWD_CLASS(RVSelection)
