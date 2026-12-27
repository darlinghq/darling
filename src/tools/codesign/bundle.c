/* SPDX-License-Identifier: GPL-3.0-only */
#include "bundle.h"
#include "certificate.h"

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
	const char* info_name = "Info.plist";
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
			info_name = "Resources/Info.plist";
			bundle->versioned = join(probe, bundle->root, "Versions") && stat(probe, &st) == 0;
			if (bundle->versioned && !join(bundle->contents, bundle->root, "Versions/Current")) {
				return fail(error, "%s: the path is too long", path);
			}
			if (!join(probe, bundle->contents, info_name) || stat(probe, &st) != 0) {
				return bundle->versioned ? fail(error, "%s: bundle format unrecognized, invalid, or unsuitable", path) : 1;
			}
		}
	}
	if (!join(bundle->info_plist, bundle->contents, info_name) || !join(bundle->resources_file, bundle->contents, RESOURCES_DIRECTORY "/" RESOURCES_NAME)) {
		return fail(error, "%s: the path is too long", path);
	}

	/* not a link either: what it leads to would not be sealed */
	if (lstat(bundle->info_plist, &st) != 0 || !S_ISREG(st.st_mode)) {
		return fail(error, "%s: Info.plist is not a regular file", path);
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
	if (!join(bundle->executable, bundle->contents, probe) || lstat(bundle->executable, &st) != 0 || !S_ISREG(st.st_mode)) {
		return fail(error, "%s: the executable %s is missing or not a regular file", path, executable);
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

/* ---- the sealed files ---- */

enum seal_kind {
	SEAL_FILE,
	SEAL_SYMLINK,
	SEAL_NESTED,
};

struct seal_entry {
	char* path;                         /* relative to the contents directory */
	enum seal_kind kind;
	uint8_t sha1[CC_SHA1_DIGEST_LENGTH];
	uint8_t sha256[CC_SHA256_DIGEST_LENGTH];
	bool optional;
	char* target;                       /* SEAL_SYMLINK */
	struct code_hashes code;            /* SEAL_NESTED */
	bool in_v1;                         /* also listed in "files" */
	bool optional_v1;
};

struct seal {
	struct seal_entry* entries;
	size_t count, capacity;
};

static void seal_free(struct seal* seal) {
	for (size_t i = 0; i < seal->count; ++i) {
		free(seal->entries[i].path);
		free(seal->entries[i].target);
	}
	free(seal->entries);
	memset(seal, 0, sizeof(*seal));
}

static struct seal_entry* seal_add(struct seal* seal, const char* path, enum seal_kind kind) {
	if (seal->count == seal->capacity) {
		size_t capacity = seal->capacity ? seal->capacity * 2 : 32;
		struct seal_entry* grown = realloc(seal->entries, capacity * sizeof(*grown));
		if (!grown) {
			return NULL;
		}
		seal->entries = grown;
		seal->capacity = capacity;
	}
	struct seal_entry* entry = &seal->entries[seal->count];
	memset(entry, 0, sizeof(*entry));
	entry->path = strdup(path);
	entry->kind = kind;
	if (!entry->path) {
		return NULL;
	}
	++seal->count;
	return entry;
}

/*
 * Checks the code at @p path (a Mach-O file, or a bundle with its Info.plist and sealed resources, nested bundles
 * included) in full: every slice has an intact signature, and for a bundle the Info.plist and the resources are those
 * the signature seals. Gives the CDHash of every slice. Nested code is checked with this too when a bundle is
 * sealed and when it is verified, so that its own seal cannot be bypassed from the outside. @p outer: see bundle_verify.
 */
static int verify_code(const char* path, const struct collect* outer, struct code_hashes* hashes, char error[BUNDLE_ERROR_SIZE]) {
	struct bundle nested;
	char message[BUNDLE_ERROR_SIZE];
	int opened = bundle_open(path, &nested, message);

	if (opened < 0) {
		return fail(error, "%s", message);
	}
	const char* file = opened == 0 ? nested.executable : path;
	struct adhoc_buffer data = { 0 };
	struct stat st;
	struct cs_slice slices[CS_MAX_SLICES];
	char cs_error[CS_ERROR_SIZE];
	uint8_t info_hash[32], resources_hash[32];
	bool has_info = false, has_resources = false, has_cms = false;
	int result = -1;

	if (adhoc_read_file(file, &data, &st) != 0) {
		return fail(error, "cannot read %s", file);
	}
	int count = cs_slices(data.data, data.length, slices, cs_error);
	if (count < 0) {
		fail(error, "%s: %s", file, cs_error);
		goto done;
	}
	if (count == 0) {
		fail(error, "%s: not a Mach-O image", file);
		goto done;
	}
	hashes->count = (size_t)count;
	for (int i = 0; i < count; ++i) {
		struct cs_signature signature;
		int read_result = cs_read_signature(slices[i].data, slices[i].length, &signature, cs_error);

		if (read_result == 1) {
			fail(error, "%s: code object is not signed at all", path);
			goto done;
		}
		if (read_result != 0 || cs_verify_signature(slices[i].data, slices[i].length, &signature, cs_error) != 0) {
			fail(error, "%s: %s", path, cs_error);
			goto done;
		}
		has_cms |= signature.has_cms;
		if (!cs_cdhash(&signature, hashes->cdhash[i])) {
			fail(error, "%s: SHA-256 failed", path);
			goto done;
		}
		const uint8_t* info = cs_info_hash(&signature);
		const uint8_t* resources = cs_resources_hash(&signature);

		/* each slice binds the same Info.plist and resources */
		if (i == 0) {
			has_info = info != NULL;
			has_resources = resources != NULL;
			if (info) {
				memcpy(info_hash, info, sizeof(info_hash));
			}
			if (resources) {
				memcpy(resources_hash, resources, sizeof(resources_hash));
			}
		} else if ((info != NULL) != has_info || (resources != NULL) != has_resources || (info && memcmp(info, info_hash, sizeof(info_hash)) != 0) ||
		           (resources && memcmp(resources, resources_hash, sizeof(resources_hash)) != 0)) {
			fail(error, "%s: the slices seal different resources", path);
			goto done;
		}
	}

	/* the Info.plist slot of a bare executable can seal a plist embedded in it; the resources slot cannot be met without a bundle */
	if (opened == 1 && has_resources) {
		fail(error, "%s: code has no resources but the signature indicates they must be present", path);
	} else if (opened == 0) {
		uint8_t current[32];

		if (!has_info || !has_resources) {
			fail(error, "%s: the signature does not seal the Info.plist and the resources of the bundle", path);
		} else if (bundle_info_plist_hash(&nested, current, message) != 0 || memcmp(current, info_hash, sizeof(current)) != 0) {
			fail(error, "%s: the Info.plist was modified", path);
		} else if (bundle_verify(&nested, outer, resources_hash, message) != 0) {
			fail(error, "%s: a sealed resource is missing or invalid\n%s", path, message);
		} else {
			result = 0;
		}
	} else {
		result = 0;
	}

done:
	free(data.data);
	return result == 0 && has_cms ? certificate_verify(path, error, BUNDLE_ERROR_SIZE) : result;
}

int code_verify(const char* path, struct code_hashes* hashes, char error[BUNDLE_ERROR_SIZE]) {
	return verify_code(path, NULL, hashes, error);
}

static bool is_macho(const char* path) {
	uint8_t bytes[8] = { 0 };
	FILE* file = fopen(path, "rb");
	size_t count = file ? fread(bytes, 1, sizeof(bytes), file) : 0;
	uint32_t magic;

	if (file) {
		fclose(file);
	}
	if (count < sizeof(bytes)) {
		return false;
	}
	memcpy(&magic, bytes, sizeof(magic));
	/* little-endian Mach-O, or a universal file (whose count field tells it from a Java class file) */
	return magic == 0xfeedface || magic == 0xfeedfacf ||
	       (bytes[0] == 0xca && bytes[1] == 0xfe && bytes[2] == 0xba && (bytes[3] == 0xbe || bytes[3] == 0xbf) && bytes[4] == 0 && bytes[5] == 0 && bytes[6] == 0 && bytes[7] > 0 && bytes[7] < 0x20);
}

struct collect {
	const struct bundle* bundle;
	const struct cs_ruleset* rules2;
	const struct cs_ruleset* rules1;
	const char* executable;              /* relative path of the main executable: not sealed */
	const struct collect* outer;         /* for the code this bundle is nested in, if that is being looked at */
	bool check_links;                    /* not when sealing */
	struct seal* seal;
	char* error;
};

static int collect_directory(struct collect* c, const char* relative);

/* names go into a property list as strings */
static bool valid_utf8(const char* text) {
	CFStringRef string = CFStringCreateWithCString(kCFAllocatorDefault, text, kCFStringEncodingUTF8);

	if (string) {
		CFRelease(string);
	}
	return string != NULL;
}

static int compare_names(const void* a, const void* b) {
	return strcmp(*(char* const*)a, *(char* const*)b);
}

/*
 * The seal of a framework covers its current version. The others can be loaded too, so in a framework that is nested in
 * other code each of them has to be the code that is sealed there, @p sealed.
 *
 * QUIRK: this holds for any directory in Versions. Not documented. Evidence: black-box observation on macOS 26.7.3.
 * Test: the cases with "second version" in guest-bundle-test.sh.
 */
static int verify_other_versions(const struct bundle* bundle, const struct collect* outer, const struct code_hashes* sealed, char error[BUNDLE_ERROR_SIZE]) {
	char versions[PATH_MAX], version[PATH_MAX];
	struct stat current, st;
	DIR* directory;
	struct dirent* item;
	int result = 0;

	if (!join(versions, bundle->root, "Versions") || stat(bundle->contents, &current) != 0 || !(directory = opendir(versions))) {
		return fail(error, "cannot read the versions of %s", bundle->root);
	}
	while (result == 0 && (item = readdir(directory)) != NULL) {
		struct code_hashes hashes = { 0 };
		char message[BUNDLE_ERROR_SIZE] = "";

		if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0 || strcmp(item->d_name, ".DS_Store") == 0) {
			continue;
		}
		if (!join(version, versions, item->d_name) || stat(version, &st) != 0) {
			result = fail(error, "cannot look at version %s of %s", item->d_name, bundle->root);
		} else if ((st.st_dev != current.st_dev || st.st_ino != current.st_ino) &&
		           (verify_code(version, outer, &hashes, message) != 0 || hashes.count != sealed->count ||
		            memcmp(hashes.cdhash, sealed->cdhash, sealed->count * sizeof(sealed->cdhash[0])) != 0)) {
			result = fail(error, "%s: embedded framework contains modified or invalid version %s\n%s", bundle->root, item->d_name, message);
		}
	}
	closedir(directory);
	return result;
}

static int collect_entry(struct collect* c, const char* relative) {
	char full[PATH_MAX];
	struct stat st;
	const struct cs_rule* rule = cs_ruleset_match(c->rules2, relative);

	if (!join(full, c->bundle->contents, relative)) {
		return fail(c->error, "%s: the path is too long", relative);
	}
	if (!valid_utf8(relative)) {
		return fail(c->error, "%s: the file name is not valid UTF-8", full);
	}
	if (lstat(full, &st) != 0) {
		return fail(c->error, "cannot look at %s: %s", full, strerror(errno));
	}
	if (rule && rule->omit) {
		return 0;
	}

	if (S_ISLNK(st.st_mode)) {
		char target[PATH_MAX];
		ssize_t length = readlink(full, target, sizeof(target) - 1);
		struct seal_entry* entry;

		if (length < 0) {
			return fail(c->error, "cannot read the link %s: %s", full, strerror(errno));
		}
		target[length] = '\0';
		if (!valid_utf8(target)) {
			return fail(c->error, "%s: the link target is not valid UTF-8", full);
		}
		entry = seal_add(c->seal, relative, SEAL_SYMLINK);
		if (!entry || !(entry->target = strdup(target))) {
			return fail(c->error, "out of memory");
		}
		entry->optional = rule && rule->optional;
		return 0;
	}

	if (S_ISDIR(st.st_mode)) {
		const char* slash = strrchr(relative, '/');

		/*
		 * QUIRK: only a directory with a dot in its name is nested code; any other, such as Resources with the Info.plist
		 * of a framework in it, is a plain directory whose files are looked at one by one. Not documented. Evidence:
		 * black-box observation on macOS 26.7.3. Test: "directory without a dot" in guest-bundle-test.sh.
		 */
		if (rule && rule->nested && strchr(slash ? slash : relative, '.')) {
			struct bundle nested;
			char message[BUNDLE_ERROR_SIZE];
			int opened = bundle_open(full, &nested, message);

			if (opened < 0) {
				return fail(c->error, "%s", message);
			}
			if (opened == 0) {
				struct seal_entry* entry = seal_add(c->seal, relative, SEAL_NESTED);
				if (!entry) {
					return fail(c->error, "out of memory");
				}
				entry->optional = rule->optional;
				if (verify_code(full, c, &entry->code, c->error) != 0) {
					return -1;
				}
				return nested.versioned ? verify_other_versions(&nested, c, &entry->code, c->error) : 0;
			}
		}
		return collect_directory(c, relative);
	}

	if (!S_ISREG(st.st_mode)) {
		return fail(c->error, "%s is not a regular file, a directory or a link", full);
	}

	if (rule && rule->nested && is_macho(full)) {
		struct seal_entry* entry = seal_add(c->seal, relative, SEAL_NESTED);
		if (!entry) {
			return fail(c->error, "out of memory");
		}
		entry->optional = rule->optional;
		return verify_code(full, c, &entry->code, c->error);
	}

	struct seal_entry* entry = seal_add(c->seal, relative, SEAL_FILE);
	if (!entry) {
		return fail(c->error, "out of memory");
	}
	if (hash_file(full, entry->sha1, entry->sha256, c->error) != 0) {
		return -1;
	}
	entry->optional = rule && rule->optional;
	if (c->rules1) {
		const struct cs_rule* v1 = cs_ruleset_match(c->rules1, relative);
		entry->in_v1 = v1 && !v1->omit;
		entry->optional_v1 = v1 && v1->optional;
	}
	return 0;
}

static int collect_directory(struct collect* c, const char* relative) {
	char full[PATH_MAX];
	DIR* directory;
	struct dirent* item;
	char** names = NULL;
	size_t count = 0, capacity = 0;
	int result = -1;

	if (!join(full, c->bundle->contents, relative)) {
		return fail(c->error, "%s: the path is too long", relative);
	}
	directory = opendir(full);
	if (!directory) {
		return fail(c->error, "cannot read %s: %s", full, strerror(errno));
	}
	while ((item = readdir(directory)) != NULL) {
		if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0) {
			continue;
		}
		if (count == capacity) {
			char** grown = realloc(names, (capacity ? capacity * 2 : 16) * sizeof(*names));
			if (!grown) {
				fail(c->error, "out of memory");
				goto done;
			}
			names = grown;
			capacity = capacity ? capacity * 2 : 16;
		}
		if (!(names[count] = strdup(item->d_name))) {
			fail(c->error, "out of memory");
			goto done;
		}
		++count;
	}
	/* a fixed order, so that the same bundle seals to the same bytes */
	qsort(names, count, sizeof(*names), compare_names);

	for (size_t i = 0; i < count; ++i) {
		char child[PATH_MAX];

		if (!(relative[0] ? join(child, relative, names[i]) : join(child, names[i], ""))) {
			fail(c->error, "%s: the path is too long", names[i]);
			goto done;
		}
		/* what is written by signing, and the executable that is signed last */
		if (strcmp(child, RESOURCES_DIRECTORY) == 0 || strcmp(child, c->executable) == 0) {
			continue;
		}
		/*
		 * QUIRK: CodeResources next to Info.plist, where stapler(1) puts the notarization ticket of a bundle, is never
		 * sealed or looked at, whatever it is, as it is added to code that is already signed. Not documented. Evidence
		 * (tier 2): black-box observation on macOS 26.7.3. Test: the cases with "ticket" in guest-bundle-test.sh.
		 */
		if (strcmp(child, RESOURCES_NAME) == 0) {
			continue;
		}
		if (collect_entry(c, child) != 0) {
			goto done;
		}
	}
	result = 0;

done:
	for (size_t i = 0; i < count; ++i) {
		free(names[i]);
	}
	free(names);
	closedir(directory);
	return result;
}

