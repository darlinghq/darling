/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Keychain items one process adds and another finds, which can be of another architecture (Security,
 * SecKeychain.h, SecKeychainSearch.h and SecKeychainItem.h):
 *
 *   kc add <service>       adds two generic passwords: <service>, with an account, a label and a creator code (a
 *                          32-bit attribute, which tells whether the byte order is right), with
 *                          SecKeychainItemCreateFromContent, and <service>-gp, with an account, with
 *                          SecKeychainAddGenericPassword; adding the second again is errSecDuplicateItem; then
 *                          finds them as "find" does, and reads their data
 *   kc find <service>      finds the first by its service and by its creator code and reads its class, attributes
 *                          and data with SecKeychainItemCopyContent, and finds the second and its password with
 *                          SecKeychainFindGenericPassword; a search for something that is not there finds nothing
 *   kc_x86 <reader>        adds the items, runs "<reader> find <service>", then deletes them
 *   kc_x86 -r <writer>     runs "<writer> add <service>", finds the items, then deletes them
 *                          (the last two x86_64 only: the ppc slice has no SecKeychainItemDelete)
 *
 * The reader is another application than the writer. The access of an item trusts the application that created it,
 * and another one needs the user's confirmation for the data (Keychain Services Reference, "Access Control"), which
 * Darling gives without asking.
 *
 * Built for ppc as ppc_keychain and for x86_64 as x86_64_keychain. Prints a line for each check (the other process's
 * prefixed with "reader" or "writer") and a PASS line at the end. Contract: Keychain Services Reference.
 */
#include <Security/Security.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern char** environ;

#define ACCOUNT "darling-account"
#define LABEL "Darling keychain test"
#define SECRET "s3cr3t from the writer"
#define CREATOR 0x44524c47 // 'DRLG'

static int g_failures;
static const char* g_who = "";

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s%s: ", g_who, ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

static int matches(const SecKeychainAttribute* attribute, const void* bytes, UInt32 length)
{
	return attribute->length == length && attribute->data != NULL && memcmp(attribute->data, bytes, length) == 0;
}

// Searches with one attribute and checks the one item it finds
static void findBy(const char* what, SecKeychainAttribute* match, const char* service, int withData)
{
	SecKeychainAttributeList list = { 1, match };
	SecKeychainSearchRef search = NULL;
	OSStatus status = SecKeychainSearchCreateFromAttributes(NULL, kSecGenericPasswordItemClass, &list, &search);
	expect(status == errSecSuccess && search != NULL, "SecKeychainSearchCreateFromAttributes by %s: %d", what, (int) status);
	if (search == NULL)
		return;
	expect(CFGetTypeID(search) == SecKeychainSearchGetTypeID(), "the search is a SecKeychainSearch");
	int found = 0;
	SecKeychainItemRef item = NULL;
	while ((status = SecKeychainSearchCopyNext(search, &item)) == errSecSuccess) {
		SecItemClass itemClass = 0;
		SecKeychainAttribute attributes[4] = {
			{ kSecServiceItemAttr, 0, NULL }, { kSecAccountItemAttr, 0, NULL }, { kSecLabelItemAttr, 0, NULL }, { kSecCreatorItemAttr, 0, NULL } };
		SecKeychainAttributeList read = { 4, attributes };
		UInt32 length = 0;
		void* data = NULL;
		status = SecKeychainItemCopyContent(item, &itemClass, &read, withData ? &length : NULL, withData ? &data : NULL);
		if (status == errSecSuccess && matches(&attributes[0], service, (UInt32) strlen(service))) {
			found++;
			UInt32 creator = attributes[3].length == 4 ? *(UInt32*) attributes[3].data : 0;
			expect(CFGetTypeID(item) == SecKeychainItemGetTypeID(), "the item is a SecKeychainItem");
			expect(itemClass == kSecGenericPasswordItemClass, "its class is kSecGenericPasswordItemClass");
			expect(matches(&attributes[1], ACCOUNT, strlen(ACCOUNT)), "its account is \"%s\"", ACCOUNT);
			expect(matches(&attributes[2], LABEL, strlen(LABEL)), "its label is \"%s\"", LABEL);
			expect(creator == CREATOR, "its creator code is 'DRLG' (%#x)", (unsigned) creator);
			if (withData)
				expect(length == strlen(SECRET) && data != NULL && memcmp(data, SECRET, length) == 0, "its data is \"%s\"", SECRET);
			SecKeychainItemFreeContent(&read, data);
		} else if (status != errSecSuccess) {
			expect(0, "SecKeychainItemCopyContent: %d", (int) status);
		}
		CFRelease(item);
	}
	expect(status == errSecItemNotFound, "the end of the search is errSecItemNotFound: %d", (int) status);
	expect(found == 1, "the search by %s found the item once (%d)", what, found);
	CFRelease(search);
}

