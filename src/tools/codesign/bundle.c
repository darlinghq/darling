/* SPDX-License-Identifier: GPL-3.0-only */
#include "bundle.h"

#include <CommonCrypto/CommonDigest.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../buildtools/adhoc-sign.h"
#include "rules.h"
#include "signature.h"

_Static_assert(CS_MAX_SLICES == 16, "struct code_hashes has room for 16 slices");

#define RESOURCES_DIRECTORY "_CodeSignature"
#define RESOURCES_NAME "CodeResources"

static int fail(char error[BUNDLE_ERROR_SIZE], const char* format, ...) __attribute__((format(printf, 2, 3)));

static int fail(char error[BUNDLE_ERROR_SIZE], const char* format, ...) {
	va_list args;

	va_start(args, format);
	vsnprintf(error, BUNDLE_ERROR_SIZE, format, args);
	va_end(args);
	return -1;
}

static bool join(char* out, const char* a, const char* b) {
	int n = b[0] ? snprintf(out, PATH_MAX, "%s/%s", a, b) : snprintf(out, PATH_MAX, "%s", a);
	return n > 0 && n < PATH_MAX;
}

/* ---- Info.plist ---- */

static CFTypeRef load_plist(const char* path, CFTypeID type, char error[BUNDLE_ERROR_SIZE]) {
	struct adhoc_buffer file = { 0 };
	struct stat st;
	CFTypeRef plist;

	if (adhoc_read_file(path, &file, &st) != 0) {
		fail(error, "cannot read %s", path);
		return NULL;
	}
	CFDataRef data = CFDataCreate(kCFAllocatorDefault, file.data, (CFIndex)file.length);
	free(file.data);
	plist = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(data);
	if (!plist || CFGetTypeID(plist) != type) {
		if (plist) {
			CFRelease(plist);
		}
		fail(error, "%s is not a property list of the expected kind", path);
		return NULL;
	}
	return plist;
}

static bool plist_string(CFDictionaryRef dictionary, const char* key, char* out, size_t size) {
	CFStringRef cf_key = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
	CFTypeRef value = CFDictionaryGetValue(dictionary, cf_key);
	bool ok = value && CFGetTypeID(value) == CFStringGetTypeID() && CFStringGetCString(value, out, (CFIndex)size, kCFStringEncodingUTF8) && out[0];

	CFRelease(cf_key);
	return ok;
}

int bundle_open(const char* path, struct bundle* bundle, char error[BUNDLE_ERROR_SIZE]) {
	struct stat st;
	char probe[PATH_MAX], executable[256];
	size_t length = strlen(path);

	memset(bundle, 0, sizeof(*bundle));
	if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) {
		return 1;
	}
	while (length > 1 && path[length - 1] == '/') {
		--length;
	}
	if (length >= sizeof(bundle->root)) {
		return fail(error, "%s: the path is too long", path);
	}
	memcpy(bundle->root, path, length);

	if (!join(probe, bundle->root, "Contents/Info.plist")) {
		return fail(error, "%s: the path is too long", path);
	}
	bundle->macos_layout = stat(probe, &st) == 0;
	if (bundle->macos_layout) {
		snprintf(bundle->contents, sizeof(bundle->contents), "%s/Contents", bundle->root);
	} else {
		snprintf(bundle->contents, sizeof(bundle->contents), "%s", bundle->root);
		if (!join(probe, bundle->root, "Info.plist") || stat(probe, &st) != 0) {
			if (join(probe, bundle->root, "Versions") && stat(probe, &st) == 0) {
				return fail(error, "%s: a bundle with versions is not supported", path);
			}
			return 1;
		}
	}
	if (!join(bundle->info_plist, bundle->contents, "Info.plist") || !join(bundle->resources_file, bundle->contents, RESOURCES_DIRECTORY "/" RESOURCES_NAME)) {
		return fail(error, "%s: the path is too long", path);
	}

	CFDictionaryRef info = load_plist(bundle->info_plist, CFDictionaryGetTypeID(), error);
	if (!info) {
		return -1;
	}
	if (!plist_string(info, "CFBundleExecutable", executable, sizeof(executable))) {
		CFRelease(info);
		return fail(error, "%s: Info.plist has no CFBundleExecutable", path);
	}
	/* a name, not a path: the executable is inside the bundle */
	if (strchr(executable, '/') != NULL || strcmp(executable, ".") == 0 || strcmp(executable, "..") == 0) {
		CFRelease(info);
		return fail(error, "%s: CFBundleExecutable is not a file name", path);
	}
	if (!plist_string(info, "CFBundleIdentifier", bundle->identifier, sizeof(bundle->identifier))) {
		snprintf(bundle->identifier, sizeof(bundle->identifier), "%s", executable);
	}
	CFRelease(info);

	snprintf(probe, sizeof(probe), "%s%s%s", bundle->macos_layout ? "MacOS/" : "", executable, "");
	if (!join(bundle->executable, bundle->contents, probe) || stat(bundle->executable, &st) != 0 || !S_ISREG(st.st_mode)) {
		return fail(error, "%s: the executable %s is missing", path, executable);
	}
	return 0;
}

/* ---- hashing ---- */

static int hash_file(const char* path, uint8_t sha1[CC_SHA1_DIGEST_LENGTH], uint8_t sha256[CC_SHA256_DIGEST_LENGTH], char error[BUNDLE_ERROR_SIZE]) {
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	CC_SHA1_CTX one;
	CC_SHA256_CTX two;
	uint8_t chunk[16384];
	ssize_t count;

	if (fd < 0) {
		return fail(error, "cannot open %s: %s", path, strerror(errno));
	}
	CC_SHA1_Init(&one);
	CC_SHA256_Init(&two);
	while ((count = read(fd, chunk, sizeof(chunk))) != 0) {
		if (count < 0) {
			if (errno == EINTR) {
				continue;
			}
			close(fd);
			return fail(error, "cannot read %s: %s", path, strerror(errno));
		}
		CC_SHA1_Update(&one, chunk, (CC_LONG)count);
		CC_SHA256_Update(&two, chunk, (CC_LONG)count);
	}
	close(fd);
	CC_SHA1_Final(sha1, &one);
	CC_SHA256_Final(sha256, &two);
	return 0;
}

int bundle_info_plist_hash(const struct bundle* bundle, uint8_t hash[32], char error[BUNDLE_ERROR_SIZE]) {
	uint8_t sha1[CC_SHA1_DIGEST_LENGTH];

	return hash_file(bundle->info_plist, sha1, hash, error);
}