/* ---- rules as property lists ---- */

static CFStringRef cf_string(const char* text) {
	return CFStringCreateWithCString(kCFAllocatorDefault, text, kCFStringEncodingUTF8);
}

static CFDataRef cf_data(const uint8_t* bytes, size_t length) {
	return CFDataCreate(kCFAllocatorDefault, bytes, (CFIndex)length);
}

static void set_value(CFMutableDictionaryRef dictionary, const char* key, CFTypeRef value) {
	CFStringRef cf_key = cf_string(key);
	CFDictionarySetValue(dictionary, cf_key, value);
	CFRelease(cf_key);
	CFRelease(value);
}

static CFMutableDictionaryRef new_dictionary(void) {
	return CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static void set_true(CFMutableDictionaryRef dictionary, const char* key) {
	CFStringRef cf_key = cf_string(key);
	CFDictionarySetValue(dictionary, cf_key, kCFBooleanTrue);
	CFRelease(cf_key);
}

static CFTypeRef rule_value(const struct cs_rule* rule) {
	if (!rule->omit && !rule->optional && !rule->nested && rule->weight == 1) {
		return CFRetain(kCFBooleanTrue);
	}
	CFMutableDictionaryRef dictionary = new_dictionary();
	if (rule->nested) {
		set_true(dictionary, "nested");
	}
	if (rule->omit) {
		set_true(dictionary, "omit");
	}
	if (rule->optional) {
		set_true(dictionary, "optional");
	}
	if (rule->weight != 1) {
		set_value(dictionary, "weight", CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &rule->weight));
	}
	return dictionary;
}

