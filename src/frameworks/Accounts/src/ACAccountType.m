/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <Accounts/ACAccountType.h>
#import <Accounts/Accounts_Private.h>
#import <darling-stub-forwarding.h>

// Values read via dlsym on macOS 26 (arm64e).
// Test: tests/src/accounts_constants.m
NSString * const ACAccountTypeIdentifierAol = @"com.apple.account.aol";
NSString * const ACAccountTypeIdentifierAppleAccount = @"com.apple.account.AppleAccount";
NSString * const ACAccountTypeIdentifierExchange = @"com.apple.account.Exchange";
NSString * const ACAccountTypeIdentifierGmail = @"com.apple.account.Google";
NSString * const ACAccountTypeIdentifierHotmail = @"com.apple.account.Hotmail";
NSString * const ACAccountTypeIdentifierIMAP = @"com.apple.account.IMAP";
NSString * const ACAccountTypeIdentifierIMAPNotes = @"com.apple.account.IMAPNotes";
NSString * const ACAccountTypeIdentifierYahoo = @"com.apple.account.Yahoo";

@implementation ACAccountType

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
