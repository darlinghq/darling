/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#pragma once

// The pre-existing declarations below carry no nullability annotations.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnullability-completeness"

#import <Foundation/NSArray.h>
#import <Foundation/NSDate.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSSet.h>
#include <dispatch/dispatch.h>
#include <mach/message.h>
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

@interface RBSAcquisitionCompletionAttribute : RBSAttribute {
@private
	NSUInteger _policy;
}
@property (nonatomic, readonly) NSUInteger policy; // 0: after validation, 1: after application
+ (instancetype)attributeWithCompletionPolicy:(NSUInteger)policy;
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
#pragma clang diagnostic pop
@end

// Process model. Only what WebKit's RunningBoardServicesSPI.h declares.

NS_ASSUME_NONNULL_BEGIN

@interface RBSProcessIdentifier : NSObject {
@package
	pid_t _pid;
}
+ (RBSProcessIdentifier *)identifierWithPid:(pid_t)pid;
@end

typedef NS_ENUM(uint8_t, RBSTaskState) {
	RBSTaskStateUnknown = 0,
	RBSTaskStateNone = 1,
	RBSTaskStateRunningUnknown = 2,
	RBSTaskStateRunningSuspended = 3,
	RBSTaskStateRunningScheduled = 4,
};

@interface RBSProcessEndowmentInfo : NSObject {
@package
	NSString *_endowmentNamespace;
	NSString *_environment;
}
@property (nonatomic, readonly, copy) NSString *endowmentNamespace;
@property (nonatomic, readonly, copy, nullable) NSString *environment;
@end

@interface RBSProcessState : NSObject {
@package
	RBSTaskState _taskState;
	NSSet<NSString *> *_endowmentNamespaces;
	NSSet<RBSProcessEndowmentInfo *> *_endowmentInfos;
}
@property (nonatomic, readonly, assign) RBSTaskState taskState;
@property (nonatomic, readonly, copy) NSSet<NSString *> *endowmentNamespaces;
@property (nonatomic, readonly, copy, nullable) NSSet<RBSProcessEndowmentInfo *> *endowmentInfos;
@end

@interface RBSProcessLimitations : NSObject {
@package
	NSTimeInterval _runTime;
}
@property (nonatomic, readwrite, assign) NSTimeInterval runTime;
@end

@interface RBSProcessHandle : NSObject {
@package
	pid_t _pid;
	uint64_t _identity;
	audit_token_t _auditToken;
}
+ (RBSProcessHandle *)handleForIdentifier:(RBSProcessIdentifier *)identifier error:(NSError **)outError;
+ (RBSProcessHandle *)currentProcess;
@property (nonatomic, readonly, assign) pid_t pid;
@property (nonatomic, readonly, assign, getter=isManaged) BOOL managed;
@property (nonatomic, readonly, strong) RBSProcessState *currentState;
@property (nonatomic, readonly, strong) RBSProcessLimitations *activeLimitations;
@property (nonatomic, readonly, strong, nullable) RBSProcessHandle *hostProcess;
@property (nonatomic, readonly, assign) audit_token_t auditToken;
@end

@interface RBSProcessStateUpdate : NSObject {
@package
	RBSProcessHandle *_process;
	RBSProcessState *_state;
}
@property (nonatomic, readonly, strong) RBSProcessHandle *process;
@property (nonatomic, readonly, strong, nullable) RBSProcessState *state;
@end

@class RBSProcessMonitor, RBSProcessPredicate, RBSProcessStateDescriptor;
@protocol RBSProcessMonitorConfiguring;

typedef void (^RBSProcessMonitorConfigurator)(id<RBSProcessMonitorConfiguring> config);
typedef void (^RBSProcessUpdateHandler)(RBSProcessMonitor *monitor, RBSProcessHandle *process,
                                        RBSProcessStateUpdate *update);

@protocol RBSProcessMatching <NSObject>
- (RBSProcessPredicate *)processPredicate;
@end

@protocol RBSProcessMonitorConfiguring
- (void)setPredicates:(nullable NSArray<RBSProcessPredicate *> *)predicates;
- (void)setStateDescriptor:(nullable RBSProcessStateDescriptor *)descriptor;
- (void)setUpdateHandler:(nullable RBSProcessUpdateHandler)block;
@end

@interface RBSProcessMonitor : NSObject <NSCopying> {
@package
	NSArray<RBSProcessPredicate *> *_predicates;
	RBSProcessStateDescriptor *_stateDescriptor;
	RBSProcessUpdateHandler _updateHandler;
	NSArray *_sources;
	id _box;
	dispatch_queue_t _queue;
}
+ (instancetype)monitorWithConfiguration:(NS_NOESCAPE RBSProcessMonitorConfigurator)block;
- (void)invalidate;
@end

typedef NS_OPTIONS(NSUInteger, RBSProcessStateValues) {
	RBSProcessStateValueNone = 0,
	RBSProcessStateValueTaskState = (1 << 0),
	RBSProcessStateValueTags = (1 << 1),
	RBSProcessStateValueTerminationResistance = (1 << 2),
	RBSProcessStateValueLegacyAssertions = (1 << 3),
	RBSProcessStateValueModernAssertions = (1 << 4),
	RBSProcessStateValueEndowmentInfos = (1 << 5),
};

@interface RBSProcessPredicate : NSObject <RBSProcessMatching> {
@package
	RBSProcessHandle *_handle;
}
+ (RBSProcessPredicate *)predicateMatchingHandle:(RBSProcessHandle *)process;
@end

@interface RBSProcessStateDescriptor : NSObject <NSCopying> {
@package
	RBSProcessStateValues _values;
	NSArray<NSString *> *_endowmentNamespaces;
}
+ (instancetype)descriptor;
@property (nonatomic, readwrite, assign) RBSProcessStateValues values;
@property (nonatomic, readwrite, copy, nullable) NSArray<NSString *> *endowmentNamespaces;
@end

NS_ASSUME_NONNULL_END

#pragma clang diagnostic pop