static CFDictionaryRef rules_dictionary(const struct cs_rule* rules, size_t count) {
	CFMutableDictionaryRef dictionary = new_dictionary();

	for (size_t i = 0; i < count; ++i) {
		set_value(dictionary, rules[i].pattern, rule_value(&rules[i]));
	}
	return dictionary;
}

static CFDictionaryRef build_resources(const struct seal* seal, const struct cs_rule* rules1, size_t count1, const struct cs_rule* rules2, size_t count2) {
	CFMutableDictionaryRef root = new_dictionary(), files = new_dictionary(), files2 = new_dictionary();

	for (size_t i = 0; i < seal->count; ++i) {
		const struct seal_entry* entry = &seal->entries[i];
		CFMutableDictionaryRef value = new_dictionary();

		switch (entry->kind) {
			case SEAL_FILE:
				set_value(value, "hash", cf_data(entry->sha1, sizeof(entry->sha1)));
				set_value(value, "hash2", cf_data(entry->sha256, sizeof(entry->sha256)));
				break;
			case SEAL_SYMLINK:
				set_value(value, "symlink", cf_string(entry->target));
				break;
			case SEAL_NESTED: {
				char requirement[64] = "cdhash H\"";
				for (size_t b = 0; b < 20; ++b) {
					sprintf(requirement + 9 + 2 * b, "%02x", entry->code.cdhash[0][b]);
				}
				strcat(requirement, "\"");
				set_value(value, "cdhash", cf_data(entry->code.cdhash[0], 20));
				set_value(value, "requirement", cf_string(requirement));
				if (entry->code.count > 1) {
					/* an addition to the format: the CDHash of every slice of universal code, so that none can be swapped */
					CFMutableArrayRef all = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
					for (size_t slice = 0; slice < entry->code.count; ++slice) {
						CFDataRef hash = cf_data(entry->code.cdhash[slice], 20);
						CFArrayAppendValue(all, hash);
						CFRelease(hash);
					}
					set_value(value, "cdhashes", all);
				}
				break;
			}
		}
		if (entry->optional) {
			set_true(value, "optional");
		}
		set_value(files2, entry->path, value);

		if (entry->kind == SEAL_FILE && entry->in_v1) {
			if (entry->optional_v1) {
				CFMutableDictionaryRef optional = new_dictionary();
				set_value(optional, "hash", cf_data(entry->sha1, sizeof(entry->sha1)));
				set_true(optional, "optional");
				set_value(files, entry->path, optional);
			} else {
				set_value(files, entry->path, cf_data(entry->sha1, sizeof(entry->sha1)));
			}
		}
	}
	set_value(root, "files", files);
	set_value(root, "files2", files2);
	set_value(root, "rules", rules_dictionary(rules1, count1));
	set_value(root, "rules2", rules_dictionary(rules2, count2));
	return root;
}

