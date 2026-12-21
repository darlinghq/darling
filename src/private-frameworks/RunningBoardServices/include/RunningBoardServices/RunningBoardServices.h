/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#pragma once

#import <Foundation/NSArray.h>
#import <Foundation/NSObject.h>
#include <stdint.h>
#include <sys/types.h>

@class NSError, NSString;

// Only the WebKit-declared nullable parameters are annotated; the rest predates them.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnullability-completeness"

FOUNDATION_EXPORT NSString *const RBSAssertionErrorDomain;

@interface RBSAttribute : NSObject <NSCopying>
@end

@interface RBSDomainAttribute : RBSAttribute {
@private
	NSString *_domain;
	NSString *_name;
}
@property (nonatomic, readonly, copy) NSString *domain;
@property (nonatomic, readonly, copy) NSString *name;
+ (instancetype)attributeWithDomain:(NSString *)domain name:(NSString *)name;
@end

@interface RBSGrant : RBSAttribute
@end

@interface RBSHereditaryGrant : RBSGrant {
@private
	NSString *_endowmentNamespace;
	NSString *_sourceEnvironment;
	NSArray<RBSAttribute *> *_attributes;
}
+ (instancetype)grantWithNamespace:(NSString *)endowmentNamespace
                 sourceEnvironment:(NSString *)sourceEnvironment
                        attributes:(nullable NSArray<RBSAttribute *> *)attributes;
@end

@interface RBSTarget : NSObject <NSCopying> {
@private
	pid_t _pid;
	uint64_t _identity;
	NSString *_environmentIdentifier;
}
@property (nonatomic, readonly) pid_t pid;
@property (nonatomic, readonly, copy) NSString *environmentIdentifier;
+ (instancetype)targetWithPid:(pid_t)pid;
+ (instancetype)targetWithPid:(pid_t)pid environmentIdentifier:(NSString *)environment;
+ (instancetype)currentProcess;
@end

@class RBSAssertion;
typedef void (^RBSAssertionInvalidationHandler)(RBSAssertion *, NSError *);

@protocol RBSAssertionObserving <NSObject>
- (void)assertionWillInvalidate:(RBSAssertion *)assertion;
- (void)assertion:(RBSAssertion *)assertion didInvalidateWithError:(NSError *)error;
@end

@interface RBSAssertion : NSObject {
@private
	NSString *_explanation;
	RBSTarget *_target;
	NSArray<RBSAttribute *> *_attributes;
	struct vproc_transaction_s *_transaction;
	BOOL _invalidated;
}
@property (nonatomic, readonly, copy) NSString *explanation;
@property (nonatomic, readonly, retain) RBSTarget *target;
@property (nonatomic, readonly, copy) NSArray<RBSAttribute *> *attributes;
@property (nonatomic, readonly, getter=isValid) BOOL valid;
- (instancetype)initWithExplanation:(NSString *)explanation target:(RBSTarget *)target
                         attributes:(NSArray<RBSAttribute *> *)attributes;
- (BOOL)acquireWithError:(NSError **)error;
- (void)acquireWithInvalidationHandler:(nullable RBSAssertionInvalidationHandler)handler;
- (void)addObserver:(id<RBSAssertionObserving>)observer;
- (void)removeObserver:(id<RBSAssertionObserving>)observer;
- (void)invalidate;
@end

#pragma clang diagnostic pop
