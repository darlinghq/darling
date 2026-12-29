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

#import <CallKit/CallKit.h>

// There is no system call service that would show call UI and route actions between the app and its provider. So the
// model classes work, a provider is never told that an incoming call was accepted (the report fails), transactions
// requested through a call controller fail, and the call observer sees no calls. Completion handlers run on the queue
// the provider's delegate or the controller was given, else on the main queue.

NSErrorDomain const CXErrorDomain = @"com.apple.CallKit.error";
NSErrorDomain const CXErrorDomainIncomingCall = @"com.apple.CallKit.error.incomingcall";
NSErrorDomain const CXErrorDomainRequestTransaction = @"com.apple.CallKit.error.requesttransaction";

@implementation CXHandle

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithType:(CXHandleType)type value:(NSString *)value
{
	if (!(self = [super init]))
		return nil;
	_type = type;
	_value = [value copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithType: [coder decodeIntegerForKey: @"type"]
		value: [coder decodeObjectOfClass: [NSString class] forKey: @"value"] ?: @""];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger: _type forKey: @"type"];
	[coder encodeObject: _value forKey: @"value"];
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

- (BOOL)isEqualToHandle:(CXHandle *)handle
{
	return handle != nil && handle.type == _type && [handle.value isEqualToString: _value];
}

- (BOOL)isEqual:(id)object
{
	return [object isKindOfClass: [CXHandle class]] && [self isEqualToHandle: object];
}

- (NSUInteger)hash
{
	return [_value hash] ^ (NSUInteger) _type;
}

@end

@implementation CXCallUpdate

- (id)copyWithZone:(NSZone *)zone
{
	CXCallUpdate *copy = [[CXCallUpdate allocWithZone: zone] init];
	copy.remoteHandle = _remoteHandle;
	copy.localizedCallerName = _localizedCallerName;
	copy.supportsHolding = _supportsHolding;
	copy.supportsGrouping = _supportsGrouping;
	copy.supportsUngrouping = _supportsUngrouping;
	copy.supportsDTMF = _supportsDTMF;
	copy.hasVideo = _hasVideo;
	return copy;
}

@end

@implementation CXAction

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_UUID = [NSUUID UUID];
	_timeoutDate = [NSDate distantFuture];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [self init]))
		return nil;
	NSUUID *uuid = [coder decodeObjectOfClass: [NSUUID class] forKey: @"UUID"];
	if (uuid)
		_UUID = uuid;
	_complete = [coder decodeBoolForKey: @"complete"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject: _UUID forKey: @"UUID"];
	[coder encodeBool: _complete forKey: @"complete"];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [NSKeyedUnarchiver unarchivedObjectOfClass: [self class]
		fromData: [NSKeyedArchiver archivedDataWithRootObject: self requiringSecureCoding: YES error: NULL] error: NULL];
}

- (void)fulfill
{
	_complete = YES;
}

- (void)fail
{
	_complete = YES;
}

@end

@implementation CXCallAction

- (instancetype)initWithCallUUID:(NSUUID *)callUUID
{
	if (!(self = [super init]))
		return nil;
	_callUUID = [callUUID copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder: coder]))
		return nil;
	_callUUID = [coder decodeObjectOfClass: [NSUUID class] forKey: @"callUUID"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder: coder];
	[coder encodeObject: _callUUID forKey: @"callUUID"];
}

@end

@implementation CXStartCallAction

- (instancetype)initWithCallUUID:(NSUUID *)callUUID handle:(CXHandle *)handle
{
	if (!(self = [super initWithCallUUID: callUUID]))
		return nil;
	_handle = [handle copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder: coder]))
		return nil;
	_handle = [coder decodeObjectOfClass: [CXHandle class] forKey: @"handle"];
	_contactIdentifier = [coder decodeObjectOfClass: [NSString class] forKey: @"contactIdentifier"];
	_video = [coder decodeBoolForKey: @"video"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder: coder];
	[coder encodeObject: _handle forKey: @"handle"];
	[coder encodeObject: _contactIdentifier forKey: @"contactIdentifier"];
	[coder encodeBool: _video forKey: @"video"];
}