/* ---- sealing ---- */

/* the XML of the CodeResources file for what was collected, and its SHA-256 */
static int render_resources(CFDictionaryRef resources, struct adhoc_buffer* out, uint8_t hash[32], char error[BUNDLE_ERROR_SIZE]) {
	CFDataRef xml = CFPropertyListCreateData(kCFAllocatorDefault, resources, kCFPropertyListXMLFormat_v1_0, 0, NULL);

	if (!xml) {
		return fail(error, "cannot write the resources property list");
	}
	out->length = (size_t)CFDataGetLength(xml);
	out->data = malloc(out->length ? out->length : 1);
	if (!out->data) {
		CFRelease(xml);
		return fail(error, "out of memory");
	}
	memcpy(out->data, CFDataGetBytePtr(xml), out->length);
	CC_SHA256(out->data, (CC_LONG)out->length, hash);
	CFRelease(xml);
	return 0;
}

int bundle_write_resources(const struct bundle* bundle, const struct adhoc_buffer* resources, char error[BUNDLE_ERROR_SIZE]) {
	char directory[PATH_MAX], temp[PATH_MAX];
	int fd;

	if (!join(directory, bundle->contents, RESOURCES_DIRECTORY) || snprintf(temp, sizeof(temp), "%s/." RESOURCES_NAME ".XXXXXX", directory) >= (int)sizeof(temp)) {
		return fail(error, "%s: the path is too long", bundle->root);
	}
	if (mkdir(directory, 0755) != 0 && errno != EEXIST) {
		return fail(error, "cannot create %s: %s", directory, strerror(errno));
	}
	fd = mkstemp(temp);
	if (fd < 0) {
		return fail(error, "cannot create a file in %s: %s", directory, strerror(errno));
	}
	size_t done = 0;
	while (done < resources->length) {
		ssize_t n = write(fd, resources->data + done, resources->length - done);
		if (n < 0 && errno == EINTR) {
			continue;
		}
		if (n <= 0) {
			break;
		}
		done += (size_t)n;
	}
	if (done != resources->length || fchmod(fd, 0644) != 0) {
		fail(error, "cannot write %s: %s", bundle->resources_file, strerror(errno));
		close(fd);
		unlink(temp);
		return -1;
	}
	if (close(fd) != 0 || rename(temp, bundle->resources_file) != 0) {
		fail(error, "cannot write %s: %s", bundle->resources_file, strerror(errno));
		unlink(temp);
		return -1;
	}
	return 0;
}

