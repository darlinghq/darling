/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _NETAPPSUTILITIES_H_
#define _NETAPPSUTILITIES_H_

#import <Foundation/Foundation.h>

#ifdef __cplusplus
extern "C" {
#endif

/* String constant (Rung 4 black-box guest probe) */
extern NSString *const NAErrorDomain;

/* Global block constants (Rung 4 class=__NSGlobalBlock__; signatures UNKNOWN/GUESS) */
extern void (^const kNAIdentityBuilderDefaultComparisonBlock)(void);
extern void (^const kNAIdentityBuilderDefaultDoubleComparisionBlock)(void);
extern void (^const kNAIdentityBuilderDefaultFloatComparisionBlock)(void);
extern void (^const kNAIdentityBuilderDefaultHashBlock)(void);
extern void (^const kNAIdentityBuilderDefaultNSNumberComparisonBlock)(void);
extern void (^const kNAIdentityBuilderPointerComparisonBlock)(void);
extern void (^const kNAIdentityBuilderPointerHashBlock)(void);

/* TAGGED_OR_NON_OBJC symbol (type/value/semantics UNKNOWN/GUESS) */
extern const void *const NAFutureCallbackStack;

/* C functions (all signatures/semantics UNKNOWN; minimal GUESS stubs) */
void NACancelableCancel(id cancelable);
id NAEmptyResult(void);
BOOL NAEqualObjects(id a, id b);
NSString *NAStringFromBOOL(BOOL value);
NSString *NSStringFromNADiffOperationType(NSUInteger type);
NSDictionary *_NADictionaryOfMetrics(id first, ...);
void _NAPopScopedDescriptor(id descriptor);
void _NAPushScopedDescriptor(id descriptor);

#ifdef __cplusplus
}
#endif

/*
 * Objective-C classes (22 classes; superclasses and LP64 instanceSize values
 * from Rung 4 black-box guest probe). On ILP32 (i386), fragile ObjC 1.0 ABI
 * requires ivars in the interface; i386 instanceSize is UNKNOWN.
 */
#define NAU_CLASS_EXPORT __attribute__((visibility("default")))

#if !defined(__LP64__)
#define NAU_DECL_PAD_CLASS(name, pad_bytes) \
	NAU_CLASS_EXPORT @interface name : NSObject { @private unsigned char _na_pad[pad_bytes]; } @end
#else
#define NAU_DECL_PAD_CLASS(name, pad_bytes) \
	NAU_CLASS_EXPORT @interface name : NSObject @end
#endif

NAU_DECL_PAD_CLASS(NACancelationToken, 16)
NAU_DECL_PAD_CLASS(NADeallocationSentinel, 24)
NAU_DECL_PAD_CLASS(NADecayingTimer, 32)
NAU_DECL_PAD_CLASS(NADelegateDispatcher, 48)
NAU_DECL_PAD_CLASS(NADelegateMethodLogSettings, 32)
NAU_DECL_PAD_CLASS(NADescriptionBuilder, 48)
#if !defined(__LP64__)
NAU_CLASS_EXPORT @interface NAFuture : NSObject {
@private
	BOOL _finished;
	BOOL _cancelled;
	id _resultValue;
	NSError *_resultError;
	NSMutableArray *_completionBlocks;
}
@end
#else
NAU_CLASS_EXPORT @interface NAFuture : NSObject @end
#endif
NAU_DECL_PAD_CLASS(NAGroupDiffOperation, 32)
NAU_DECL_PAD_CLASS(NAGroupedItemDiff, 40)
NAU_DECL_PAD_CLASS(NAIdentity, 8)
NAU_DECL_PAD_CLASS(NAIdentityBuilder, 16)
NAU_DECL_PAD_CLASS(NAItemDiffOperation, 32)
NAU_DECL_PAD_CLASS(NAPair, 16)
NAU_DECL_PAD_CLASS(NAPromise, 8)
NAU_DECL_PAD_CLASS(NAQueue, 16)
NAU_CLASS_EXPORT @interface NAScheduler : NSObject @end
NAU_DECL_PAD_CLASS(NASimpleDiffableItemGroup, 16)
NAU_DECL_PAD_CLASS(NATreeNode, 16)
NAU_CLASS_EXPORT @interface NAMutableTreeNode : NATreeNode @end
NAU_DECL_PAD_CLASS(NAUniqueArrayDiff, 48)
NAU_DECL_PAD_CLASS(NAUniqueArrayDiffOptions, 32)
NAU_DECL_PAD_CLASS(NAValueThrottler, 40)

#undef NAU_DECL_PAD_CLASS
#undef NAU_CLASS_EXPORT

#endif /* _NETAPPSUTILITIES_H_ */