- (void)fulfillWithDateStarted:(NSDate *)dateStarted
{
	[self fulfill];
}

@end

@implementation CXAnswerCallAction

- (void)fulfillWithDateConnected:(NSDate *)dateConnected
{
	[self fulfill];
}

@end

@implementation CXEndCallAction

- (void)fulfillWithDateEnded:(NSDate *)dateEnded
{
	[self fulfill];
}

@end

@implementation CXSetHeldCallAction

- (instancetype)initWithCallUUID:(NSUUID *)callUUID onHold:(BOOL)onHold
{
	if (!(self = [super initWithCallUUID: callUUID]))
		return nil;
	_onHold = onHold;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder: coder]))
		return nil;
	_onHold = [coder decodeBoolForKey: @"onHold"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder: coder];
	[coder encodeBool: _onHold forKey: @"onHold"];
}

@end

@implementation CXSetMutedCallAction

- (instancetype)initWithCallUUID:(NSUUID *)callUUID muted:(BOOL)muted
{
	if (!(self = [super initWithCallUUID: callUUID]))
		return nil;
	_muted = muted;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super initWithCoder: coder]))
		return nil;
	_muted = [coder decodeBoolForKey: @"muted"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder: coder];
	[coder encodeBool: _muted forKey: @"muted"];
}

@end

@implementation CXTransaction {
	NSMutableArray<CXAction *> *_actionList;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)init
{
	return [self initWithActions: @[]];
}

- (instancetype)initWithActions:(NSArray<CXAction *> *)actions
{
	if (!(self = [super init]))
		return nil;
	_UUID = [NSUUID UUID];
	_actionList = [actions mutableCopy];
	return self;
}

- (instancetype)initWithAction:(CXAction *)action
{
	return [self initWithActions: @[action]];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *classes = [NSSet setWithObjects: [NSArray class], [CXAction class], [CXStartCallAction class],
		[CXAnswerCallAction class], [CXEndCallAction class], [CXSetHeldCallAction class], [CXSetMutedCallAction class], nil];
	if (!(self = [self initWithActions: [coder decodeObjectOfClasses: classes forKey: @"actions"] ?: @[]]))
		return nil;
	NSUUID *uuid = [coder decodeObjectOfClass: [NSUUID class] forKey: @"UUID"];
	if (uuid)
		_UUID = uuid;
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject: _UUID forKey: @"UUID"];
	[coder encodeObject: _actionList forKey: @"actions"];
}

- (id)copyWithZone:(NSZone *)zone
{
	CXTransaction *copy = [[CXTransaction allocWithZone: zone] initWithActions: _actionList];
	copy->_UUID = _UUID;
	return copy;
}

- (NSArray<CXAction *> *)actions
{
	return [_actionList copy];
}

- (BOOL)isComplete
{
	for (CXAction *action in _actionList) {
		if (!action.complete)
			return NO;
	}
	return YES;
}

- (void)addAction:(CXAction *)action
{
	[_actionList addObject: action];
}

@end

@implementation CXCall

- (BOOL)isEqualToCall:(CXCall *)call
{
	return [call.UUID isEqual: _UUID];
}

@end

@implementation CXCallObserver

- (NSArray<CXCall *> *)calls
{
	return @[];
}

- (void)setDelegate:(id<CXCallObserverDelegate>)delegate queue:(dispatch_queue_t)queue
{
}

@end

@implementation CXProviderConfiguration

- (instancetype)init
{
	return [self initWithLocalizedName: [[NSBundle mainBundle] objectForInfoDictionaryKey: @"CFBundleName"] ?: @""];
}