static const char* executable_relative(const struct bundle* bundle) {
	return bundle->executable + strlen(bundle->contents) + 1;
}

/* the target of the link at @p path, without a "./" that it starts with */
static bool link_target(const char* path, char target[PATH_MAX]) {
	ssize_t length = readlink(path, target, PATH_MAX - 1);

	if (length <= 0) {
		return false;
	}
	target[length] = '\0';
	if (strncmp(target, "./", 2) == 0) {
		memmove(target, target + 2, (size_t)length - 1);
	}
	return true;
}

/*
 * A framework with versions holds the directory Versions and links to what has the same name in the current version.
 * Versions holds the versions and the link Current to one of them. Anything else would be outside what is sealed.
 *
 * QUIRK: the links have to have exactly these targets, which need not exist, and a .DS_Store file is let through in both
 * directories. Not documented. Evidence: black-box observation on macOS 26.7.3. Test: the cases with "in the framework",
 * "Current" and ".DS_Store" in guest-bundle-test.sh.
 */
static int check_framework_root(const struct bundle* bundle, char error[BUNDLE_ERROR_SIZE]) {
	char versions[PATH_MAX], current[PATH_MAX];

	if (!link_target(bundle->contents, current) || current[0] == '.' || strchr(current, '/') || !join(versions, bundle->root, "Versions")) {
		return fail(error, "unsealed contents present in the root directory of an embedded framework: Versions/Current");
	}
	for (int in_versions = 0; in_versions < 2; ++in_versions) {
		const char* path = in_versions ? versions : bundle->root;
		DIR* directory = opendir(path);
		struct dirent* item;
		int result = 0;

		if (!directory) {
			return fail(error, "cannot read %s: %s", path, strerror(errno));
		}
		while (result == 0 && (item = readdir(directory)) != NULL) {
			const char* name = item->d_name;
			char child[PATH_MAX], target[PATH_MAX], by_link[PATH_MAX], by_name[PATH_MAX];
			struct stat st;
			bool expected = false;

			if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
				continue;
			}
			if (!join(child, path, name) || lstat(child, &st) != 0) {
				result = fail(error, "cannot look at %s in %s", name, path);
				break;
			}
			if (S_ISDIR(st.st_mode)) {
				expected = in_versions || strcmp(name, "Versions") == 0;
			} else if (S_ISREG(st.st_mode)) {
				expected = strcmp(name, ".DS_Store") == 0;
			} else if (in_versions) {
				expected = strcmp(name, "Current") == 0;
			} else if (link_target(child, target)) {
				snprintf(by_link, sizeof(by_link), "Versions/Current/%s", name);
				snprintf(by_name, sizeof(by_name), "Versions/%s/%s", current, name);
				expected = strcmp(target, by_link) == 0 || strcmp(target, by_name) == 0;
			}
			if (!expected) {
				result = fail(error, "unsealed contents present in the root directory of an embedded framework: %s%s", in_versions ? "Versions/" : "", name);
			}
		}
		closedir(directory);
		if (result != 0) {
			return result;
		}
	}
	return 0;
}

