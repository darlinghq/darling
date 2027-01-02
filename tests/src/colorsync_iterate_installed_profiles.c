// Copyright (C) 2026 Darling developers
//
// ColorSyncIterateInstalledProfiles() and ColorSyncIterateInstalledProfilesWithOptions() call a callback with a
// dictionary for each installed profile, and a callback that returns false stops the iteration (the public ColorSyncProfile.h
// of the MacOSX SDK; https://developer.apple.com/documentation/colorsync/1814951-colorsynciterateinstalledprofile).
// The profiles are hand-built from the layout in ICC.1:2022, 7.2 and 7.3 (128-byte header with the 'acsp' signature, a tag
// count, 12-byte tag table entries and a textDescriptionType 'desc' tag, ICC.1:2001-04, 6.5.17), so they hold no vendor
// data. They are put in the user's profile folder, which is under HOME: the test sets HOME to a temp folder in its working
// directory (the API takes no folder). What this checks, besides the keys and values of each dictionary: a minimal .icc and a
// minimal .icm in a subfolder are listed, a file that is not a profile, and a file with another extension, are not; the callback
// returning false stops the iteration; a NULL callback is accepted; the seed changes when a profile is added; both functions
// list the same profiles; the error is left NULL.
#include <ColorSync/ColorSync.h>
#include <CoreFoundation/CoreFoundation.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(2);
}

