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

#import "DAIXcodeAccount.h"
#import "DAIError.h"

// The preference the developer tools read the account list from, and the key of its default selection (the array of entries).
static NSString *const kAccountListKey = @"DVTDeveloperAccountManagerAppleIDLists";
static NSString *const kProdIdentifiersKey = @"IDE.Identifiers.Prod";

// The members of an account entry that are read.
static NSString *const kEntryIdentifier = @"identifier";
static NSString *const kEntryUserName = @"username";

// The generic-password items. Each entry has an identifier that resolves, via Xcode-Username, to a user name; that user name
// resolves, via the other two services, to the token and the alternate DSID.
static NSString *const kUsernameService = @"Xcode-Username";
static NSString *const kTokenService = @"Xcode-Token";
static NSString *const kAlternateDSIDService = @"Xcode-AlternateDSID";

// The string keys of a keychain item in a write plan.
static NSString *const kItemService = @"service";
static NSString *const kItemAccount = @"account";
static NSString *const kItemData = @"data";

@implementation DAIXcodeWritePlan

- (id)initWithIdentifier:(NSString *)identifier keychainItems:(NSArray *)keychainItems accountList:(NSDictionary *)accountList
{
    self = [super init];
    if (self) {
        _identifier = [identifier copy];
        _keychainItems = [keychainItems copy];
        _accountList = [accountList copy];
    }
    return self;
}

- (void)dealloc
{
    [_identifier release];
    [_keychainItems release];
    [_accountList release];
    [super dealloc];
}

- (NSString *)identifier
{
    return _identifier;
}

- (NSArray *)keychainItems
{
    return _keychainItems;
}

- (NSDictionary *)accountList
{
    return _accountList;
}

@end

static NSDictionary *KeychainItem(NSString *service, NSString *account, NSString *data)
{
    return [NSDictionary dictionaryWithObjectsAndKeys:service, kItemService, account, kItemAccount, data, kItemData, nil];
}

// The query that matches one item by its class, service and account. A search list limits the search to the given keychain.
static NSMutableDictionary *MatchQuery(NSDictionary *item, SecKeychainRef keychain)
{
    NSMutableDictionary *query = [NSMutableDictionary dictionary];

    [query setObject:(id)kSecClassGenericPassword forKey:(id)kSecClass];
    [query setObject:[item objectForKey:kItemService] forKey:(id)kSecAttrService];
    [query setObject:[item objectForKey:kItemAccount] forKey:(id)kSecAttrAccount];
    if (keychain != NULL) {
        [query setObject:[NSArray arrayWithObject:(id)keychain] forKey:(id)kSecMatchSearchList];
    }
    return query;
}

static NSError *KeychainError(OSStatus status, NSString *service)
{
    CFStringRef copied = SecCopyErrorMessageString(status, NULL);
    NSString *message = copied ? [(NSString *)copied autorelease] : nil;

    if (message) {
        return DAIMakeError(DAIErrorGeneral, @"The account could not be stored in the keychain (%@): %@", service, message);
    }
    return DAIMakeError(DAIErrorGeneral, @"The account could not be stored in the keychain (%@): error %d.", service, (int)status);
}

@implementation DAIXcodeAccount

+ (NSString *)defaultSuiteName
{
    return @"com.apple.dt.Xcode";
}

+ (NSString *)freshIdentifier
{
    return [[NSUUID UUID] UUIDString];
}