/* a macOS bundle holds nothing but Contents: anything else would be outside what is sealed */
static int check_root(const struct bundle* bundle, char error[BUNDLE_ERROR_SIZE]) {
	DIR* directory;
	struct dirent* item;
	int result = 0;

	char contents[PATH_MAX];
	struct stat st;

	if (bundle->versioned) {
		return check_framework_root(bundle, error);
	}
	if (!bundle->macos_layout) {
		return 0;
	}
	/* Contents has to be a directory of the bundle, not a link out of it */
	if (!join(contents, bundle->root, "Contents") || lstat(contents, &st) != 0 || !S_ISDIR(st.st_mode)) {
		return fail(error, "%s: Contents is not a directory", bundle->root);
	}
	directory = opendir(bundle->root);
	if (!directory) {
		return fail(error, "cannot read %s: %s", bundle->root, strerror(errno));
	}
	while (result == 0 && (item = readdir(directory)) != NULL) {
		if (strcmp(item->d_name, ".") != 0 && strcmp(item->d_name, "..") != 0 && strcmp(item->d_name, "Contents") != 0) {
			result = fail(error, "unsealed contents present in the bundle root: %s", item->d_name);
		}
	}
	closedir(directory);
	return result;
}

int bundle_seal(const struct bundle* bundle, struct adhoc_buffer* out, uint8_t resources_hash[32], char error[BUNDLE_ERROR_SIZE]) {
	char probe[PATH_MAX];
	struct stat st;
	/* a macOS bundle can have a Resources directory, and so does any other that has one */
	bool with_resources = bundle->macos_layout || (join(probe, bundle->contents, "Resources") && stat(probe, &st) == 0);
	const struct cs_rule* rules1 = with_resources ? cs_rules_v1 : cs_rules_v1_flat;
	const struct cs_rule* rules2 = with_resources ? cs_rules_v2 : cs_rules_v2_flat;
	size_t count1 = with_resources ? cs_rules_v1_count : cs_rules_v1_flat_count;
	size_t count2 = with_resources ? cs_rules_v2_count : cs_rules_v2_flat_count;
	struct cs_ruleset set1, set2;
	struct seal seal = { 0 };
	int result = -1;

	if (check_root(bundle, error) != 0) {
		return -1;
	}
	if (cs_ruleset_open(&set1, rules1, count1) != 0 || cs_ruleset_open(&set2, rules2, count2) != 0) {
		return fail(error, "a resource rule does not compile");
	}
	struct collect c = { bundle, &set2, &set1, executable_relative(bundle), NULL, false, &seal, error };
	if (collect_directory(&c, "") == 0) {
		CFDictionaryRef resources = build_resources(&seal, rules1, count1, rules2, count2);
		result = render_resources(resources, out, resources_hash, error);
		CFRelease(resources);
	}
	seal_free(&seal);
	cs_ruleset_close(&set1);
	cs_ruleset_close(&set2);
	return result;
}

/* ---- verifying ---- */

/* the rules of a "rules2" dictionary: patterns are kept in @p patterns for as long as the rules are used */
static struct cs_rule* parse_rules(CFDictionaryRef rules, char*** patterns, size_t* count, char error[BUNDLE_ERROR_SIZE]) {
	CFIndex n = CFDictionaryGetCount(rules);
	const void** keys = calloc((size_t)n + 1, sizeof(*keys));
	const void** values = calloc((size_t)n + 1, sizeof(*values));
	struct cs_rule* parsed = calloc((size_t)n + 1, sizeof(*parsed));
	*patterns = calloc((size_t)n + 1, sizeof(**patterns));

	if (!keys || !values || !parsed || !*patterns) {
		fail(error, "out of memory");
		goto bad;
	}
	CFDictionaryGetKeysAndValues(rules, keys, values);
	for (CFIndex i = 0; i < n; ++i) {
		char text[1024];
		if (CFGetTypeID(keys[i]) != CFStringGetTypeID() || !CFStringGetCString(keys[i], text, sizeof(text), kCFStringEncodingUTF8)) {
			fail(error, "a rule has a bad pattern");
			goto bad;
		}
		(*patterns)[i] = strdup(text);
		if (!(*patterns)[i]) {
			fail(error, "out of memory");
			goto bad;
		}
		parsed[i].pattern = (*patterns)[i];
		parsed[i].weight = 1;
		if (CFGetTypeID(values[i]) == CFDictionaryGetTypeID()) {
			CFDictionaryRef flags = values[i];
			struct { const char* name; bool* flag; } booleans[] = { { "omit", &parsed[i].omit }, { "optional", &parsed[i].optional }, { "nested", &parsed[i].nested } };
			for (size_t f = 0; f < 3; ++f) {
				CFStringRef name = cf_string(booleans[f].name);
				CFTypeRef flag = CFDictionaryGetValue(flags, name);
				*booleans[f].flag = flag && CFGetTypeID(flag) == CFBooleanGetTypeID() && CFBooleanGetValue(flag);
				CFRelease(name);
			}
			CFStringRef weight_key = cf_string("weight");
			CFTypeRef weight = CFDictionaryGetValue(flags, weight_key);
			if (weight && CFGetTypeID(weight) == CFNumberGetTypeID()) {
				CFNumberGetValue(weight, kCFNumberDoubleType, &parsed[i].weight);
			}
			CFRelease(weight_key);
		} else if (CFGetTypeID(values[i]) == CFBooleanGetTypeID() && !CFBooleanGetValue(values[i])) {
			/* "false" turns the pattern off */
			parsed[i].omit = true;
			parsed[i].weight = 0;
		}
	}
	*count = (size_t)n;
	free(keys);
	free(values);
	return parsed;

bad:
	for (CFIndex i = 0; *patterns && i < n; ++i) {
		free((*patterns)[i]);
	}
	free(keys);
	free(values);
	free(parsed);
	free(*patterns);
	*patterns = NULL;
	return NULL;
}

