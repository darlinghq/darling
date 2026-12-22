/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#pragma once

#import <Foundation/NSArray.h>
#import <Foundation/NSObject.h>
#include <stdint.h>
#include <sys/types.h>

@class NSError, NSString;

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

// Class shell only: initialisers, properties, the completion-policy enum and its helpers need probe P10.
@interface RBSAcquisitionCompletionAttribute : RBSAttribute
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
- (void)acquireWithInvalidationHandler:(RBSAssertionInvalidationHandler)handler;
- (void)invalidate;
@end
