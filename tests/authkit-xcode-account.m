// Copyright (C) 2026 Lubos Dolezel
//
// Storing a developer account where xcodebuild and Xcode find it (src/private-frameworks/AuthKit/tool/DAIXcodeAccount),
// Darling's own code. The decision of what to write (the account-list entry and the three generic-password items) is a pure
// function and is tested directly, with no keychain and no preferences. Two further parts touch the system and are made safe:
//   - the preferences read-modify-write is tested against a throwaway suite of this test's own, never com.apple.dt.Xcode, and
//     the suite is removed afterwards;
//   - the keychain add-or-replace is tested against a throwaway file-based keychain created and deleted by the test, never
//     the login keychain. If the system has no file-based keychains, that part reports SKIP and is not a failure.
//
// To build and run it, with the headers of LibreSSL or any libcrypto (none of its code is used here):
//   T=src/private-frameworks/AuthKit/tool
//   clang -fno-objc-arc -I$T tests/authkit-xcode-account.m $T/DAIXcodeAccount.m $T/DAIError.m
//     -framework Foundation -framework Security -o authkit-xcode-account
//   ./authkit-xcode-account
#import "DAIXcodeAccount.h"
#import <Security/Security.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

static void check(BOOL condition, const char *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

static NSDictionary *entry(NSString *identifier, NSString *userName)
{
    NSMutableDictionary *result = [NSMutableDictionary dictionary];

    if (identifier) {
        [result setObject:identifier forKey:@"identifier"];
    }
    if (userName) {
        [result setObject:userName forKey:@"username"];
    }
    return result;
}

static NSArray *prodEntries(NSDictionary *accountList)
{
    return [accountList objectForKey:@"IDE.Identifiers.Prod"];
}

// Verifies that the three keychain items of a plan are the expected service/account/data triples, in order.
static void checkItems(NSArray *items, NSString *identifier, NSString *userName, NSString *token, NSString *dsid)
{
    check([items count] == 3, "three keychain items");
    if ([items count] != 3) {
        return;
    }

    NSDictionary *username = [items objectAtIndex:0];
    NSDictionary *tok = [items objectAtIndex:1];
    NSDictionary *alt = [items objectAtIndex:2];

    check([[username objectForKey:@"service"] isEqual:@"Xcode-Username"]
        && [[username objectForKey:@"account"] isEqual:identifier] && [[username objectForKey:@"data"] isEqual:userName],
        "Xcode-Username maps the identifier to the user name");
    check([[tok objectForKey:@"service"] isEqual:@"Xcode-Token"]
        && [[tok objectForKey:@"account"] isEqual:userName] && [[tok objectForKey:@"data"] isEqual:token],
        "Xcode-Token maps the user name to the token");
    check([[alt objectForKey:@"service"] isEqual:@"Xcode-AlternateDSID"]
        && [[alt objectForKey:@"account"] isEqual:userName] && [[alt objectForKey:@"data"] isEqual:dsid],
        "Xcode-AlternateDSID maps the user name to the alternate DSID");
}

static void testPlanAppendsToEmptyList(void)
{
    DAIXcodeWritePlan *plan = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK" alternateDSID:@"DSID"
        existingAccountList:nil newIdentifier:@"UUID-NEW"];

    check([[plan identifier] isEqual:@"UUID-NEW"], "a new list uses the fresh identifier");
    check([prodEntries([plan accountList]) count] == 1, "a new list gets one entry");
    check([[prodEntries([plan accountList]) objectAtIndex:0] isEqual:entry(@"UUID-NEW", @"me@example.com")],
        "the new entry has the identifier and the user name");
    checkItems([plan keychainItems], @"UUID-NEW", @"me@example.com", @"TOK", @"DSID");
}

static void testPlanReusesExistingIdentifier(void)
{
    NSDictionary *existing = [NSDictionary dictionaryWithObjectsAndKeys:
        [NSArray arrayWithObject:entry(@"UUID-OLD", @"me@example.com")], @"IDE.Identifiers.Prod",
        @"keep", @"SomeOtherKey", nil];
    DAIXcodeWritePlan *plan = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK2" alternateDSID:@"DSID2"
        existingAccountList:existing newIdentifier:@"UUID-NEW"];

    check([[plan identifier] isEqual:@"UUID-OLD"], "an existing user name keeps its identifier");
    check([prodEntries([plan accountList]) count] == 1, "reusing does not add a second entry");
    check([[[plan accountList] objectForKey:@"SomeOtherKey"] isEqual:@"keep"], "other keys of the account list are preserved");
    checkItems([plan keychainItems], @"UUID-OLD", @"me@example.com", @"TOK2", @"DSID2");

    // The function must not mutate the dictionary it was given.
    check([prodEntries(existing) count] == 1 && [[[prodEntries(existing) objectAtIndex:0] objectForKey:@"identifier"]
        isEqual:@"UUID-OLD"], "the given account list is left unchanged");
}