static CFDictionaryRef dictionary_in(CFDictionaryRef dictionary, const char* key) {
	CFStringRef cf_key = cf_string(key);
	CFTypeRef value = CFDictionaryGetValue(dictionary, cf_key);

	CFRelease(cf_key);
	return value && CFGetTypeID(value) == CFDictionaryGetTypeID() ? value : NULL;
}

static bool data_equals(CFTypeRef value, const uint8_t* bytes, size_t length) {
	return value && CFGetTypeID(value) == CFDataGetTypeID() && (size_t)CFDataGetLength(value) == length && memcmp(CFDataGetBytePtr(value), bytes, length) == 0;
}

static CFTypeRef value_of(CFDictionaryRef dictionary, const char* key) {
	CFStringRef cf_key = cf_string(key);
	CFTypeRef value = CFDictionaryGetValue(dictionary, cf_key);

	CFRelease(cf_key);
	return value;
}

/*
 * Nested code against an entry as the signing tool of the platform writes it: every slice has to satisfy the requirement, and
 * the CDHash is that of one of the slices. macOS looks at the requirement only; a CDHash of other code is refused here too.
 */
static bool nested_code_matches(const struct bundle* bundle, CFDictionaryRef stored, const struct seal_entry* now) {
	CFTypeRef cdhash = value_of(stored, "cdhash"), text = value_of(stored, "requirement");
	SecRequirementRef requirement = NULL;
	char path[PATH_MAX];
	bool known = false, satisfied;

	for (size_t slice = 0; slice < now->code.count && !known; ++slice) {
		known = data_equals(cdhash, now->code.cdhash[slice], 20);
	}
	if (!known || !text || CFGetTypeID(text) != CFStringGetTypeID() || !join(path, bundle->contents, now->path) ||
	    SecRequirementCreateWithString(text, kSecCSDefaultFlags, &requirement) != errSecSuccess) {
		return false;
	}
	satisfied = certificate_test_requirement(path, requirement) == 1;
	CFRelease(requirement);
	return satisfied;
}

/* one sealed entry against what @p bundle holds now */
static bool entry_matches(const struct bundle* bundle, CFDictionaryRef stored, const struct seal_entry* now) {
	switch (now->kind) {
		case SEAL_FILE:
			return data_equals(value_of(stored, "hash2"), now->sha256, sizeof(now->sha256));
		case SEAL_SYMLINK: {
			char target[PATH_MAX];
			CFTypeRef link = value_of(stored, "symlink");
			return link && CFGetTypeID(link) == CFStringGetTypeID() && CFStringGetCString(link, target, sizeof(target), kCFStringEncodingUTF8) && strcmp(target, now->target) == 0;
		}
		case SEAL_NESTED: {
			CFTypeRef all = value_of(stored, "cdhashes");

			if (!all) {
				return nested_code_matches(bundle, stored, now);
			}
			if (!data_equals(value_of(stored, "cdhash"), now->code.cdhash[0], 20)) {
				return false;
			}
			if (CFGetTypeID(all) != CFArrayGetTypeID() || (size_t)CFArrayGetCount(all) != now->code.count) {
				return false;
			}
			for (size_t slice = 0; slice < now->code.count; ++slice) {
				if (!data_equals(CFArrayGetValueAtIndex(all, (CFIndex)slice), now->code.cdhash[slice], 20)) {
					return false;
				}
			}
			return true;
		}
	}
	return false;
}

/*
 * whether the link @p relative leads to something that is sealed, in this bundle or in the code it is nested in: codesign(1)
 * documents this for --strict. The rules of the innermost bundle that holds the destination tell whether it is sealed.
 *
 * QUIRK: an absolute target below /System or /Library is accepted, any other is not. Not documented. Evidence: black-box
 * observation on macOS 26.7.3. Test: the cases with "link out of the framework" and "link that may be there" in guest-bundle-test.sh.
 */
