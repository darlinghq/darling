/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <BackgroundTasks/BackgroundTasks.h>

// There is no system scheduler that would launch the app to run a background task, so a request is never accepted:
// submitting one fails with BGTaskSchedulerErrorCodeUnavailable, the documented answer when the app cannot schedule
// background work, and nothing is ever pending. Registering a launch handler succeeds; it is simply never called.

NSErrorDomain const BGTaskSchedulerErrorDomain = @"BGTaskSchedulerErrorDomain";

@interface BGTaskRequest ()
- (instancetype)initWithIdentifier:(NSString *)identifier;
@end

@interface BGTaskScheduler ()
- (instancetype)initPrivate;
@end

@implementation BGTaskRequest

- (instancetype)initWithIdentifier:(NSString *)identifier
{
	if (!(self = [super init]))
		return nil;
	_identifier = [identifier copy];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	BGTaskRequest *copy = [[[self class] allocWithZone: zone] initWithIdentifier: _identifier];
	copy.earliestBeginDate = _earliestBeginDate;
	return copy;
}

- (NSString *)description
{
	return [NSString stringWithFormat: @"<%@: %p identifier: %@ earliestBeginDate: %@>", [self class], self,
		_identifier, _earliestBeginDate];
}

@end

@implementation BGAppRefreshTaskRequest

- (instancetype)initWithIdentifier:(NSString *)identifier
{
	return [super initWithIdentifier: identifier];
}

@end

@implementation BGProcessingTaskRequest

- (instancetype)initWithIdentifier:(NSString *)identifier
{
	return [super initWithIdentifier: identifier];
}

- (id)copyWithZone:(NSZone *)zone
{
	BGProcessingTaskRequest *copy = [super copyWithZone: zone];
	copy.requiresNetworkConnectivity = _requiresNetworkConnectivity;
	copy.requiresExternalPower = _requiresExternalPower;
	return copy;
}

@end

@implementation BGHealthResearchTaskRequest
@end

@implementation BGTask

- (void)setTaskCompletedWithSuccess:(BOOL)success
{
}

@end

@implementation BGProcessingTask
@end

@implementation BGAppRefreshTask
@end

@implementation BGHealthResearchTask
@end

@implementation BGTaskScheduler {
	NSMutableDictionary<NSString *, id> *_handlers;
}

+ (BGTaskScheduler *)sharedScheduler
{
	static BGTaskScheduler *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		shared = [[BGTaskScheduler alloc] initPrivate];
	});
	return shared;
}

- (instancetype)initPrivate
{
	if (!(self = [super init]))
		return nil;
	_handlers = [NSMutableDictionary new];
	return self;
}

- (BOOL)registerForTaskWithIdentifier:(NSString *)identifier usingQueue:(dispatch_queue_t)queue launchHandler:(void (^)(__kindof BGTask *))launchHandler
{
	@synchronized (self) {
		_handlers[identifier] = [launchHandler copy];
	}
	return YES;
}

- (BOOL)submitTaskRequest:(BGTaskRequest *)taskRequest error:(NSError **)error
{
	if (error)
		*error = [NSError errorWithDomain: BGTaskSchedulerErrorDomain code: BGTaskSchedulerErrorCodeUnavailable userInfo: nil];
	return NO;
}

- (void)cancelTaskRequestWithIdentifier:(NSString *)identifier
{
}

- (void)cancelAllTaskRequests
{
}

- (void)getPendingTaskRequestsWithCompletionHandler:(void (^)(NSArray<BGTaskRequest *> *))completionHandler
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		completionHandler(@[]);
	});
}

@end
