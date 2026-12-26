/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NetAppsUtilities/NetAppsUtilities.h>

#define NAU_EXPORT __attribute__((visibility("default")))

/* String constant (Rung 4 black-box guest probe) */
NAU_EXPORT NSString *const NAErrorDomain = @"NAErrorDomain";

/*
 * Global block constants (Rung 4 class=__NSGlobalBlock__).
 * Exact spelling "Comparision" is preserved on Double and Float.
 * Signatures and behaviors are UNKNOWN (GUESS non-capturing placeholders).
 */
NAU_EXPORT void (^const kNAIdentityBuilderDefaultComparisonBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderDefaultDoubleComparisionBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderDefaultFloatComparisionBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderDefaultHashBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderDefaultNSNumberComparisonBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderPointerComparisonBlock)(void) = ^{};
NAU_EXPORT void (^const kNAIdentityBuilderPointerHashBlock)(void) = ^{};

/* TAGGED_OR_NON_OBJC symbol (UNKNOWN type/value; conservative GUESS NULL) */
NAU_EXPORT const void *const NAFutureCallbackStack = NULL;

/* C functions (all signatures/semantics UNKNOWN; minimal GUESS stubs) */
NAU_EXPORT void NACancelableCancel(id cancelable)
{
	(void)cancelable;
}

NAU_EXPORT id NAEmptyResult(void)
{
	return [NSNull null];
}

NAU_EXPORT BOOL NAEqualObjects(id a, id b)
{
	return (a == b) || (a != nil && b != nil && [a isEqual:b]);
}

NAU_EXPORT NSString *NAStringFromBOOL(BOOL value)
{
	return value ? @"YES" : @"NO";
}

NAU_EXPORT NSString *NSStringFromNADiffOperationType(NSUInteger type)
{
	(void)type;
	return @"";
}

NAU_EXPORT NSDictionary *_NADictionaryOfMetrics(id first, ...)
{
	(void)first;
	return nil;
}

NAU_EXPORT void _NAPopScopedDescriptor(id descriptor)
{
	(void)descriptor;
}

NAU_EXPORT void _NAPushScopedDescriptor(id descriptor)
{
	(void)descriptor;
}

/*
 * Objective-C classes (22 classes). On LP64, opaque _na_pad ivars live in the
 * implementation block so compiler-generated _OBJC_IVAR_ symbols stay private
 * external and are not exported by the framework.
 */
#define NAU_PAD_CLASS(name, pad_bytes) \
	@implementation name \
	{ \
		unsigned char _na_pad[pad_bytes]; \
	} \
	@end

#if defined(__LP64__)
NAU_PAD_CLASS(NACancelationToken, 16)
NAU_PAD_CLASS(NADeallocationSentinel, 24)
NAU_PAD_CLASS(NADecayingTimer, 32)
NAU_PAD_CLASS(NADelegateDispatcher, 48)
NAU_PAD_CLASS(NADelegateMethodLogSettings, 32)
NAU_PAD_CLASS(NADescriptionBuilder, 48)
NAU_PAD_CLASS(NAFuture, 48)
NAU_PAD_CLASS(NAGroupDiffOperation, 32)
NAU_PAD_CLASS(NAGroupedItemDiff, 40)
NAU_PAD_CLASS(NAIdentity, 8)
NAU_PAD_CLASS(NAIdentityBuilder, 16)
NAU_PAD_CLASS(NAItemDiffOperation, 32)
NAU_PAD_CLASS(NAPair, 16)
NAU_PAD_CLASS(NAPromise, 8)
NAU_PAD_CLASS(NAQueue, 16)
NAU_PAD_CLASS(NASimpleDiffableItemGroup, 16)
NAU_PAD_CLASS(NATreeNode, 16)
NAU_PAD_CLASS(NAUniqueArrayDiff, 48)
NAU_PAD_CLASS(NAUniqueArrayDiffOptions, 32)
NAU_PAD_CLASS(NAValueThrottler, 40)
#else
@implementation NACancelationToken @end
@implementation NADeallocationSentinel @end
@implementation NADecayingTimer @end
@implementation NADelegateDispatcher @end
@implementation NADelegateMethodLogSettings @end
@implementation NADescriptionBuilder @end
@implementation NAFuture @end
@implementation NAGroupDiffOperation @end
@implementation NAGroupedItemDiff @end
@implementation NAIdentity @end
@implementation NAIdentityBuilder @end
@implementation NAItemDiffOperation @end
@implementation NAPair @end
@implementation NAPromise @end
@implementation NAQueue @end
@implementation NASimpleDiffableItemGroup @end
@implementation NATreeNode @end
@implementation NAUniqueArrayDiff @end
@implementation NAUniqueArrayDiffOptions @end
@implementation NAValueThrottler @end
#endif

@implementation NAScheduler @end
@implementation NAMutableTreeNode @end