static void put32(uint8_t* p, uint32_t v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

// One tag, 'desc' (textDescriptionType, ASCII part only), right after the tag table.
static size_t buildProfile(uint8_t* out, const char* signature, const char* description)
{
	const uint32_t tableEnd = 128 + 4 + 12;
	const uint32_t descLength = 12 + (uint32_t) strlen(description) + 1 + 4 + 4 + 2 + 1 + 67;
	memset(out, 0, tableEnd + descLength);
	put32(out, tableEnd + descLength);
	memcpy(out + 12, "mntr", 4);
	memcpy(out + 16, "RGB ", 4);
	memcpy(out + 20, "XYZ ", 4);
	memcpy(out + 36, signature, 4);
	put32(out + 128, 1);
	memcpy(out + 132, "desc", 4);
	put32(out + 136, tableEnd);
	put32(out + 140, descLength);
	memcpy(out + tableEnd, "desc", 4);
	put32(out + tableEnd + 8, (uint32_t) strlen(description) + 1);
	strcpy((char*) out + tableEnd + 12, description);
	return tableEnd + descLength;
}

static void writeProfile(const char* path, const char* signature, const char* description)
{
	uint8_t bytes[512];
	const size_t length = buildProfile(bytes, signature, description);
	FILE* f = fopen(path, "wb");
	CHECK(f != NULL);
	if (f)
	{
		fwrite(bytes, 1, length, f);
		fclose(f);
	}
}

struct seen
{
	int total, ours, keysComplete;
	int sawFirst, sawSecond, sawLinked, sawHidden;
	int stopAfter; // callbacks to run before returning false, or 0 to never stop
	char root[256];
};

static bool collect(CFDictionaryRef info, void* userInfo)
{
	struct seen* seen = userInfo;
	seen->total++;
	CFURLRef url = CFDictionaryGetValue(info, kColorSyncProfileURL);
	char path[1024] = "";
	if (url)
		CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof path);
	if (strncmp(path, seen->root, strlen(seen->root)) == 0)
	{
		seen->ours++;
		CFStringRef description = CFDictionaryGetValue(info, kColorSyncProfileDescription);
		if (description && CFStringCompare(description, CFSTR("First test profile"), 0) == kCFCompareEqualTo)
			seen->sawFirst++;
		if (description && CFStringCompare(description, CFSTR("Second test profile"), 0) == kCFCompareEqualTo)
			seen->sawSecond++;
		if (description && CFStringCompare(description, CFSTR("Linked file profile"), 0) == kCFCompareEqualTo)
			seen->sawLinked++;
		if (description && CFStringCompare(description, CFSTR("Hidden behind a folder link"), 0) == kCFCompareEqualTo)
			seen->sawHidden++;
		CFTypeRef prof = CFDictionaryGetValue(info, kColorSyncProfile);
		CFDataRef header = CFDictionaryGetValue(info, kColorSyncProfileHeader);
		CFStringRef class = CFDictionaryGetValue(info, kColorSyncProfileClass);
		CFStringRef space = CFDictionaryGetValue(info, kColorSyncProfileColorSpace);
		CFStringRef pcs = CFDictionaryGetValue(info, kColorSyncProfilePCS);
		CFDataRef digest = CFDictionaryGetValue(info, kColorSyncProfileMD5Digest);
		CFBooleanRef valid = CFDictionaryGetValue(info, kColorSyncProfileIsValid);
		if (prof && CFGetTypeID(prof) == ColorSyncProfileGetTypeID() && header && CFDataGetLength(header) == 128 &&
			class && CFStringCompare(class, CFSTR("mntr"), 0) == kCFCompareEqualTo &&
			space && CFStringCompare(space, CFSTR("RGB "), 0) == kCFCompareEqualTo &&
			pcs && CFStringCompare(pcs, CFSTR("XYZ "), 0) == kCFCompareEqualTo &&
			digest && CFDataGetLength(digest) == 16 && valid == kCFBooleanTrue)
			seen->keysComplete++;
	}
	return !(seen->stopAfter && seen->total >= seen->stopAfter);
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	alarm(60);

	char cwd[256], root[512];
	CHECK(getcwd(cwd, sizeof cwd) != NULL);
	snprintf(root, sizeof root, "%s/colorsync-iterate-XXXXXX", cwd);
	if (!mkdtemp(root))
	{
		printf("FAIL: mkdtemp\n");
		return 1;
	}
	char folder[600], sub[700], path[800];
	snprintf(folder, sizeof folder, "%s/Library/ColorSync/Profiles", root);
	snprintf(sub, sizeof sub, "%s/sub", folder);
	snprintf(path, sizeof path, "%s/Library", root); mkdir(path, 0755);
	snprintf(path, sizeof path, "%s/Library/ColorSync", root); mkdir(path, 0755);
	mkdir(folder, 0755);
	mkdir(sub, 0755);
	CHECK(setenv("HOME", root, 1) == 0);

	snprintf(path, sizeof path, "%s/first.icc", folder);
	writeProfile(path, "acsp", "First test profile");
	snprintf(path, sizeof path, "%s/second.ICM", sub);
	writeProfile(path, "acsp", "Second test profile");
	// A link to a profile file is listed; a link to a folder is not entered.
	char outside[600];
	snprintf(outside, sizeof outside, "%s/outside", root);
	mkdir(outside, 0755);
	snprintf(path, sizeof path, "%s/real.icc", outside);
	writeProfile(path, "acsp", "Linked file profile");
	char target[800];
	snprintf(target, sizeof target, "%s/hidden.icc", outside);
	writeProfile(target, "acsp", "Hidden behind a folder link");
	snprintf(target, sizeof target, "%s/filelink.icc", folder);
	CHECK(symlink(path, target) == 0);
	snprintf(target, sizeof target, "%s/dirlink", folder);
	CHECK(symlink(outside, target) == 0);
	snprintf(path, sizeof path, "%s/broken.icc", folder);
	writeProfile(path, "xxxx", "Not a profile");
	snprintf(path, sizeof path, "%s/other.txt", folder);
	writeProfile(path, "acsp", "Wrong extension");

	struct seen seen;
	memset(&seen, 0, sizeof seen);
	strncpy(seen.root, root, sizeof seen.root - 1);
	uint32_t seedBefore = 0, seedAfter = 0;
	CFErrorRef error = (CFErrorRef) 1;
	ColorSyncIterateInstalledProfiles(collect, &seedBefore, &seen, &error);
	CHECK(error == NULL);
	CHECK(seen.ours == 3);
	CHECK(seen.sawFirst == 1 && seen.sawSecond == 1 && seen.sawLinked == 1);
	CHECK(seen.sawHidden == 0);
	CHECK(seen.keysComplete == 3);

	// The options variant lists the same profiles.
	struct seen again = seen;
	again.total = again.ours = again.keysComplete = again.sawFirst = again.sawSecond = again.sawLinked = again.sawHidden = 0;
	CFDictionaryRef options = CFDictionaryCreate(NULL, (const void**) &kColorSyncWaitForCacheReply, (const void**) &kCFBooleanTrue, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	error = (CFErrorRef) 1;
	ColorSyncIterateInstalledProfilesWithOptions(collect, &seedAfter, &again, options, &error);
	CFRelease(options);
	CHECK(error == NULL);
	CHECK(again.ours == 3 && again.total == seen.total);
	CHECK(seedAfter == seedBefore);

	// Returning false stops the iteration after that profile.
	struct seen stopped = seen;
	stopped.total = stopped.ours = stopped.keysComplete = stopped.sawFirst = stopped.sawSecond = stopped.sawLinked = stopped.sawHidden = 0;
	stopped.stopAfter = 1;
	ColorSyncIterateInstalledProfiles(collect, NULL, &stopped, NULL);
	CHECK(stopped.total == 1);

	// A NULL callback is accepted, and a profile added later changes the seed.
	snprintf(path, sizeof path, "%s/third.icc", folder);
	writeProfile(path, "acsp", "Third test profile");
	ColorSyncIterateInstalledProfiles(NULL, &seedAfter, NULL, NULL);
	CHECK(seedAfter != seedBefore);

	const char* files[] = { "first.icc", "filelink.icc", "dirlink", "broken.icc", "other.txt", "third.icc" };
	for (size_t i = 0; i < sizeof files / sizeof files[0]; i++)
	{
		snprintf(path, sizeof path, "%s/%s", folder, files[i]);
		unlink(path);
	}
	snprintf(path, sizeof path, "%s/real.icc", outside);
	unlink(path);
	snprintf(path, sizeof path, "%s/hidden.icc", outside);
	unlink(path);
	rmdir(outside);
	snprintf(path, sizeof path, "%s/second.ICM", sub);
	unlink(path);
	rmdir(sub);
	rmdir(folder);
	snprintf(path, sizeof path, "%s/Library/ColorSync", root); rmdir(path);
	snprintf(path, sizeof path, "%s/Library", root); rmdir(path);
	rmdir(root);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