- (instancetype)initWithLocalizedName:(NSString *)localizedName
{
	if (!(self = [super init]))
		return nil;
	_localizedName = [localizedName copy];
	_maximumCallGroups = 2;
	_maximumCallsPerCallGroup = 5;
	_includesCallsInRecents = YES;
	_supportedHandleTypes = [NSSet set];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	CXProviderConfiguration *copy = [[CXProviderConfiguration allocWithZone: zone] initWithLocalizedName: _localizedName];
	copy.ringtoneSound = _ringtoneSound;
	copy.iconTemplateImageData = _iconTemplateImageData;
	copy.maximumCallGroups = _maximumCallGroups;
	copy.maximumCallsPerCallGroup = _maximumCallsPerCallGroup;
	copy.includesCallsInRecents = _includesCallsInRecents;
	copy.supportsVideo = _supportsVideo;
	copy.supportedHandleTypes = _supportedHandleTypes;
	return copy;
}

@end

@implementation CXProvider {
	__weak id<CXProviderDelegate> _delegate;
	dispatch_queue_t _queue;
}

- (instancetype)initWithConfiguration:(CXProviderConfiguration *)configuration
{
	if (!(self = [super init]))
		return nil;
	_configuration = [configuration copy];
	_queue = dispatch_get_main_queue();
	return self;
}

- (NSArray<CXTransaction *> *)pendingTransactions
{
	return @[];
}

- (void)setDelegate:(id<CXProviderDelegate>)delegate queue:(dispatch_queue_t)queue
{
	@synchronized (self) {
		_delegate = delegate;
		_queue = queue ?: dispatch_get_main_queue();
	}
}

- (dispatch_queue_t)callbackQueue
{
	@synchronized (self) {
		return _queue;
	}
}

- (void)reportNewIncomingCallWithUUID:(NSUUID *)UUID update:(CXCallUpdate *)update completion:(void (^)(NSError *))completion
{
	dispatch_async([self callbackQueue], ^{
		completion([NSError errorWithDomain: CXErrorDomainIncomingCall code: CXErrorCodeIncomingCallErrorUnknown userInfo: nil]);
	});
}

- (void)reportCallWithUUID:(NSUUID *)UUID updated:(CXCallUpdate *)update
{
}

- (void)reportCallWithUUID:(NSUUID *)UUID endedAtDate:(NSDate *)dateEnded reason:(CXCallEndedReason)endedReason
{
}

- (void)reportOutgoingCallWithUUID:(NSUUID *)UUID startedConnectingAtDate:(NSDate *)dateStartedConnecting
{
}

- (void)reportOutgoingCallWithUUID:(NSUUID *)UUID connectedAtDate:(NSDate *)dateConnected
{
}

- (void)invalidate
{
	@synchronized (self) {
		_delegate = nil;
	}
}

@end

@implementation CXCallController {
	dispatch_queue_t _queue;
}

- (instancetype)init
{
	return [self initWithQueue: dispatch_get_main_queue()];
}

- (instancetype)initWithQueue:(dispatch_queue_t)queue
{
	if (!(self = [super init]))
		return nil;
	_queue = queue;
	_callObserver = [CXCallObserver new];
	return self;
}

- (void)requestTransaction:(CXTransaction *)transaction completion:(void (^)(NSError *))completion
{
	NSInteger code = transaction.actions.count == 0 ? CXErrorCodeRequestTransactionErrorEmptyTransaction
		: CXErrorCodeRequestTransactionErrorUnknown;
	dispatch_async(_queue, ^{
		completion([NSError errorWithDomain: CXErrorDomainRequestTransaction code: code userInfo: nil]);
	});
}

- (void)requestTransactionWithActions:(NSArray<CXAction *> *)actions completion:(void (^)(NSError *))completion
{
	[self requestTransaction: [[CXTransaction alloc] initWithActions: actions] completion: completion];
}

- (void)requestTransactionWithAction:(CXAction *)action completion:(void (^)(NSError *))completion
{
	[self requestTransaction: [[CXTransaction alloc] initWithAction: action] completion: completion];
}

@end
