// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Stubs: the methods of these classes are not known. Each class answers every message that it does not implement with
// nil, NO or 0, and logs it.
#define STUB_CLASS(name) \
	__attribute__((visibility("default"))) \
	@interface name : NSObject \
	@end \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	@end

// The subclass forwards with the methods of its superclass.
#define STUB_SUBCLASS(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
	@end

STUB_CLASS(TUAudioDeviceController)
STUB_CLASS(TUCallCapabilities)
STUB_CLASS(TUCallCenter)
STUB_CLASS(TUCallHistoryController)
STUB_CLASS(TUCallProviderManager)
STUB_CLASS(TUConversationInvitationPreference)
STUB_CLASS(TUConversationMember)
STUB_CLASS(TUDialRequest)
STUB_CLASS(TUFeatureFlags)
STUB_CLASS(TUJoinConversationRequest)
STUB_CLASS(TUMetadataCacheDataProvider)
STUB_CLASS(TUMetadataCache)
STUB_CLASS(TUMetadataDestinationID)
STUB_CLASS(TUOptionalObject)
STUB_CLASS(TUPhoneNumber)
STUB_CLASS(TUPrivacyManager)
STUB_CLASS(TUSubtitleProvider)
STUB_CLASS(TUVideoDeviceController)

STUB_SUBCLASS(TUCallDirectoryMetadataCacheDataProvider, TUMetadataCacheDataProvider)
STUB_SUBCLASS(TUGeoLocationMetadataCacheDataProvider, TUMetadataCacheDataProvider)
STUB_SUBCLASS(TUMapsMetadataCacheDataProvider, TUMetadataCacheDataProvider)
STUB_SUBCLASS(TUSuggestionsMetadataCacheDataProvider, TUMetadataCacheDataProvider)

// TUHandle keeps a type and a value, so that a handle made by a program can be read back; its other messages are
// answered as those of the classes above.
// GUESS: the selectors and the numbers of the types (1 generic, 2 phone number, 3 e-mail address) are those of
// CallKit's public CXHandle, of which it is the counterpart.
__attribute__((visibility("default")))
@interface TUHandle : NSObject <NSCopying> {
	NSString *_value;
	NSInteger _type;
}
- (instancetype)initWithType:(NSInteger)type value:(NSString *)value;
- (NSString *)value;
- (NSInteger)type;
@end

@implementation TUHandle

- (instancetype)initWithType:(NSInteger)type value:(NSString *)value
{
	if ((self = [super init])) {
		_type = type;
		_value = [value copy];
	}
	return self;
}

- (void)dealloc
{
	[_value release];
	[super dealloc];
}

- (NSString *)value
{
	return _value;
}

- (NSInteger)type
{
	return _type;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)other
{
	if (self == other)
		return YES;
	if (![other isKindOfClass:[TUHandle class]])
		return NO;
	TUHandle *handle = other;
	return _type == handle->_type && (_value == handle->_value || [_value isEqualToString:handle->_value]);
}

- (NSUInteger)hash
{
	return _value ? _value.hash : [super hash];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

- (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector
{
	return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector);
}

+ (void)forwardInvocation:(NSInvocation *)invocation
{
	DarlingStubForwardInvocation(self, invocation);
}

@end
