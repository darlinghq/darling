/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#import <RunningBoardServices/RunningBoardServices.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSError.h>
#import <Foundation/NSException.h>
#import <Foundation/NSString.h>
#import <Foundation/NSValue.h>
#include <dispatch/dispatch.h>
#include <libproc.h>
#include <sys/proc_info.h>
#include <unistd.h>
#include <vproc_priv.h>

NSString *const RBSAssertionErrorDomain = @"RBSAssertionErrorDomain";

@implementation RBSAttribute
- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}
@end

@implementation RBSDomainAttribute
@synthesize domain = _domain;
@synthesize name = _name;

+ (instancetype)attributeWithDomain:(NSString *)domain name:(NSString *)name
{
	RBSDomainAttribute *attribute = [[[self alloc] init] autorelease];
	attribute->_domain = [domain copy];
	attribute->_name = [name copy];
	return attribute;
}

- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass:[RBSDomainAttribute class]])
		return NO;
	RBSDomainAttribute *attribute = object;
	return (_domain == attribute.domain || [_domain isEqualToString:attribute.domain]) &&
	       (_name == attribute.name || [_name isEqualToString:attribute.name]);
}

- (NSUInteger)hash
{
	return _domain.hash ^ _name.hash;
}

- (void)dealloc
{
	[_domain release];
	[_name release];
	[super dealloc];
}
@end

static uint64_t processIdentity(pid_t pid)
{
	struct proc_uniqidentifierinfo info;
	return proc_pidinfo(pid, PROC_PIDUNIQIDENTIFIERINFO, 0, &info, sizeof(info)) == sizeof(info)
		? info.p_uniqueid : 0;
}

@interface RBSTarget ()
- (BOOL)identifiesLiveProcess;
@end

@implementation RBSTarget
@synthesize pid = _pid;
@synthesize environmentIdentifier = _environmentIdentifier;

+ (instancetype)targetWithPid:(pid_t)pid environmentIdentifier:(NSString *)environment
{
	if (pid <= 0)
		[NSException raise:NSInternalInconsistencyException format:@"must specify a valid pid"];

	RBSTarget *target = [[[self alloc] init] autorelease];
	target->_pid = pid;
	target->_identity = processIdentity(pid);
	target->_environmentIdentifier = [environment copy];
	return target;
}

+ (instancetype)targetWithPid:(pid_t)pid
{
	return [self targetWithPid:pid environmentIdentifier:nil];
}

+ (instancetype)currentProcess
{
	return [self targetWithPid:getpid()];
}

- (BOOL)identifiesLiveProcess
{
	return _identity != 0 && _identity == processIdentity(_pid);
}

- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass:[RBSTarget class]])
		return NO;
	RBSTarget *target = object;
	return _pid == target->_pid && _identity == target->_identity &&
	       (_environmentIdentifier == target->_environmentIdentifier ||
	        [_environmentIdentifier isEqualToString:target->_environmentIdentifier]);
}

- (NSUInteger)hash
{
	return (NSUInteger)_pid ^ (NSUInteger)_identity ^ _environmentIdentifier.hash;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (void)dealloc
{
	[_environmentIdentifier release];
	[super dealloc];
}
@end

typedef NS_ENUM(NSInteger, RBSAssertionFailure) {
	RBSAssertionInvalidated = 1,
	RBSAssertionUnavailable = 2,
	RBSAssertionTargetExited = 3,
};

static NSError *assertionFailure(RBSAssertionFailure code, NSString *reason)
{
	return [NSError errorWithDomain:RBSAssertionErrorDomain code:code
	                      userInfo:@{NSLocalizedFailureReasonErrorKey: reason}];
}

@implementation RBSAssertion
@synthesize explanation = _explanation;
@synthesize target = _target;
@synthesize attributes = _attributes;

- (instancetype)initWithExplanation:(NSString *)explanation target:(RBSTarget *)target
                         attributes:(NSArray<RBSAttribute *> *)attributes
{
	if ((self = [super init])) {
		_explanation = [explanation copy];
		_target = [target retain];
		_attributes = [attributes copy];
	}
	return self;
}

- (BOOL)isValid
{
	@synchronized (self) {
		return _transaction != NULL;
	}
}

- (BOOL)acquireWithError:(NSError **)error
{
	@synchronized (self) {
		if (_invalidated) {
			if (error)
				*error = assertionFailure(RBSAssertionInvalidated, @"The assertion has been invalidated.");
			return NO;
		}
		if (_transaction != NULL)
			return YES;
		if (![_target identifiesLiveProcess]) {
			if (error)
				*error = assertionFailure(RBSAssertionTargetExited, @"The target is not running.");
			return NO;
		}

		// WebKit uses this common attribute for work in its own process.
		// An idle-exit transaction can only represent a local, unqualified
		// request. Other domains and targets require a policy service.
		RBSDomainAttribute *local = [RBSDomainAttribute attributeWithDomain:@"com.apple.common"
		                                                              name:@"FinishTaskInterruptable"];
		if (_target.pid == getpid() && _target.environmentIdentifier == nil &&
		    _attributes.count == 1 && [local isEqual:_attributes.firstObject]) {
			uint32_t flags = 0;
			if (proc_get_dirty(getpid(), &flags) == 0 && (flags & PROC_DIRTY_TRACKED)) {
				_vproc_transactions_enable();
				vproc_transaction_t transaction = vproc_transaction_begin(NULL);
				if (proc_get_dirty(getpid(), &flags) == 0 && (flags & PROC_DIRTY_IS_DIRTY)) {
					_transaction = transaction;
					return YES;
				}
				vproc_transaction_end(NULL, transaction);
			}
		}

		if (error)
			*error = assertionFailure(RBSAssertionUnavailable, @"The requested assertion policy is unavailable.");
		return NO;
	}
}

- (void)acquireWithInvalidationHandler:(RBSAssertionInvalidationHandler)handler
{
	dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		NSError *error = nil;
		if (![self acquireWithError:&error] && handler)
			handler(self, error);
	});
}

// Ownership of observers, and when the observing callbacks fire, are not
// declared by the interface; observers are held unretained and never called
// until probe data (P25, P26) fixes the contract.
- (void)addObserver:(id<RBSAssertionObserving>)observer
{
	@synchronized (self) {
		if (_observers == nil)
			_observers = [[NSMutableArray alloc] init];
		[_observers addObject:[NSValue valueWithNonretainedObject:observer]];
	}
}

- (void)removeObserver:(id<RBSAssertionObserving>)observer
{
	@synchronized (self) {
		[_observers removeObject:[NSValue valueWithNonretainedObject:observer]];
	}
}

- (void)invalidate
{
	@synchronized (self) {
		_invalidated = YES;
		if (_transaction != NULL) {
			vproc_transaction_end(NULL, _transaction);
			_transaction = NULL;
		}
	}
}

- (void)dealloc
{
	if (_transaction != NULL)
		vproc_transaction_end(NULL, _transaction);
	[_explanation release];
	[_target release];
	[_attributes release];
	[_observers release];
	[super dealloc];
}
@end