static void testPlanAppendsNextToOtherUser(void)
{
    NSDictionary *existing = [NSDictionary dictionaryWithObject:
        [NSArray arrayWithObject:entry(@"UUID-OTHER", @"other@example.com")] forKey:@"IDE.Identifiers.Prod"];
    DAIXcodeWritePlan *plan = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK" alternateDSID:@"DSID"
        existingAccountList:existing newIdentifier:@"UUID-NEW"];

    check([[plan identifier] isEqual:@"UUID-NEW"], "a different user name gets a fresh identifier");
    check([prodEntries([plan accountList]) count] == 2, "a different user name is appended");
    check([[prodEntries([plan accountList]) objectAtIndex:0] isEqual:entry(@"UUID-OTHER", @"other@example.com")],
        "the other user's entry is preserved");
    check([[prodEntries([plan accountList]) objectAtIndex:1] isEqual:entry(@"UUID-NEW", @"me@example.com")],
        "the new entry is appended after it");
}

static void testPlanRepairsEntryWithoutIdentifier(void)
{
    NSDictionary *existing = [NSDictionary dictionaryWithObject:
        [NSArray arrayWithObject:entry(nil, @"me@example.com")] forKey:@"IDE.Identifiers.Prod"];
    DAIXcodeWritePlan *plan = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK" alternateDSID:@"DSID"
        existingAccountList:existing newIdentifier:@"UUID-NEW"];

    check([[plan identifier] isEqual:@"UUID-NEW"], "an entry without an identifier gets the fresh one");
    check([prodEntries([plan accountList]) count] == 1, "repairing does not add a second entry for the user name");
    check([[prodEntries([plan accountList]) objectAtIndex:0] isEqual:entry(@"UUID-NEW", @"me@example.com")],
        "the repaired entry has the identifier and the user name");
}

static void testPreferencesRoundTrip(void)
{
    NSString *suite = [NSString stringWithFormat:@"org.darlinghq.darling-appleid.xcode-account-test.%d", (int)getpid()];
    NSError *error = nil;

    // Start from nothing, so the result is this test's own.
    [[NSUserDefaults standardUserDefaults] removePersistentDomainForName:suite];

    check([DAIXcodeAccount accountListInSuite:suite] == nil, "an unused suite has no account list");

    // Seed one account, then sign in again as the same user: the identifier must be reused through the real preferences.
    NSDictionary *seed = [NSDictionary dictionaryWithObject:
        [NSArray arrayWithObject:entry(@"UUID-SEED", @"me@example.com")] forKey:@"IDE.Identifiers.Prod"];

    check([DAIXcodeAccount writeAccountList:seed inSuite:suite error:&error], "the seed account list is written");

    NSDictionary *readBack = [DAIXcodeAccount accountListInSuite:suite];

    check([readBack isEqual:seed], "the account list reads back as written");

    DAIXcodeWritePlan *plan = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK" alternateDSID:@"DSID"
        existingAccountList:readBack newIdentifier:@"UUID-NEW"];

    check([[plan identifier] isEqual:@"UUID-SEED"], "the identifier from the preferences is reused");
    check([DAIXcodeAccount writeAccountList:[plan accountList] inSuite:suite error:&error], "the updated list is written");
    check([prodEntries([DAIXcodeAccount accountListInSuite:suite]) count] == 1, "no duplicate entry after re-signing in");

    // Leave no trace of the throwaway suite.
    [[NSUserDefaults standardUserDefaults] removePersistentDomainForName:suite];
    unlink([[NSString stringWithFormat:@"%@/Library/Preferences/%@.plist", NSHomeDirectory(), suite] fileSystemRepresentation]);
}

