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
