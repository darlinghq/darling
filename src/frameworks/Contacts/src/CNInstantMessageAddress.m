/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <Contacts/CNInstantMessageAddress.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNInstantMessageAddressServiceKey = @"service";
NSString * const CNInstantMessageAddressUsernameKey = @"username";
NSString * const CNInstantMessageServiceAIM = @"AIM";
NSString * const CNInstantMessageServiceFacebook = @"Facebook";
NSString * const CNInstantMessageServiceGaduGadu = @"GaduGadu";
NSString * const CNInstantMessageServiceGoogleTalk = @"GoogleTalk";
NSString * const CNInstantMessageServiceICQ = @"ICQ";
NSString * const CNInstantMessageServiceJabber = @"Jabber";
NSString * const CNInstantMessageServiceMSN = @"MSN";
NSString * const CNInstantMessageServiceQQ = @"QQ";
NSString * const CNInstantMessageServiceSkype = @"Skype";
NSString * const CNInstantMessageServiceYahoo = @"Yahoo";

// 64-bit only, like CNLabeledValue: the instance variables are declared in the @implementation. The 32-bit slice keeps the
// forwarding stub.
#if __LP64__

static BOOL sameString(NSString *a, NSString *b)
{
	return a == b || [a isEqualToString:b];
}

@implementation CNInstantMessageAddress {
	NSString *_username;
	NSString *_service;
}

@synthesize username = _username;
@synthesize service = _service;

// QUIRK: a missing part is an empty string. Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test:
// tests/src/contacts_contact.m
- (instancetype)initWithUsername:(NSString *)username service:(NSString *)service
{
	if ((self = [super init]))
	{
		_username = [(username ?: @"") copy];
		_service = [(service ?: @"") copy];
	}
	return self;
}

- (instancetype)init
{
	return [self initWithUsername:@"" service:@""];
}

- (void)dealloc
{
	[_username release];
	[_service release];
	[super dealloc];
}

// The English names of macOS 26.7.3; other strings come back as they are (observed).
+ (NSString *)localizedStringForKey:(NSString *)key
{
	NSDictionary *names = @{CNInstantMessageAddressUsernameKey: @"Address", CNInstantMessageAddressServiceKey: @"Service"};
	return [names objectForKey:key] ?: key;
}

+ (NSString *)localizedStringForService:(NSString *)service
{
	NSDictionary *names = @{CNInstantMessageServiceGaduGadu: @"Gadu-Gadu", CNInstantMessageServiceGoogleTalk: @"Google Talk"};
	return [names objectForKey:service] ?: service;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	if (object == self)
		return YES;
	if (![object isKindOfClass:[CNInstantMessageAddress class]])
		return NO;
	CNInstantMessageAddress *other = object;
	return sameString(_username, other->_username)
		&& sameString(_service, other->_service);
}

- (NSUInteger)hash
{
	return [_username hash];
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p: username=%@, service=%@>", [self class], self, _username, _service];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_username forKey:@"_username"];
	[coder encodeObject:_service forKey:@"_service"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *username = [coder decodeObjectOfClass:[NSString class] forKey:@"_username"];
	NSString *service = [coder decodeObjectOfClass:[NSString class] forKey:@"_service"];
	// The decoder does not check the class of every plain value.
	if ((username != nil && ![username isKindOfClass:[NSString class]])
		|| (service != nil && ![service isKindOfClass:[NSString class]]))
	{
		[self release];
		return nil;
	}
	return [self initWithUsername:username service:service];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNInstantMessageAddress

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