+ (DAIXcodeWritePlan *)planForUserName:(NSString *)userName
                                 token:(NSString *)token
                         alternateDSID:(NSString *)alternateDSID
                   existingAccountList:(NSDictionary *)existingAccountList
                         newIdentifier:(NSString *)newIdentifier
{
    NSMutableDictionary *accountList = [existingAccountList isKindOfClass:[NSDictionary class]]
        ? [[existingAccountList mutableCopy] autorelease] : [NSMutableDictionary dictionary];
    id existingEntries = [accountList objectForKey:kProdIdentifiersKey];
    NSMutableArray *entries = [existingEntries isKindOfClass:[NSArray class]]
        ? [[existingEntries mutableCopy] autorelease] : [NSMutableArray array];
    NSString *identifier = nil;
    NSUInteger match = NSNotFound;

    // An entry with the same user name keeps its identifier, so the credential is updated in place. Any other entry, and any
    // other key of the account list, is left as it is.
    for (NSUInteger i = 0; i < [entries count]; i++) {
        id entry = [entries objectAtIndex:i];

        if ([entry isKindOfClass:[NSDictionary class]] && [[entry objectForKey:kEntryUserName] isEqual:userName]) {
            id present = [entry objectForKey:kEntryIdentifier];

            match = i;
            if ([present isKindOfClass:[NSString class]] && [present length] != 0) {
                identifier = present;
            }
            break;
        }
    }

    if (identifier == nil) {
        NSDictionary *entry;

        identifier = newIdentifier;
        entry = [NSDictionary dictionaryWithObjectsAndKeys:identifier, kEntryIdentifier, userName, kEntryUserName, nil];
        if (match == NSNotFound) {
            [entries addObject:entry];
        } else {
            // The user name is present but has no usable identifier: give it one rather than add a second entry for it.
            [entries replaceObjectAtIndex:match withObject:entry];
        }
    }
    [accountList setObject:entries forKey:kProdIdentifiersKey];

    NSArray *items = [NSArray arrayWithObjects:
        KeychainItem(kUsernameService, identifier, userName),
        KeychainItem(kTokenService, userName, token),
        KeychainItem(kAlternateDSIDService, userName, alternateDSID), nil];

    return [[[DAIXcodeWritePlan alloc] initWithIdentifier:identifier keychainItems:items accountList:accountList] autorelease];
}

+ (NSDictionary *)accountListInSuite:(NSString *)suite
{
    NSUserDefaults *defaults = [[[NSUserDefaults alloc] initWithSuiteName:suite] autorelease];

    return [defaults dictionaryForKey:kAccountListKey];
}

+ (BOOL)writeAccountList:(NSDictionary *)accountList inSuite:(NSString *)suite error:(NSError **)error
{
    NSUserDefaults *defaults = [[[NSUserDefaults alloc] initWithSuiteName:suite] autorelease];

    [defaults setObject:accountList forKey:kAccountListKey];
    if (![defaults synchronize]) {
        DAIFail(error, DAIMakeError(DAIErrorGeneral,
            @"The developer account list could not be written to the preferences (%@).", suite));
        return NO;
    }
    return YES;
}

+ (BOOL)writeKeychainItems:(NSArray *)keychainItems keychain:(SecKeychainRef)keychain error:(NSError **)error
{
    for (NSDictionary *item in keychainItems) {
        NSData *data = [[item objectForKey:kItemData] dataUsingEncoding:NSUTF8StringEncoding];
        NSMutableDictionary *query = MatchQuery(item, keychain);
        OSStatus status = SecItemCopyMatching((CFDictionaryRef)query, NULL);

        if (status == errSecSuccess) {
            NSDictionary *changes = [NSDictionary dictionaryWithObject:data forKey:(id)kSecValueData];

            status = SecItemUpdate((CFDictionaryRef)query, (CFDictionaryRef)changes);
        } else if (status == errSecItemNotFound) {
            NSMutableDictionary *addition = MatchQuery(item, NULL);

            [addition setObject:data forKey:(id)kSecValueData];
            if (keychain != NULL) {
                [addition setObject:(id)keychain forKey:(id)kSecUseKeychain];
            }
            status = SecItemAdd((CFDictionaryRef)addition, NULL);
        }
        if (status != errSecSuccess) {
            DAIFail(error, KeychainError(status, [item objectForKey:kItemService]));
            return NO;
        }
    }
    return YES;
}

+ (NSString *)storeResult:(NSDictionary *)result
                  inSuite:(NSString *)suite
                 keychain:(SecKeychainRef)keychain
                    error:(NSError **)error
{
    NSString *userName = [result objectForKey:@"user_name"];
    NSString *token = [result objectForKey:@"token"];
    NSString *alternateDSID = [result objectForKey:@"alternate_dsid"];

    if (![userName isKindOfClass:[NSString class]] || ![token isKindOfClass:[NSString class]]
        || ![alternateDSID isKindOfClass:[NSString class]]) {
        return DAIFail(error, DAIMakeError(DAIErrorGeneral, @"The sign-in result is missing a value that the account needs."));
    }

    DAIXcodeWritePlan *plan = [self planForUserName:userName token:token alternateDSID:alternateDSID
        existingAccountList:[self accountListInSuite:suite] newIdentifier:[self freshIdentifier]];

    // The keychain first: an account entry whose credential is missing is dropped with an error, so it is better to have the
    // credential without the entry than the entry without the credential.
    if (![self writeKeychainItems:[plan keychainItems] keychain:keychain error:error]) {
        return nil;
    }
    if (![self writeAccountList:[plan accountList] inSuite:suite error:error]) {
        return nil;
    }
    return [plan identifier];
}

@end
