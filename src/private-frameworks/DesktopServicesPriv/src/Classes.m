// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

#define DSP_STUB_CLASS(name) \
	@interface name : NSObject \
	@end \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	@end

DSP_STUB_CLASS(DSArchiveService)
DSP_STUB_CLASS(DSArchivedItemDescriptor)
DSP_STUB_CLASS(FIAllTagsNode)
DSP_STUB_CLASS(FIAnalytics)
DSP_STUB_CLASS(FIAnalyticsRecord)
DSP_STUB_CLASS(FIArchiveOperation)
DSP_STUB_CLASS(FIChildrenIterator)
DSP_STUB_CLASS(FICompoundNode)
DSP_STUB_CLASS(FICopyOperation)
DSP_STUB_CLASS(FICustomNode)
DSP_STUB_CLASS(FIDSNode)
DSP_STUB_CLASS(FIDeleteOperation)
DSP_STUB_CLASS(FIFolderSize)
DSP_STUB_CLASS(FIMoveOperation)
DSP_STUB_CLASS(FIMutableNodePropertyList)
DSP_STUB_CLASS(FINewFolderOperation)
DSP_STUB_CLASS(FINode)
DSP_STUB_CLASS(FINodeIteratorWithExtraChildren)
DSP_STUB_CLASS(FINodeObserver)
DSP_STUB_CLASS(FINodePropertyList)
DSP_STUB_CLASS(FIOperation)
DSP_STUB_CLASS(FIOperationError)
DSP_STUB_CLASS(FIOperationRecord)
DSP_STUB_CLASS(FIOperationReply)
DSP_STUB_CLASS(FIProviderDomain)
DSP_STUB_CLASS(FIProxyNode)
DSP_STUB_CLASS(FIRenameOperation)
DSP_STUB_CLASS(FIUnarchiveOperation)
