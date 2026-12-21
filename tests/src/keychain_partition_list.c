// Copyright (C) 2026 Lubos Dolezel
//
// The partition list of a key (the partition_id ACL entry, which `security set-key-partition-list` and
// SecKeychainItemSetAccessWithPassword store as the hex-encoded property list in the ACL's description).
//
// - The entry keeps the text it is given whatever its length (a partition list with many partition IDs is a normal
//   payload, nothing limits it to a few hundred bytes): the program generates an RSA key in a throwaway keychain,
//   sets the description to a valid partition property list of several sizes, stores the access, and another
//   process reads the keychain file and compares.
// - `security set-key-partition-list -S apple-tool:,apple:,codesign:` stores that list: the entry holds the
//   property list with the three partition IDs afterwards (the tool hex-encodes the list with CFStringAppendCString
//   and a Mac script encoding, which has to append the ASCII digits).
//
// Contract: Keychain Services (SecKeychain.h, SecAccess.h, SecACL.h), security(1) set-key-partition-list. Prints a
// line for each check and PASS or FAIL at the end.
#include <Security/Security.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern char** environ;
extern OSStatus SecKeychainItemSetAccessWithPassword(SecKeychainItemRef itemRef, SecAccessRef accessRef,
	UInt32 passwordLength, const void* password);

#define PASSWORD "partition-test"

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

// A partition property list ({Partitions = (...)}) of at least minimum bytes, as XML, in hex (the real one,
// of the codesign and Apple partitions, is 316 bytes)
static CFStringRef partitionHex(size_t minimum)
{
	CFMutableArrayRef ids = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (int n = 0; ; n++) {
		CFMutableDictionaryRef dict = CFDictionaryCreateMutable(NULL, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(dict, CFSTR("Partitions"), ids);
		CFDataRef xml = CFPropertyListCreateXMLData(NULL, dict);
		CFRelease(dict);
		if ((size_t)CFDataGetLength(xml) >= minimum) {
			CFMutableStringRef hex = CFStringCreateMutable(NULL, 0);
			for (CFIndex k = 0; k < CFDataGetLength(xml); k++)
				CFStringAppendFormat(hex, NULL, CFSTR("%02x"), CFDataGetBytePtr(xml)[k]);
			CFRelease(xml);
			CFRelease(ids);
			return hex;
		}
		CFRelease(xml);
		CFStringRef extra = CFStringCreateWithFormat(NULL, NULL, CFSTR("teamid:TEAM%04d"), n);
		CFArrayAppendValue(ids, extra);
		CFRelease(extra);
	}
}

// The partition_id ACL of the access, or NULL
static SecACLRef partitionACL(SecAccessRef access)
{
	CFArrayRef acls = NULL;
	SecAccessCopyACLList(access, &acls);
	SecACLRef found = NULL;
	for (CFIndex i = 0; acls && i < CFArrayGetCount(acls) && !found; i++) {
		SecACLRef acl = (SecACLRef)CFArrayGetValueAtIndex(acls, i);
		CSSM_ACL_AUTHORIZATION_TAG tags[64];
		uint32 count = 64;
		if (SecACLGetAuthorizations(acl, tags, &count) != errSecSuccess)
			continue;
		for (uint32 t = 0; t < count; t++)
			if (tags[t] == CSSM_ACL_AUTHORIZATION_PARTITION_ID)
				found = (SecACLRef)CFRetain(acl);
	}
	if (acls)
		CFRelease(acls);
	return found;
}

static int cfEqualString(CFStringRef a, CFStringRef b)
{
	return a && b && CFStringCompare(a, b, 0) == kCFCompareEqualTo;
}

// "read" mode (run as a separate process): prints the description of the partition_id entry of the private key in
// the keychain at path, or "none"
static int readMode(const char* path)
{
	SecKeychainRef kc = NULL;
	if (SecKeychainOpen(path, &kc) != errSecSuccess)
		return 2;
	CFMutableDictionaryRef find = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFArrayRef lists = CFArrayCreate(NULL, (const void*[]){kc}, 1, &kCFTypeArrayCallBacks);
	CFDictionarySetValue(find, kSecClass, kSecClassKey);
	CFDictionarySetValue(find, kSecAttrKeyClass, kSecAttrKeyClassPrivate);
	CFDictionarySetValue(find, kSecMatchSearchList, lists);
	CFDictionarySetValue(find, kSecReturnRef, kCFBooleanTrue);
	CFTypeRef key = NULL;
	if (SecItemCopyMatching(find, &key) != errSecSuccess || !key)
		return 2;
	SecAccessRef access = NULL;
	SecKeychainItemCopyAccess((SecKeychainItemRef)key, &access);
	SecACLRef acl = access ? partitionACL(access) : NULL;
	CFStringRef desc = NULL;
	if (acl) {
		CFArrayRef apps = NULL;
		CSSM_ACL_KEYCHAIN_PROMPT_SELECTOR selector = {};
		SecACLCopySimpleContents(acl, &apps, &desc, &selector);
	}
	char* text = NULL;
	if (desc) {
		CFIndex length = CFStringGetLength(desc) + 1;
		text = malloc((size_t)length);
		CFStringGetCString(desc, text, length, kCFStringEncodingUTF8);
	}
	printf("%s\n", text && *text ? text : "none");
	return 0;
}

// The description of the partition_id entry as another process reads it from the keychain file
static char* storedDescription(const char* self, const char* path)
{
	int fds[2];
	if (pipe(fds) != 0)
		return NULL;
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, fds[1], 1);
	posix_spawn_file_actions_addclose(&actions, fds[0]);
	char* const args[] = {(char*)self, (char*)"read", (char*)path, NULL};
	pid_t child;
	if (posix_spawn(&child, self, &actions, NULL, args, environ) != 0)
		return NULL;
	close(fds[1]);
	char* out = calloc(1, 65536);
	size_t length = 0;
	ssize_t got;
	while ((got = read(fds[0], out + length, 65535 - length)) > 0)
		length += (size_t)got;
	close(fds[0]);
	int status;
	waitpid(child, &status, 0);
	while (length && (out[length - 1] == '\n' || out[length - 1] == '\r'))
		out[--length] = 0;
	return out;
}

