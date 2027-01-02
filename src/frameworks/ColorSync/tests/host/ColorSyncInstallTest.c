// Copyright (C) 2027 Lubos Dolezel
#include <ColorSync/ColorSync.h>
#include <assert.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char* userRoot;
static const char* computerRoot;

char* __real_getenv(const char* name);
int __real_open(const char* name, int flags, ...);

char* __wrap_getenv(const char* name)
{
	// Keep the real user's settings outside this test.
	return userRoot && !strcmp(name, "HOME") ? (char*)userRoot : __real_getenv(name);
}

int __wrap_open(const char* name, int flags, ...)
{
	if (computerRoot && !strcmp(name, "/"))
		name = computerRoot;
	if (flags & O_CREAT)
	{
		va_list args;
		va_start(args, flags);
		mode_t mode = (mode_t)va_arg(args, int);
		va_end(args);
		return __real_open(name, flags, mode);
	}
	return __real_open(name, flags);
}

struct Search
{
	CFURLRef url;
	ColorSyncMD5 digest;
	bool found;
};

static bool profileInfo(CFDictionaryRef info, void* context)
{
	struct Search* search = context;
	CFURLRef url = CFDictionaryGetValue(info, kColorSyncProfileURL);
	if (!url || !CFEqual(url, search->url))
		return true;
	CFDataRef digest = CFDictionaryGetValue(info, kColorSyncProfileMD5Digest);
	assert(digest && CFDataGetLength(digest) == 16);
	assert(!memcmp(CFDataGetBytePtr(digest), search->digest.digest, 16));
	search->found = true;
	return false;
}

static void install(ColorSyncProfileRef source, const char* folder, CFStringRef domain, bool iterate)
{
	char path[PATH_MAX];
	int n = snprintf(path, sizeof path, "%s/Library/ColorSync/Profiles/Fixture/profile.icc", folder);
	assert(n > 0 && (size_t)n < sizeof path);
	ColorSyncMutableProfileRef profile = ColorSyncProfileCreateMutableCopy(source);
	assert(profile);
	CFErrorRef error = NULL;
	assert(!ColorSyncProfileInstall(profile, domain, CFSTR("Fixture/../escape.icc"), &error));
	assert(error);
	CFRelease(error);
	error = NULL;
	assert(ColorSyncProfileInstall(profile, domain, CFSTR("Fixture/profile"), &error));
	assert(!error);
	assert(!ColorSyncProfileInstall(profile, domain, CFSTR("Fixture/profile"), &error));
	assert(error);
	CFRelease(error);
	error = NULL;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const uint8_t*)path, n, false);
	assert(url);
	const void* verifyKey = kColorSyncDoNotValidateProfiles, *verifyValue = kCFBooleanFalse;
	CFDictionaryRef options = CFDictionaryCreate(NULL, &verifyKey, &verifyValue, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	ColorSyncProfileRef installed = ColorSyncProfileCreateWithURLAndOptions(url, options, &error);
	CFRelease(options);
	assert(installed && !error);
	struct Search search = { .url = url, .digest = ColorSyncProfileGetMD5(profile) };
	ColorSyncMD5 fromFile = ColorSyncProfileGetMD5(installed);
	assert(!memcmp(fromFile.digest, search.digest.digest, 16));
	if (iterate)
	{
		uint32_t seed;
		ColorSyncIterateInstalledProfiles(profileInfo, &seed, &search, &error);
		assert(search.found && !error);
	}
	assert(ColorSyncProfileUninstall(profile, &error));
	assert(!error && !ColorSyncProfileCreateWithURL(url, NULL));
	assert(!ColorSyncProfileUninstall(profile, &error));
	assert(error);
	CFRelease(error);
	CFRelease(installed);
	CFRelease(url);
	CFRelease(profile);

	for (unsigned i = 0; i < 4; i++)
	{
		char* end = strrchr(path, '/');
		assert(end);
		*end = 0;
		assert(rmdir(path) == 0);
	}
}

int main(int argc, char** argv)
{
	assert(argc == 2);
	char root[PATH_MAX];
	int n = snprintf(root, sizeof root, "%s/profile-repository.XXXXXX", argv[1]);
	assert(n > 0 && (size_t)n < sizeof root && mkdtemp(root));
	ColorSyncProfileRef source = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	assert(source);
	userRoot = root;
	install(source, root, kColorSyncProfileUserDomain, true);
	userRoot = NULL;
	computerRoot = root;
	install(source, root, kColorSyncProfileComputerDomain, false);
	computerRoot = NULL;
	assert(rmdir(root) == 0);
	CFRelease(source);
	puts("Profile installation, iteration, scope, collision and removal passed");
	return 0;
}