// The name of the item SecKeychainAddGenericPassword adds
static void gpService(char* out, size_t size, const char* service)
{
	snprintf(out, size, "%s-gp", service);
}

static int find(const char* service, int withData);

static int add(const char* service)
{
	UInt32 creator = CREATOR;
	SecKeychainAttribute attributes[4] = {
		{ kSecServiceItemAttr, (UInt32) strlen(service), (void*) service },
		{ kSecAccountItemAttr, (UInt32) strlen(ACCOUNT), (void*) ACCOUNT },
		{ kSecLabelItemAttr, (UInt32) strlen(LABEL), (void*) LABEL },
		{ kSecCreatorItemAttr, sizeof(creator), &creator } };
	SecKeychainAttributeList list = { 4, attributes };
	SecKeychainItemRef item = NULL;
	OSStatus status = SecKeychainItemCreateFromContent(kSecGenericPasswordItemClass, &list, (UInt32) strlen(SECRET), SECRET, NULL, NULL, &item);
	expect(status == errSecSuccess && item != NULL, "SecKeychainItemCreateFromContent: %d", (int) status);
	if (item != NULL) {
		expect(CFGetTypeID(item) == SecKeychainItemGetTypeID(), "the added item is a SecKeychainItem");
		CFRelease(item);
	}

	char gp[128];
	gpService(gp, sizeof(gp), service);
	item = NULL;
	status = SecKeychainAddGenericPassword(NULL, (UInt32) strlen(gp), gp, (UInt32) strlen(ACCOUNT), ACCOUNT, (UInt32) strlen(SECRET), SECRET, &item);
	expect(status == errSecSuccess && item != NULL, "SecKeychainAddGenericPassword: %d", (int) status);
	if (item != NULL)
		CFRelease(item);
	status = SecKeychainAddGenericPassword(NULL, (UInt32) strlen(gp), gp, (UInt32) strlen(ACCOUNT), ACCOUNT, (UInt32) strlen(SECRET), SECRET, NULL);
	expect(status == errSecDuplicateItem, "adding it again is errSecDuplicateItem: %d", (int) status);
	return find(service, 1);
}

static int find(const char* service, int withData)
{
	SecKeychainAttribute byService = { kSecServiceItemAttr, (UInt32) strlen(service), (void*) service };
	findBy("service", &byService, service, withData);
	UInt32 creator = CREATOR;
	SecKeychainAttribute byCreator = { kSecCreatorItemAttr, sizeof(creator), &creator };
	findBy("creator code", &byCreator, service, withData);

	// an attribute the class does not have
	SecKeychainSearchRef search = NULL;
	SecKeychainItemRef item = NULL;
	if (SecKeychainSearchCreateFromAttributes(NULL, kSecGenericPasswordItemClass, (SecKeychainAttributeList[]) { { 1, &byService } }, &search) == errSecSuccess) {
		if (SecKeychainSearchCopyNext(search, &item) == errSecSuccess) {
			SecKeychainAttribute missing = { kSecServerItemAttr, 0, NULL };
			SecKeychainAttributeList list = { 1, &missing };
			OSStatus status = SecKeychainItemCopyContent(item, NULL, &list, NULL, NULL);
			expect(status == errSecNoSuchAttr, "an attribute of another class is errSecNoSuchAttr: %d", (int) status);
			CFRelease(item);
		}
		CFRelease(search);
	}

	// the item SecKeychainAddGenericPassword added
	char gp[128];
	gpService(gp, sizeof(gp), service);
	UInt32 length = 0;
	void* data = NULL;
	item = NULL;
	OSStatus found = SecKeychainFindGenericPassword(NULL, (UInt32) strlen(gp), gp, (UInt32) strlen(ACCOUNT), ACCOUNT,
		withData ? &length : NULL, withData ? &data : NULL, &item);
	expect(found == errSecSuccess && item != NULL, "SecKeychainFindGenericPassword: %d", (int) found);
	if (withData)
		expect(found == errSecSuccess && length == strlen(SECRET) && data != NULL && memcmp(data, SECRET, length) == 0,
			"its password is \"%s\"", SECRET);
	if (data != NULL)
		SecKeychainItemFreeContent(NULL, data);
	if (item != NULL)
		CFRelease(item);
	found = SecKeychainFindGenericPassword(NULL, (UInt32) strlen(gp), gp, 5, "other", NULL, NULL, NULL);
	expect(found == errSecItemNotFound, "another account is errSecItemNotFound: %d", (int) found);

	// a service no item has
	const char* none = "org.darlinghq.test.keychain.none";
	SecKeychainAttribute byNone = { kSecServiceItemAttr, (UInt32) strlen(none), (void*) none };
	SecKeychainAttributeList list = { 1, &byNone };
	search = NULL;
	OSStatus status = SecKeychainSearchCreateFromAttributes(NULL, kSecGenericPasswordItemClass, &list, &search);
	expect(status == errSecSuccess && search != NULL, "a search that matches nothing is created: %d", (int) status);
	if (search != NULL) {
		item = NULL;
		status = SecKeychainSearchCopyNext(search, &item);
		expect(status == errSecItemNotFound && item == NULL, "and finds nothing: %d", (int) status);
		CFRelease(search);
	}
	return g_failures ? 1 : 0;
}