int main(int argc, char** argv)
{
	if (argc == 3 && strcmp(argv[1], "read") == 0)
		return readMode(argv[2]);
	// Only keychains in ~/Library/Keychains get partition lists
	char dir[512], file[600];
	snprintf(dir, sizeof dir, "%s/Library/Keychains", getenv("HOME"));
	mkdir(dir, 0700);
	snprintf(file, sizeof file, "%s/partition-size-%d.keychain-db", dir, (int)getpid());

	SecKeychainRef kc = NULL;
	OSStatus st = SecKeychainCreate(file, (UInt32)strlen(PASSWORD), PASSWORD, false, NULL, &kc);
	expect(st == errSecSuccess, "SecKeychainCreate: %d", (int)st);
	if (st)
		return 1;

	CFMutableDictionaryRef params = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	int bits = 2048;
	CFNumberRef size = CFNumberCreate(NULL, kCFNumberIntType, &bits);
	CFDictionarySetValue(params, kSecAttrKeyType, kSecAttrKeyTypeRSA);
	CFDictionarySetValue(params, kSecAttrKeySizeInBits, size);
	CFDictionarySetValue(params, kSecUseKeychain, kc);
	SecKeyRef pub = NULL, priv = NULL;
	st = SecKeyGeneratePair(params, &pub, &priv);
	expect(st == errSecSuccess && priv, "SecKeyGeneratePair in the keychain: %d", (int)st);
	if (st || !priv)
		return 1;

	// lengths around 200 bytes matter to the limit this guards against
	static const size_t sizes[] = {150, 198, 199, 200, 201, 316, 400, 1000, 4000};
	for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
		CFStringRef hex = partitionHex(sizes[i]);
		size_t hexLength = (size_t)CFStringGetLength(hex);

		SecAccessRef access = NULL;
		st = SecKeychainItemCopyAccess((SecKeychainItemRef)priv, &access);
		SecACLRef acl = st ? NULL : partitionACL(access);
		expect(acl != NULL, "%zu bytes: the key has a partition_id ACL entry", hexLength / 2);
		if (!acl)
			continue;

		CFArrayRef apps = NULL;
		CFStringRef desc = NULL;
		CSSM_ACL_KEYCHAIN_PROMPT_SELECTOR selector = {};
		SecACLCopySimpleContents(acl, &apps, &desc, &selector);
		st = SecACLSetSimpleContents(acl, apps, hex, &selector);
		expect(st == errSecSuccess, "%zu bytes: SecACLSetSimpleContents: %d", hexLength / 2, (int)st);
		st = SecKeychainItemSetAccessWithPassword((SecKeychainItemRef)priv, access, (UInt32)strlen(PASSWORD),
			PASSWORD);
		expect(st == errSecSuccess, "%zu bytes: SecKeychainItemSetAccessWithPassword: %d", hexLength / 2, (int)st);

		// what another process reads from the keychain file
		char* stored = storedDescription(argv[0], file);
		char* wanted = malloc(hexLength + 1);
		CFStringGetCString(hex, wanted, (CFIndex)hexLength + 1, kCFStringEncodingUTF8);
		expect(stored && strcmp(stored, wanted) == 0,
			"%zu bytes: the partition list stored in the keychain file reads back unchanged (%zu of %zu characters)",
			hexLength / 2, stored && strcmp(stored, "none") ? strlen(stored) : 0, hexLength);
		free(stored);
		free(wanted);
		CFRelease(hex);
	}

	// security(1) set-key-partition-list
	{
		char* const tool[] = {(char*)"/usr/bin/security", (char*)"set-key-partition-list", (char*)"-S",
			(char*)"apple-tool:,apple:,codesign:", (char*)"-k", (char*)PASSWORD, file, NULL};
		pid_t child = -1;
		int status = -1;
		if (posix_spawn(&child, tool[0], NULL, NULL, tool, environ) == 0)
			waitpid(child, &status, 0);
		expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "security set-key-partition-list succeeds (status %d)",
			status);
		char* stored = storedDescription(argv[0], file);
		// the hex of the XML property list: the text of the three IDs is in it
		char* text = calloc(1, strlen(stored) / 2 + 1);
		for (size_t n = 0; n + 1 < strlen(stored) && strcmp(stored, "none"); n += 2) {
			unsigned value = 0;
			sscanf(stored + n, "%2x", &value);
			text[n / 2] = (char)value;
		}
		expect(strstr(text, "<key>Partitions</key>") && strstr(text, "<string>apple-tool:</string>") &&
			strstr(text, "<string>apple:</string>") && strstr(text, "<string>codesign:</string>"),
			"the partition entry holds the list the tool was given (%zu characters stored)", strlen(stored));
		free(text);
		free(stored);
	}

	SecKeychainDelete(kc);
	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
