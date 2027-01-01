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
// Test: tests/src/accounts-extra-constants.m
NSString * const ACAccountDataclassFreeform = @"com.apple.Dataclass.Boards";
NSString * const ACAccountDataclassMail = @"com.apple.Dataclass.Mail";
NSString * const ACAccountDataclassMoments = @"com.apple.Dataclass.Moments";
NSString * const ACAccountDataclassReminders = @"com.apple.Dataclass.Reminders";
NSString * const ACAccountIdentifierKey = @"ACAccountIdentifierKey";
NSString * const ACAccountPropertyAllowsInsecureAuthentication = @"AllowsInsecureAuthentication";
NSString * const ACAccountPropertyAuthenticationScheme = @"AuthenticationScheme";
NSString * const ACAccountPropertyDisableDynamicConfiguration = @"DisableDynamicConfiguration";
NSString * const ACAccountPropertyEWSExternalURL = @"EWSExternalURL";
NSString * const ACAccountPropertyEWSInternalURL = @"EWSInternalURL";
NSString * const ACAccountPropertyEmailAliases = @"EmailAliases";
NSString * const ACAccountPropertyEmailAliasesEditingURLString = @"mailAliasEditingURL";
NSString * const ACAccountPropertyHostname = @"Hostname";
NSString * const ACAccountPropertyIdentityEmailAddress = @"IdentityEmailAddress";
NSString * const ACAccountPropertyPortNumber = @"PortNumber";
NSString * const ACAccountPropertySSLEnabled = @"SSLEnabled";
NSString * const ACAccountPropertySSLIsDirect = @"SSLIsDirect";
NSString * const ACAccountPropertySendingAccountIdentifier = @"SendingAccountIdentifier";
NSString * const ACAccountPropertyServerPath = @"ServerPath";
NSString * const ACAccountPropertyUseMailDrop = @"UseMailDrop";
NSString * const ACAccountTypeIdentifierCalDAV = @"com.apple.account.CalDAV";
NSString * const ACAccountTypeIdentifierCardDAV = @"com.apple.account.CardDAV";
NSString * const ACAccountTypeIdentifierCardDAVLegacy = @"com.apple.account.CardDAVLegacy";
NSString * const ACAccountTypeIdentifierFacebookLegacy = @"com.apple.account.facebookLegacy";
NSString * const ACAccountTypeIdentifierKey = @"ACAccountTypeIdentifierKey";
NSString * const ACAccountTypeIdentifierLDAP = @"com.apple.account.LDAP";
NSString * const ACAccountTypeIdentifierLinkedInLegacy = @"com.apple.account.linkedInLegacy";
NSString * const ACAccountTypeIdentifierPOP = @"com.apple.account.POP";
NSString * const ACAccountTypeIdentifierSMTP = @"com.apple.account.SMTP";
NSString * const ACAccountTypeIdentifieriTunesStore = @"com.apple.account.iTunesStore";
NSString * const ACAccountTypeIdentifieriTunesStoreSandbox = @"com.apple.account.iTunesStore.sandbox";
NSString * const ACAuthenticationSchemeAPOP = @"X-APOP";
NSString * const ACAuthenticationSchemeAnyPlainText = @"";
NSString * const ACDAccountStoreDidChangeNotification = @"ACDAccountStoreDidChangeNotification";
NSString * const ACEmailAliasKeyDisplayName = @"DisplayName";
NSString * const ACEmailAliasKeyEmailAddress = @"EmailAddress";
NSString * const ACEmailAliasKeyEmailAddresses = @"EmailAddresses";
NSString * const ACEmailAliasKeyIsDefault = @"IsDefault";
NSString * const ACEmailAliasKeyIsEnabled = @"IsEnabled";
NSString * const ACEmailAliasKeyIsPrimary = @"IsPrimary";
NSString * const ACFindMyFriendsAppTokenKey = @"find-my-friends-app-token";
NSString * const ACFindMyiPhoneAppTokenKey = @"find-my-iphone-app-token";
NSString * const kACRenewCredentialsShouldAvoidUIKey = @"ShouldAvoidUI";
NSString * const kACRenewCredentialsShouldForceKey = @"ShouldForce";
NSString * const kACVerifyCredentialsShouldSaveKey = @"ACShouldSave";
NSString * const kAccountAuthenticationTypeParent = @"parent";
NSString * const kAccountDataclassCalendars = @"com.apple.Dataclass.Calendars";
NSString * const kAccountDataclassCloudPhotos = @"com.apple.Dataclass.CloudPhotos";
NSString * const kAccountDataclassContacts = @"com.apple.Dataclass.Contacts";
NSString * const kAccountDataclassContactsSearch = @"com.apple.Dataclass.ContactsSearch";
NSString * const kAccountDataclassMail = @"com.apple.Dataclass.Mail";
NSString * const kAccountDataclassSharedStreams = @"com.apple.Dataclass.SharedStreams";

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