#if !defined(__ppc__)
// Deletes the items add() added
static void deleteItems(const char* service)
{
	char gp[128];
	gpService(gp, sizeof(gp), service);
	const char* names[2] = { service, gp };
	for (int i = 0; i < 2; i++) {
		SecKeychainAttribute byService = { kSecServiceItemAttr, (UInt32) strlen(names[i]), (void*) names[i] };
		SecKeychainAttributeList list = { 1, &byService };
		SecKeychainSearchRef search = NULL;
		SecKeychainItemRef item = NULL;
		int deleted = 0;
		if (SecKeychainSearchCreateFromAttributes(NULL, kSecGenericPasswordItemClass, &list, &search) == errSecSuccess) {
			while (SecKeychainSearchCopyNext(search, &item) == errSecSuccess) {
				deleted += SecKeychainItemDelete(item) == errSecSuccess;
				CFRelease(item);
			}
			CFRelease(search);
		}
		expect(deleted == 1, "%s was deleted (%d)", names[i], deleted);
	}
}

// Runs "<program> <step> <service>"
static void run(const char* program, const char* step, const char* service)
{
	pid_t child = -1;
	char* args[] = { (char*) program, (char*) step, (char*) service, NULL };
	expect(posix_spawn(&child, program, NULL, NULL, args, environ) == 0, "%s %s was started", program, step);
	int waitStatus = 0;
	if (child > 0)
		expect(waitpid(child, &waitStatus, 0) == child && WIFEXITED(waitStatus) && WEXITSTATUS(waitStatus) == 0,
			"%s %s passed (status %#x)", program, step, waitStatus);
}

#endif

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc == 3 && strcmp(argv[1], "find") == 0) {
		g_who = "reader ";
		return find(argv[2], 1);
	}
	if (argc == 3 && strcmp(argv[1], "add") == 0) {
		g_who = "writer ";
		return add(argv[2]);
	}
#if !defined(__ppc__)
	char service[96];
	snprintf(service, sizeof(service), "org.darlinghq.test.keychain.%d", (int) getpid());
	if (argc == 2) {
		// this process writes, the other reads
		if (add(service) == 0)
			run(argv[1], "find", service);
		deleteItems(service);
		printf("%s\n", g_failures ? "FAIL" : "PASS");
		return g_failures ? 1 : 0;
	}
	if (argc == 3 && strcmp(argv[1], "-r") == 0) {
		// the other process writes, this one reads
		run(argv[2], "add", service);
		find(service, 1);
		deleteItems(service);
		printf("%s\n", g_failures ? "FAIL" : "PASS");
		return g_failures ? 1 : 0;
	}
#endif
	fprintf(stderr, "usage: %s find|add <service>\n", argv[0]);
	return 2;
}
