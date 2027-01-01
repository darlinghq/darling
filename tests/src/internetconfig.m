// Copyright (C) 2026 Lubos Dolezel
//
// Internet Config (InternetConfig.h): instances, preferences, permissions and seeds, the file mappings database,
// ICParseURL and ICLaunchURL. Expected values follow the header's contract and black-box observation on macOS 26.7.3
// and Mac OS X 10.14.4. ICLaunchURL is checked with a throw-away application registered for a scheme of its own,
// which records the URL it receives; no browser is started and nothing goes on the network.
#import <Cocoa/Cocoa.h>
#import <ApplicationServices/ApplicationServices.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define APP_ID @"org.darlinghq.test.internetconfig"
#define LOG_PATH "/tmp/org.darlinghq.test.internetconfig.log"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define CHECK_ERR(expr, expected) do { OSStatus err_ = (expr); if (err_ != (expected)) { \
	printf("FAIL %d: %s = %d, expected %d\n", __LINE__, #expr, (int)err_, (int)(expected)); failures++; } } while (0)

static void appendLog(const char *line)
{
	FILE *f = fopen(LOG_PATH, "a");
	if (f != NULL) {
		fprintf(f, "%s\n", line);
		fclose(f);
	}
}

@interface Handler : NSObject <NSApplicationDelegate>
@end

@implementation Handler
- (void)applicationWillFinishLaunching:(NSNotification *)n
{
	[[NSAppleEventManager sharedAppleEventManager] setEventHandler:self andSelector:@selector(getURL:withReplyEvent:)
		forEventClass:'GURL' andEventID:'GURL'];
}
- (void)getURL:(NSAppleEventDescriptor *)event withReplyEvent:(NSAppleEventDescriptor *)reply
{
	appendLog([[NSString stringWithFormat:@"URL %@", [[event paramDescriptorForKeyword:'----'] stringValue]] UTF8String]);
}
@end

static int runHandler(void)
{
	@autoreleasepool {
		char line[32];
		snprintf(line, sizeof line, "pid %d", (int)getpid());
		appendLog(line);
		NSApplication *app = [NSApplication sharedApplication];
		[app setActivationPolicy:NSApplicationActivationPolicyAccessory];
		[app setDelegate:[[Handler alloc] init]];
		[app run];
	}
	return 0;
}

static NSString *readLog(void)
{
	NSString *s = [NSString stringWithContentsOfFile:@LOG_PATH encoding:NSUTF8StringEncoding error:NULL];
	return s != nil ? s : @"";
}

static void checkParse(ICInstance ic, ConstStr255Param hint, const char *text, long start, long end, OSStatus expected,
	long expectedStart, long expectedEnd, const char *url, int line)
{
	Handle h = NewHandle(0);
	long s = start, e = end;
	OSStatus err = ICParseURL(ic, hint, text, strlen(text), &s, &e, h);
	int good = err == expected && s == expectedStart && e == expectedEnd
		&& (expected != noErr || (GetHandleSize(h) == (long)strlen(url) && memcmp(*h, url, strlen(url)) == 0));
	if (!good) {
		printf("FAIL %d: parse '%s' %ld,%ld -> %d %ld,%ld '%.*s'\n", line, text, start, end, (int)err, s, e,
			(int)GetHandleSize(h), *h);
		failures++;
	}
	DisposeHandle(h);
}
#define PARSE(hint, text, a, b, err, c, d, url) checkParse(ic, hint, text, a, b, err, c, d, url, __LINE__)

static void testInstances(void)
{
	ICInstance ic = NULL;
	CHECK_ERR(ICStart(NULL, 'vdmc'), paramErr);
	CHECK_ERR(ICStop(NULL), paramErr);
	CHECK_ERR(ICStart(&ic, 'vdmc'), noErr);
	CHECK(ic != NULL);
	UInt32 version = 0;
	CHECK_ERR(ICGetVersion(ic, 0, &version), noErr);
	CHECK(version == 0x00040000);
	CHECK_ERR(ICGetVersion(ic, 2, &version), paramErr);
	ICPerm perm = 9;
	CHECK_ERR(ICGetPerm(ic, &perm), noErr);
	CHECK(perm == icNoPerm);
	CHECK_ERR(ICEnd(ic), paramErr);
	CHECK_ERR(ICBegin(ic, icNoPerm), paramErr);
	CHECK_ERR(ICBegin(ic, icReadWritePerm), noErr);
	CHECK_ERR(ICGetPerm(ic, &perm), noErr);
	CHECK(perm == icReadWritePerm);
	CHECK_ERR(ICEnd(ic), noErr);
	CHECK_ERR(ICStop(ic), noErr);
}

static void testPreferences(ICInstance ic)
{
	char buf[64];
	long size = sizeof buf, seed = 0, after = 0, count = 0, i;
	ICAttr attr = 0x55;
	ConstStr255Param key = (ConstStr255Param)"\011vdmc-test";

	ICDeletePref(ic, key);
	CHECK_ERR(ICGetPref(ic, key, &attr, buf, &size), icPrefNotFoundErr);
	CHECK(size == 0 && attr == (ICAttr)kICAttrNoChange);
	size = sizeof buf;
	CHECK_ERR(ICGetPref(ic, (ConstStr255Param)"\0", &attr, buf, &size), paramErr);
	CHECK_ERR(ICGetSeed(ic, &seed), noErr);
	/* without ICBegin */
	CHECK_ERR(ICSetPref(ic, key, 0, "hello", 5), noErr);
	CHECK_ERR(ICGetSeed(ic, &after), noErr);
	CHECK(after != seed);
	size = sizeof buf;
	CHECK_ERR(ICGetPref(ic, key, &attr, buf, &size), noErr);
	CHECK(size == 5 && attr == 0 && memcmp(buf, "hello", 5) == 0);
	size = 3;
	memset(buf, '.', sizeof buf);
	CHECK_ERR(ICGetPref(ic, key, &attr, buf, &size), icTruncatedErr);
	CHECK(size == 5 && memcmp(buf, "hel.", 4) == 0);
	size = 0;
	CHECK_ERR(ICGetPref(ic, key, NULL, NULL, &size), noErr);
	CHECK(size == 5);
	CHECK_ERR(ICSetPref(ic, key, 0, "abcd", -1), paramErr);

	/* a read-only session still writes, as on macOS */
	CHECK_ERR(ICBegin(ic, icReadOnlyPerm), noErr);
	CHECK_ERR(ICSetPref(ic, key, 0, "ro", 2), noErr);
	CHECK_ERR(ICEnd(ic), noErr);

	CHECK_ERR(ICSetPref(ic, key, kICAttrVolatileMask, "r", 1), noErr);
	CHECK_ERR(ICSetPref(ic, key, kICAttrNoChange, "s", 1), noErr);
	size = sizeof buf;
	CHECK_ERR(ICGetPref(ic, key, &attr, buf, &size), noErr);
	CHECK(attr == kICAttrVolatileMask && size == 1 && buf[0] == 's');
	CHECK_ERR(ICSetPref(ic, key, kICAttrLockedMask, "locked", 6), noErr);
	CHECK_ERR(ICSetPref(ic, key, kICAttrNoChange, "x", 1), icPermErr);
	CHECK_ERR(ICSetPref(ic, key, 0, "free", 4), noErr);

	Handle h = NewHandle(0);
	CHECK_ERR(ICFindPrefHandle(ic, key, &attr, h), noErr);
	CHECK(GetHandleSize(h) == 4 && memcmp(*h, "free", 4) == 0);
	CHECK_ERR(ICFindPrefHandle(ic, (ConstStr255Param)"\011vdmc-none", &attr, h), icPrefNotFoundErr);
	CHECK(GetHandleSize(h) == 0);
	DisposeHandle(h);
	CHECK_ERR(ICGetPrefHandle(ic, key, &attr, &h), noErr);
	CHECK(GetHandleSize(h) == 4);
	CHECK_ERR(ICSetPrefHandle(ic, key, 0, h), noErr);
	CHECK_ERR(ICGetDefaultPref(ic, kICWWWHomePage, h), icPrefNotFoundErr);
	DisposeHandle(h);

	/* the keys, the set one among them */
	CHECK_ERR(ICCountPref(ic, &count), noErr);
	int found = 0;
	for (i = 1; i <= count; i++) {
		Str255 name;
		CHECK_ERR(ICGetIndPref(ic, i, name), noErr);
		found += name[0] == 9 && memcmp(name + 1, "vdmc-test", 9) == 0;
	}
	CHECK(found == 1);
	Str255 name;
	CHECK_ERR(ICGetIndPref(ic, 0, name), paramErr);
	CHECK_ERR(ICGetIndPref(ic, count + 1, name), paramErr);
	CHECK_ERR(ICDeletePref(ic, key), noErr);
	CHECK_ERR(ICDeletePref(ic, key), icPrefNotFoundErr);

	/* well-known keys */
	size = sizeof buf;
	CHECK_ERR(ICGetPref(ic, kICWWWHomePage, &attr, buf, &size), noErr);
	CHECK(size > 8 && (unsigned char)buf[0] == size - 1 && memcmp(buf + 1, "http", 4) == 0);

	ICProfileID profile = 0;
	CHECK_ERR(ICGetCurrentProfile(ic, &profile), noErr);
	CHECK_ERR(ICCountProfiles(ic, &count), noErr);
	CHECK(count == 1);
	CHECK_ERR(ICSetCurrentProfile(ic, profile + 1), icProfileNotFoundErr);
}

static void testMappings(ICInstance ic)
{
	ICMapEntry entry;
	CHECK_ERR(ICMapFilename(ic, (ConstStr255Param)"\005a.TXT", &entry), noErr);
	CHECK(entry.fileType == 'TEXT' && entry.extension[0] == 4 && memcmp(entry.extension + 1, ".txt", 4) == 0
		&& entry.MIMEType[0] == 10 && memcmp(entry.MIMEType + 1, "text/plain", 10) == 0 && entry.fixedLength == 22);
	CHECK_ERR(ICMapFilename(ic, (ConstStr255Param)"\005noext", &entry), icPrefNotFoundErr);
	CHECK_ERR(ICMapTypeCreator(ic, 'PNGf', 'prvw', (ConstStr255Param)"\0", &entry), noErr);
	CHECK(entry.fileType == 'PNGf');
	CHECK_ERR(ICMapTypeCreator(ic, 'vdmQ', 'vdmQ', (ConstStr255Param)"\0", &entry), icPrefNotFoundErr);

	/* the database as a program reads it */
	ICAttr attr;
	Handle h = NewHandle(0);
	long count = 0, pos = -1, next;
	CHECK_ERR(ICFindPrefHandle(ic, kICMapping, &attr, h), noErr);
	CHECK_ERR(ICCountMapEntries(ic, h, &count), noErr);
	CHECK(count > 5);
	CHECK_ERR(ICGetIndMapEntry(ic, h, 2, &pos, &entry), noErr);
	CHECK(pos > 0 && entry.totalLength > 22);
	CHECK_ERR(ICGetMapEntry(ic, h, 0, &entry), noErr);
	next = entry.totalLength;
	CHECK(next == pos);

	memset(&entry, 0, sizeof entry);
	entry.fileType = 'vdmc';
	entry.version = 3;
	memcpy(entry.extension, "\006.vdmcx", 7);
	CHECK_ERR(ICAddMapEntry(ic, h, &entry), noErr);
	long added = count + 1, now = 0;
	CHECK_ERR(ICCountMapEntries(ic, h, &now), noErr);
	CHECK(now == added);
	CHECK_ERR(ICGetIndMapEntry(ic, h, added, &pos, &entry), noErr);
	CHECK(entry.fileType == 'vdmc' && entry.totalLength == 22 + 7 + 4);
	entry.fileCreator = 'vdmQ';
	memcpy(entry.entryName, "\004Name", 5);
	CHECK_ERR(ICSetMapEntry(ic, h, pos, &entry), noErr);
	CHECK_ERR(ICMapEntriesFilename(ic, h, (ConstStr255Param)"\007b.vdmcx", &entry), noErr);
	CHECK(entry.fileCreator == 'vdmQ' && entry.entryName[0] == 4);

	/* stored and read back, byte order kept */
	CHECK_ERR(ICSetPrefHandle(ic, kICMapping, 0, h), noErr);
	CHECK_ERR(ICMapFilename(ic, (ConstStr255Param)"\007c.vdmcx", &entry), noErr);
	CHECK(entry.fileType == 'vdmc' && entry.fileCreator == 'vdmQ' && entry.version == 3);
	CHECK_ERR(ICDeleteMapEntry(ic, h, pos), noErr);
	CHECK_ERR(ICCountMapEntries(ic, h, &now), noErr);
	CHECK(now == count);
	CHECK_ERR(ICDeletePref(ic, kICMapping), noErr);
	SetHandleSize(h, 10);
	memset(*h, 0, 10);
	CHECK_ERR(ICCountMapEntries(ic, h, &now), icPrefDataErr);
	DisposeHandle(h);
}

static void testParse(ICInstance ic)
{
	PARSE("\p", "http://example.invalid/a?b=c#d", 0, 0, noErr, 0, 30, "http://example.invalid/a?b=c#d");
	PARSE("\p", "see http://example.invalid/x now", 4, 4, noErr, 4, 28, "http://example.invalid/x");
	PARSE("\p", "see http://example.invalid/x now", 10, 10, noErr, 4, 28, "http://example.invalid/x");
	PARSE("\p", "see http://example.invalid/x now", 0, 0, icNoURLErr, 0, 3, "");
	PARSE("\p", "<URL:http://example.invalid/x\r y>", 0, 33, noErr, 0, 33, "http://example.invalid/xy");
	PARSE("\p", "(http://example.invalid/p)", 1, 1, noErr, 0, 26, "http://example.invalid/p");
	PARSE("\p", "http://example.invalid/end.", 0, 0, noErr, 0, 27, "http://example.invalid/end");
	PARSE("\p", "  http://example.invalid/sp ace  ", 0, 33, noErr, 2, 31, "http://example.invalid/sp ace");
	PARSE("\pmailto", "someone@example.invalid", 0, 0, noErr, 0, 23, "mailto:someone@example.invalid");
	PARSE("\pmailto:", "someone@example.invalid", 0, 0, noErr, 0, 23, "mailto:someone@example.invalid");
	PARSE("\p", "someone@example.invalid", 0, 0, icNoURLErr, 0, 23, "");
	PARSE("\p", "www.example.invalid", 0, 0, noErr, 0, 19, "http://www.example.invalid");
	PARSE("\phttp", "word", 0, 4, noErr, 0, 4, "http:word");
	PARSE("\p", "", 0, 0, icNoURLErr, 0, 0, "");
	PARSE("\p", "abc", 2, 1, icNoURLErr, 2, 1, "");
}

static void testLaunch(ICInstance ic)
{
	long start = 0, end = 0;
	CHECK_ERR(ICLaunchURL(ic, "\p", "vdmcnothing:abc", 15, &start, &end), icPrefNotFoundErr);
	start = end = 0;
	CHECK_ERR(ICLaunchURL(ic, "\p", "no url", 6, &start, &end), icPrefNotFoundErr);

	char path[4096];
	uint32_t length = sizeof path;
	_NSGetExecutablePath(path, &length);
	NSString *exe = [[NSString stringWithUTF8String:path] stringByResolvingSymlinksInPath];
	NSFileManager *fm = [NSFileManager defaultManager];
	/* Launch Services does not index applications under /tmp */
	NSString *applications = [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"];
	NSString *app = [applications stringByAppendingPathComponent:@"ICHandlerTest.app"];
	[fm removeItemAtPath:app error:NULL];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[fm copyItemAtPath:exe toPath:[macos stringByAppendingPathComponent:@"ICHandlerTest"] error:NULL];
	NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:APP_ID, @"CFBundleIdentifier",
		@"ICHandlerTest", @"CFBundleName", @"ICHandlerTest", @"CFBundleExecutable", @"APPL", @"CFBundlePackageType",
		@"vdmc", @"CFBundleSignature", @"1", @"CFBundleVersion", [NSNumber numberWithBool:YES], @"LSUIElement",
		[NSArray arrayWithObject:[NSDictionary dictionaryWithObjectsAndKeys:APP_ID, @"CFBundleURLName",
			[NSArray arrayWithObject:@"darlingictest"], @"CFBundleURLSchemes", nil]], @"CFBundleURLTypes", nil];
	[info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
	CHECK_ERR(LSRegisterURL((CFURLRef)[NSURL fileURLWithPath:app], true), noErr);

	/* the helper preference is Launch Services' answer, and locked */
	ICAppSpec spec;
	long size = sizeof spec;
	ICAttr attr = 0;
	ConstStr255Param helper = (ConstStr255Param)"\024Helper\245darlingictest";
	CHECK_ERR(ICGetPref(ic, helper, &attr, &spec, &size), noErr);
	CHECK(size == sizeof spec && (attr & kICAttrLockedMask) && spec.fCreator == 'vdmc');
	CHECK_ERR(ICSetPref(ic, helper, 0, &spec, sizeof spec), icPermErr);

	unlink(LOG_PATH);
	/* what a program that opens its page when it quits does: no ICBegin, stop at once */
	const char *text = "see darlingictest://page/one now";
	start = end = 10;
	CHECK_ERR(ICLaunchURL(ic, "\p", text, strlen(text), &start, &end), noErr);
	CHECK(start == 4 && end == 28);
	int i;
	for (i = 0; i < 300 && [readLog() rangeOfString:@"URL darlingictest://page/one"].location == NSNotFound; i++)
		usleep(100000);
	CHECK(i < 300);
	printf("handler log:\n%s", [readLog() UTF8String]);
	for (NSString *line in [readLog() componentsSeparatedByString:@"\n"])
		if ([line hasPrefix:@"pid "] && [[line substringFromIndex:4] intValue] > 0)
			kill([[line substringFromIndex:4] intValue], SIGTERM);
	unlink(LOG_PATH);
	[fm removeItemAtPath:app error:NULL];
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		if ([[[NSBundle mainBundle] bundleIdentifier] isEqualToString:APP_ID])
			return runHandler();
		testInstances();
		ICInstance ic = NULL;
		CHECK_ERR(ICStart(&ic, 'vdmc'), noErr);
		testPreferences(ic);
		testMappings(ic);
		testParse(ic);
		testLaunch(ic);
		ICStop(ic);
	}
	printf(failures ? "FAILED (%d)\n" : "PASSED\n", failures);
	return failures != 0;
}