static bool link_destination_sealed(const struct collect* c, const char* relative, const char* target) {
	char path[PATH_MAX], destination[PATH_MAX], contents[PATH_MAX];

	if (!join(path, c->bundle->contents, relative) || !realpath(path, destination)) {
		return false;
	}
	if (target[0] == '/') {
		return strncmp(destination, "/System/", 8) == 0 || strncmp(destination, "/Library/", 9) == 0;
	}
	for (; c && realpath(c->bundle->contents, contents); c = c->outer) {
		size_t length = strlen(contents), end = 0;
		char* inside = destination + length;

		if (strncmp(destination, contents, length) != 0 || (*inside != '/' && *inside != '\0')) {
			continue;
		}
		inside += *inside == '/';
		/* what is in an omitted directory is not sealed either */
		for (;;) {
			end += strcspn(inside + end, "/");
			char next = inside[end];
			inside[end] = '\0';
			const struct cs_rule* rule = cs_ruleset_match(c->rules2, inside);
			if ((rule && rule->omit) || strcmp(inside, RESOURCES_DIRECTORY) == 0) {
				return false;
			}
			if (next == '\0') {
				return true;
			}
			inside[end++] = next;
		}
	}
	return false;
}

int bundle_verify(const struct bundle* bundle, const struct collect* outer, const uint8_t resources_hash[32], char error[BUNDLE_ERROR_SIZE]) {
	struct adhoc_buffer file = { 0 };
	struct stat st;
	uint8_t digest[CC_SHA256_DIGEST_LENGTH];
	CFDictionaryRef resources, stored_files, stored_rules;
	char** patterns = NULL;
	struct cs_rule* rules = NULL;
	size_t rule_count = 0;
	struct cs_ruleset set;
	struct seal seal = { 0 };
	bool have_set = false;
	int result = -1;

	if (check_root(bundle, error) != 0) {
		return -1;
	}
	if (adhoc_read_file(bundle->resources_file, &file, &st) != 0) {
		return fail(error, "the resources of %s are not sealed (no CodeResources)", bundle->root);
	}
	CC_SHA256(file.data, (CC_LONG)file.length, digest);
	if (memcmp(digest, resources_hash, sizeof(digest)) != 0) {
		free(file.data);
		return fail(error, "CodeResources was modified");
	}
	CFDataRef data = CFDataCreate(kCFAllocatorDefault, file.data, (CFIndex)file.length);
	free(file.data);
	resources = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(data);
	if (!resources || CFGetTypeID(resources) != CFDictionaryGetTypeID() || !(stored_files = dictionary_in(resources, "files2")) ||
	    !(stored_rules = dictionary_in(resources, "rules2"))) {
		if (resources) {
			CFRelease(resources);
		}
		return fail(error, "CodeResources has no files2 and rules2");
	}

	rules = parse_rules(stored_rules, &patterns, &rule_count, error);
	if (!rules) {
		goto done;
	}
	if (cs_ruleset_open(&set, rules, rule_count) != 0) {
		fail(error, "a resource rule of CodeResources does not compile");
		goto done;
	}
	have_set = true;

	struct collect c = { bundle, &set, NULL, executable_relative(bundle), outer, !outer || outer->check_links, &seal, error };
	if (collect_directory(&c, "") != 0) {
		goto done;
	}

	/* every file that is there is sealed and unchanged ... */
	for (size_t i = 0; i < seal.count; ++i) {
		CFStringRef key = cf_string(seal.entries[i].path);
		CFTypeRef entry = CFDictionaryGetValue(stored_files, key);

		CFRelease(key);
		if (!entry || CFGetTypeID(entry) != CFDictionaryGetTypeID()) {
			fail(error, "file added: %s", seal.entries[i].path);
			goto done;
		}
		if (!entry_matches(bundle, entry, &seal.entries[i])) {
			fail(error, "file modified: %s", seal.entries[i].path);
			goto done;
		}
	}
	/* ... and every sealed file is there, unless it is optional */
	CFIndex count = CFDictionaryGetCount(stored_files);
	const void** keys = calloc((size_t)count + 1, sizeof(*keys));
	const void** values = calloc((size_t)count + 1, sizeof(*values));
	if (!keys || !values) {
		free(keys);
		free(values);
		fail(error, "out of memory");
		goto done;
	}
	CFDictionaryGetKeysAndValues(stored_files, keys, values);
	result = 0;
	for (CFIndex i = 0; i < count && result == 0; ++i) {
		char path[PATH_MAX];
		bool found = false;

		if (!CFStringGetCString(keys[i], path, sizeof(path), kCFStringEncodingUTF8)) {
			fail(error, "CodeResources has a bad path");
			result = -1;
			break;
		}
		for (size_t s = 0; s < seal.count && !found; ++s) {
			found = strcmp(seal.entries[s].path, path) == 0;
		}
		CFTypeRef optional = CFGetTypeID(values[i]) == CFDictionaryGetTypeID() ? value_of(values[i], "optional") : NULL;
		if (!found && !(optional && CFGetTypeID(optional) == CFBooleanGetTypeID() && CFBooleanGetValue(optional))) {
			fail(error, "file missing: %s", path);
			result = -1;
		}
	}
	free(keys);
	free(values);
	for (size_t i = 0; c.check_links && i < seal.count && result == 0; ++i) {
		const struct seal_entry* entry = &seal.entries[i];

		if (entry->kind == SEAL_SYMLINK && !link_destination_sealed(&c, entry->path, entry->target)) {
			result = fail(error, "invalid destination for symbolic link in bundle: %s", entry->path);
		}
	}

done:
	seal_free(&seal);
	if (have_set) {
		cs_ruleset_close(&set);
	}
	for (size_t i = 0; patterns && i < rule_count; ++i) {
		free(patterns[i]);
	}
	free(patterns);
	free(rules);
	CFRelease(resources);
	return result;
}