// Reads the data of one generic-password item from a particular keychain, or nil.
static NSData *keychainData(SecKeychainRef keychain, NSString *service, NSString *account)
{
    NSDictionary *query = [NSDictionary dictionaryWithObjectsAndKeys:
        (id)kSecClassGenericPassword, (id)kSecClass, service, (id)kSecAttrService, account, (id)kSecAttrAccount,
        [NSArray arrayWithObject:(id)keychain], (id)kSecMatchSearchList, (id)kCFBooleanTrue, (id)kSecReturnData, nil];
    CFTypeRef result = NULL;

    return SecItemCopyMatching((CFDictionaryRef)query, &result) == errSecSuccess ? [(NSData *)result autorelease] : nil;
}

// Counts the generic-password items of a service in a keychain.
static NSUInteger keychainCount(SecKeychainRef keychain, NSString *service)
{
    NSDictionary *query = [NSDictionary dictionaryWithObjectsAndKeys:
        (id)kSecClassGenericPassword, (id)kSecClass, service, (id)kSecAttrService,
        [NSArray arrayWithObject:(id)keychain], (id)kSecMatchSearchList, (id)kSecMatchLimitAll, (id)kSecMatchLimit,
        (id)kCFBooleanTrue, (id)kSecReturnAttributes, nil];
    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((CFDictionaryRef)query, &result);

    if (status == errSecItemNotFound) {
        return 0;
    }
    return status == errSecSuccess ? [[(NSArray *)result autorelease] count] : (NSUInteger)-1;
}

static void testKeychainAddOrReplace(void)
{
    NSString *path = [NSString stringWithFormat:@"%s/xcode-account-%d.keychain",
        getenv("TMPDIR") ?: "/tmp", (int)getpid()];

    unlink([path fileSystemRepresentation]);

    SecKeychainRef keychain = NULL;
    OSStatus created = SecKeychainCreate([path fileSystemRepresentation], 4, "test", FALSE, NULL, &keychain);

    if (created != errSecSuccess || keychain == NULL) {
        fprintf(stderr, "SKIP: file-based keychains are not available (status %d); the keychain write is untested here.\n",
            (int)created);
        return;
    }

    NSError *error = nil;
    DAIXcodeWritePlan *first = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK" alternateDSID:@"DSID"
        existingAccountList:nil newIdentifier:@"UUID-ONE"];

    check([DAIXcodeAccount writeKeychainItems:[first keychainItems] keychain:keychain error:&error],
        "the keychain items are added");

    NSData *name = keychainData(keychain, @"Xcode-Username", @"UUID-ONE");
    NSData *token = keychainData(keychain, @"Xcode-Token", @"me@example.com");
    NSData *dsid = keychainData(keychain, @"Xcode-AlternateDSID", @"me@example.com");

    check(name && [[[[NSString alloc] initWithData:name encoding:NSUTF8StringEncoding] autorelease] isEqual:@"me@example.com"],
        "Xcode-Username holds the user name");
    check(token && [[[[NSString alloc] initWithData:token encoding:NSUTF8StringEncoding] autorelease] isEqual:@"TOK"],
        "Xcode-Token holds the token");
    check(dsid && [[[[NSString alloc] initWithData:dsid encoding:NSUTF8StringEncoding] autorelease] isEqual:@"DSID"],
        "Xcode-AlternateDSID holds the alternate DSID");

    // Signing in again replaces the data in place instead of adding a second item.
    DAIXcodeWritePlan *again = [DAIXcodeAccount planForUserName:@"me@example.com" token:@"TOK2" alternateDSID:@"DSID"
        existingAccountList:nil newIdentifier:@"UUID-ONE"];

    check([DAIXcodeAccount writeKeychainItems:[again keychainItems] keychain:keychain error:&error],
        "the keychain items are written again");

    NSData *updated = keychainData(keychain, @"Xcode-Token", @"me@example.com");

    check(updated && [[[[NSString alloc] initWithData:updated encoding:NSUTF8StringEncoding] autorelease] isEqual:@"TOK2"],
        "the token is replaced with the new one");
    check(keychainCount(keychain, @"Xcode-Token") == 1, "the token is not duplicated");

    SecKeychainDelete(keychain);
    CFRelease(keychain);
    unlink([path fileSystemRepresentation]);
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    testPlanAppendsToEmptyList();
    testPlanReusesExistingIdentifier();
    testPlanAppendsNextToOtherUser();
    testPlanRepairsEntryWithoutIdentifier();
    testPreferencesRoundTrip();
    testKeychainAddOrReplace();

    if (failures == 0) {
        fprintf(stderr, "ok\n");
    }
    [pool drain];
    return failures != 0;
}
