/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#pragma once

#import <Foundation/NSArray.h>
#import <Foundation/NSObject.h>
#include <sys/types.h>

@class NSError, NSString;

FOUNDATION_EXPORT NSString *const RBSAssertionErrorDomain;

@interface RBSAttribute : NSObject <NSCopying>
@end

@interface RBSDomainAttribute : RBSAttribute
@property (nonatomic, readonly, copy) NSString *domain;
@property (nonatomic, readonly, copy) NSString *name;
+ (instancetype)attributeWithDomain:(NSString *)domain name:(NSString *)name;
@end

@interface RBSTarget : NSObject <NSCopying>
@property (nonatomic, readonly) pid_t pid;
@property (nonatomic, readonly, copy) NSString *environmentIdentifier;
+ (instancetype)targetWithPid:(pid_t)pid;
+ (instancetype)targetWithPid:(pid_t)pid environmentIdentifier:(NSString *)environment;
+ (instancetype)currentProcess;
@end

@class RBSAssertion;
typedef void (^RBSAssertionInvalidationHandler)(RBSAssertion *, NSError *);

@interface RBSAssertion : NSObject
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
