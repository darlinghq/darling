// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling developers
// Clean-room regression test for 52 Accounts string constants.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_const(void *handle, const char *name, const char *expected_utf8)
{
	void *sym = dlsym(handle, name);
	if (!sym) {
		fprintf(stderr, "FAIL: missing symbol %s\n", name);
		g_failures++;
		return;
	}
	NSString *value = *(NSString *const *)sym;
	NSString *expected = [NSString stringWithUTF8String:expected_utf8];
	if (value == nil) {
		fprintf(stderr, "FAIL: %s is nil (expected \"%s\")\n", name, expected_utf8);
		g_failures++;
	} else if (![value isKindOfClass:[NSString class]]) {
		fprintf(stderr, "FAIL: %s is not an NSString (%s)\n", name, class_getName([value class]));
		g_failures++;
	} else if (![value isEqualToString:expected]) {
		fprintf(stderr, "FAIL: %s = \"%s\" (expected \"%s\")\n", name, [value UTF8String], expected_utf8);
		g_failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/Frameworks/Accounts.framework/Versions/A/Accounts", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	static const struct {
		const char *name;
		const char *value;
	} k_consts[] = {
		{ "ACAccountDataclassFreeform", "com.apple.Dataclass.Boards" },
		{ "ACAccountDataclassMail", "com.apple.Dataclass.Mail" },
		{ "ACAccountDataclassMoments", "com.apple.Dataclass.Moments" },
		{ "ACAccountDataclassReminders", "com.apple.Dataclass.Reminders" },
		{ "ACAccountIdentifierKey", "ACAccountIdentifierKey" },
		{ "ACAccountPropertyAllowsInsecureAuthentication", "AllowsInsecureAuthentication" },
		{ "ACAccountPropertyAuthenticationScheme", "AuthenticationScheme" },
		{ "ACAccountPropertyDisableDynamicConfiguration", "DisableDynamicConfiguration" },
		{ "ACAccountPropertyEWSExternalURL", "EWSExternalURL" },
		{ "ACAccountPropertyEWSInternalURL", "EWSInternalURL" },
		{ "ACAccountPropertyEmailAliases", "EmailAliases" },
		{ "ACAccountPropertyEmailAliasesEditingURLString", "mailAliasEditingURL" },
		{ "ACAccountPropertyHostname", "Hostname" },
		{ "ACAccountPropertyIdentityEmailAddress", "IdentityEmailAddress" },
		{ "ACAccountPropertyPortNumber", "PortNumber" },
		{ "ACAccountPropertySSLEnabled", "SSLEnabled" },
		{ "ACAccountPropertySSLIsDirect", "SSLIsDirect" },
		{ "ACAccountPropertySendingAccountIdentifier", "SendingAccountIdentifier" },
		{ "ACAccountPropertyServerPath", "ServerPath" },
		{ "ACAccountPropertyUseMailDrop", "UseMailDrop" },
		{ "ACAccountTypeIdentifierCalDAV", "com.apple.account.CalDAV" },
		{ "ACAccountTypeIdentifierCardDAV", "com.apple.account.CardDAV" },
		{ "ACAccountTypeIdentifierCardDAVLegacy", "com.apple.account.CardDAVLegacy" },
		{ "ACAccountTypeIdentifierFacebookLegacy", "com.apple.account.facebookLegacy" },
		{ "ACAccountTypeIdentifierKey", "ACAccountTypeIdentifierKey" },
		{ "ACAccountTypeIdentifierLDAP", "com.apple.account.LDAP" },
		{ "ACAccountTypeIdentifierLinkedInLegacy", "com.apple.account.linkedInLegacy" },
		{ "ACAccountTypeIdentifierPOP", "com.apple.account.POP" },
		{ "ACAccountTypeIdentifierSMTP", "com.apple.account.SMTP" },
		{ "ACAccountTypeIdentifieriTunesStore", "com.apple.account.iTunesStore" },
		{ "ACAccountTypeIdentifieriTunesStoreSandbox", "com.apple.account.iTunesStore.sandbox" },
		{ "ACAuthenticationSchemeAPOP", "X-APOP" },
		{ "ACAuthenticationSchemeAnyPlainText", "" },
		{ "ACDAccountStoreDidChangeNotification", "ACDAccountStoreDidChangeNotification" },
		{ "ACEmailAliasKeyDisplayName", "DisplayName" },
		{ "ACEmailAliasKeyEmailAddress", "EmailAddress" },
		{ "ACEmailAliasKeyEmailAddresses", "EmailAddresses" },
		{ "ACEmailAliasKeyIsDefault", "IsDefault" },
		{ "ACEmailAliasKeyIsEnabled", "IsEnabled" },
		{ "ACEmailAliasKeyIsPrimary", "IsPrimary" },
		{ "ACFindMyFriendsAppTokenKey", "find-my-friends-app-token" },
		{ "ACFindMyiPhoneAppTokenKey", "find-my-iphone-app-token" },
		{ "kACRenewCredentialsShouldAvoidUIKey", "ShouldAvoidUI" },
		{ "kACRenewCredentialsShouldForceKey", "ShouldForce" },
		{ "kACVerifyCredentialsShouldSaveKey", "ACShouldSave" },
		{ "kAccountAuthenticationTypeParent", "parent" },
		{ "kAccountDataclassCalendars", "com.apple.Dataclass.Calendars" },
		{ "kAccountDataclassCloudPhotos", "com.apple.Dataclass.CloudPhotos" },
		{ "kAccountDataclassContacts", "com.apple.Dataclass.Contacts" },
		{ "kAccountDataclassContactsSearch", "com.apple.Dataclass.ContactsSearch" },
		{ "kAccountDataclassMail", "com.apple.Dataclass.Mail" },
		{ "kAccountDataclassSharedStreams", "com.apple.Dataclass.SharedStreams" },
	};
	if (handle) {
		for (size_t i = 0; i < sizeof(k_consts) / sizeof(k_consts[0]); i++)
			check_const(handle, k_consts[i].name, k_consts[i].value);
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
