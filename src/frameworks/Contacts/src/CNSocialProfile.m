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

#import <Contacts/CNSocialProfile.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/contacts_key_constants.m
NSString * const CNSocialProfileServiceFacebook = @"Facebook";
NSString * const CNSocialProfileServiceFlickr = @"Flickr";
NSString * const CNSocialProfileServiceGameCenter = @"Game Center";
NSString * const CNSocialProfileServiceKey = @"service";
NSString * const CNSocialProfileServiceLinkedIn = @"LinkedIn";
NSString * const CNSocialProfileServiceMySpace = @"MySpace";
NSString * const CNSocialProfileServiceSinaWeibo = @"SinaWeibo";
NSString * const CNSocialProfileServiceTencentWeibo = @"TencentWeibo";
NSString * const CNSocialProfileServiceTwitter = @"Twitter";
NSString * const CNSocialProfileServiceYelp = @"Yelp";
NSString * const CNSocialProfileURLStringKey = @"urlString";
NSString * const CNSocialProfileUserIdentifierKey = @"userIdentifier";
NSString * const CNSocialProfileUsernameKey = @"username";

// 64-bit only, like CNLabeledValue: the instance variables are declared in the @implementation. The 32-bit slice keeps the
// forwarding stub.
#if __LP64__

static BOOL sameString(NSString *a, NSString *b)
{
	return a == b || [a isEqualToString:b];
}

@implementation CNSocialProfile {
	NSString *_urlString;
	NSString *_username;
	NSString *_userIdentifier;
	NSString *_service;
}

@synthesize urlString = _urlString;
@synthesize username = _username;
@synthesize userIdentifier = _userIdentifier;
@synthesize service = _service;

- (instancetype)initWithUrlString:(NSString *)urlString username:(NSString *)username userIdentifier:(NSString *)userIdentifier service:(NSString *)service
{
	if ((self = [super init]))
	{
		_urlString = [urlString copy];
		_username = [username copy];
		_userIdentifier = [userIdentifier copy];
		_service = [service copy];
	}
	return self;
}

- (instancetype)init
{
	return [self initWithUrlString:nil username:nil userIdentifier:nil service:nil];
}

- (void)dealloc
{
	[_urlString release];
	[_username release];
	[_userIdentifier release];
	[_service release];
	[super dealloc];
}

// The English names of macOS 26.7.3; other strings come back as they are (observed).
+ (NSString *)localizedStringForKey:(NSString *)key
{
	NSDictionary *names = @{CNSocialProfileURLStringKey: @"URL", CNSocialProfileUsernameKey: @"User name", CNSocialProfileUserIdentifierKey: @"Identifier", CNSocialProfileServiceKey: @"Service"};
	return [names objectForKey:key] ?: key;
}

+ (NSString *)localizedStringForService:(NSString *)service
{
	NSDictionary *names = @{CNSocialProfileServiceMySpace: @"Myspace", CNSocialProfileServiceSinaWeibo: @"Sina Weibo", CNSocialProfileServiceTencentWeibo: @"Tencent Weibo"};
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
	if (![object isKindOfClass:[CNSocialProfile class]])
		return NO;
	CNSocialProfile *other = object;
	return sameString(_urlString, other->_urlString)
		&& sameString(_username, other->_username)
		&& sameString(_userIdentifier, other->_userIdentifier)
		&& sameString(_service, other->_service);
}

- (NSUInteger)hash
{
	return [_username hash];
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p: urlString=%@, username=%@, userIdentifier=%@, service=%@>", [self class], self, _urlString, _username, _userIdentifier, _service];
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_urlString forKey:@"_urlString"];
	[coder encodeObject:_username forKey:@"_username"];
	[coder encodeObject:_userIdentifier forKey:@"_userIdentifier"];
	[coder encodeObject:_service forKey:@"_service"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *urlString = [coder decodeObjectOfClass:[NSString class] forKey:@"_urlString"];
	NSString *username = [coder decodeObjectOfClass:[NSString class] forKey:@"_username"];
	NSString *userIdentifier = [coder decodeObjectOfClass:[NSString class] forKey:@"_userIdentifier"];
	NSString *service = [coder decodeObjectOfClass:[NSString class] forKey:@"_service"];
	// The decoder does not check the class of every plain value.
	if ((urlString != nil && ![urlString isKindOfClass:[NSString class]])
		|| (username != nil && ![username isKindOfClass:[NSString class]])
		|| (userIdentifier != nil && ![userIdentifier isKindOfClass:[NSString class]])
		|| (service != nil && ![service isKindOfClass:[NSString class]]))
	{
		[self release];
		return nil;
	}
	return [self initWithUrlString:urlString username:username userIdentifier:userIdentifier service:service];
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

@implementation CNSocialProfile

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
