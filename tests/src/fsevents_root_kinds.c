// What a stream's roots may be, and how they move:
// - a root that is a regular file reports the changes to the file (FileEvents);
// - a root given with a trailing slash is the same directory: its events carry no doubled slash and
//   renaming a directory in it is followed;
// - with one stream on /a and /a/b, renaming /a/b to /a/c keeps /a/c watched through /a.
#include <CoreServices/CoreServices.h>
#include <ftw.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char g_dir[PATH_MAX];
static char g_seen[64][PATH_MAX];
static FSEventStreamEventFlags g_seenFlags[64];
static int g_seenCount = 0;
static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(2);
}

static void callback(ConstFSEventStreamRef stream, void* info, size_t count, void* paths,
	const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
	(void) stream;
	(void) info;
	(void) ids;
	for (size_t i = 0; i < count && g_seenCount < 64; i++)
	{
		snprintf(g_seen[g_seenCount], PATH_MAX, "%s", ((char**) paths)[i]);
		g_seenFlags[g_seenCount++] = flags[i];
	}
}

static void run_for(double seconds)
{
	CFAbsoluteTime deadline = CFAbsoluteTimeGetCurrent() + seconds;
	while (CFAbsoluteTimeGetCurrent() < deadline)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
}

static bool seen(const char* path, FSEventStreamEventFlags flags)
{
	for (int i = 0; i < g_seenCount; i++)
	{
		if (strcmp(g_seen[i], path) == 0 && (g_seenFlags[i] & flags) == flags)
			return true;
	}
	return false;
}

static bool seen_double_slash(void)
{
	for (int i = 0; i < g_seenCount; i++)
	{
		if (strstr(g_seen[i], "//") != NULL)
			return true;
	}
	return false;
}

static FSEventStreamRef start(const char* const* roots, int count, FSEventStreamCreateFlags flags)
{
	CFMutableArrayRef paths = CFArrayCreateMutable(NULL, count, &kCFTypeArrayCallBacks);
	for (int i = 0; i < count; i++)
	{
		CFStringRef s = CFStringCreateWithCString(NULL, roots[i], kCFStringEncodingUTF8);
		CFArrayAppendValue(paths, s);
		CFRelease(s);
	}
	g_seenCount = 0;
	FSEventStreamRef stream = FSEventStreamCreate(NULL, callback, NULL, paths, kFSEventStreamEventIdSinceNow, 0.05, flags);
	CFRelease(paths);
	CHECK(stream != NULL);
	if (stream == NULL)
		exit(1);
	FSEventStreamScheduleWithRunLoop(stream, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	CHECK(FSEventStreamStart(stream));
	run_for(0.3);
	return stream;
}

static void stop(FSEventStreamRef stream)
{
	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
}

static void make_file(const char* path)
{
	FILE* f = fopen(path, "w");
	CHECK(f != NULL);
	if (f != NULL)
	{
		fputs("x", f);
		fclose(f);
	}
}

static int remove_entry(const char* path, const struct stat* st, int type, struct FTW* ftw)
{
	(void) st;
	(void) type;
	(void) ftw;
	remove(path);
	return 0;
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	alarm(60);

	snprintf(g_dir, sizeof(g_dir), "/private/tmp/fsevents-root-kinds-%d", (int) getpid());
	CHECK(mkdir(g_dir, 0777) == 0);

	// A file as the root.
	char file[PATH_MAX];
	snprintf(file, sizeof(file), "%s/root-file", g_dir);
	make_file(file);
	const char* fileRoot[] = { file };
	FSEventStreamRef stream = start(fileRoot, 1, kFSEventStreamCreateFlagFileEvents);
	FILE* f = fopen(file, "a");
	CHECK(f != NULL);
	if (f != NULL)
	{
		fputs("more", f);
		fclose(f);
	}
	run_for(1.0);
	CHECK(seen(file, kFSEventStreamEventFlagItemModified));
	stop(stream);

	// A directory with a trailing slash.
	char dir[PATH_MAX], slashed[PATH_MAX], sub[PATH_MAX], subMoved[PATH_MAX], inSub[PATH_MAX], inMoved[PATH_MAX];
	snprintf(dir, sizeof(dir), "%s/slashed", g_dir);
	snprintf(slashed, sizeof(slashed), "%s/", dir);
	snprintf(sub, sizeof(sub), "%s/sub", dir);
	snprintf(subMoved, sizeof(subMoved), "%s/sub2", dir);
	snprintf(inSub, sizeof(inSub), "%s/sub/a.txt", dir);
	snprintf(inMoved, sizeof(inMoved), "%s/sub2/b.txt", dir);
	CHECK(mkdir(dir, 0777) == 0);
	CHECK(mkdir(sub, 0777) == 0);
	const char* slashedRoot[] = { slashed };
	stream = start(slashedRoot, 1, kFSEventStreamCreateFlagFileEvents);
	make_file(inSub);
	run_for(0.5);
	CHECK(seen(inSub, kFSEventStreamEventFlagItemCreated));
	CHECK(rename(sub, subMoved) == 0);
	run_for(0.5);
	make_file(inMoved);
	run_for(1.0);
	CHECK(seen(inMoved, kFSEventStreamEventFlagItemCreated));
	CHECK(!seen_double_slash());
	stop(stream);

	// The same root renamed: nothing below it is reported under the old path any more.
	char r[PATH_MAX], rSlash[PATH_MAX], rMoved[PATH_MAX], rSub[PATH_MAX], rNew[PATH_MAX], rOldPrefix[PATH_MAX];
	snprintf(r, sizeof(r), "%s/r", g_dir);
	snprintf(rSlash, sizeof(rSlash), "%s/", r);
	snprintf(rMoved, sizeof(rMoved), "%s/r2", g_dir);
	snprintf(rSub, sizeof(rSub), "%s/sub", r);
	snprintf(rNew, sizeof(rNew), "%s/sub/x.txt", rMoved);
	snprintf(rOldPrefix, sizeof(rOldPrefix), "%s/", r);
	CHECK(mkdir(r, 0777) == 0);
	CHECK(mkdir(rSub, 0777) == 0);
	const char* renamedRoot[] = { rSlash };
	stream = start(renamedRoot, 1, kFSEventStreamCreateFlagFileEvents);
	CHECK(rename(r, rMoved) == 0);
	run_for(0.5);
	g_seenCount = 0;
	make_file(rNew);
	run_for(1.0);
	bool underOld = false;
	for (int i = 0; i < g_seenCount; i++)
	{
		if (strncmp(g_seen[i], rOldPrefix, strlen(rOldPrefix)) == 0)
			underOld = true;
	}
	CHECK(!underOld);
	stop(stream);

	// /outer and /outer/b are both roots; b is renamed to c inside outer.
	char outer[PATH_MAX], b[PATH_MAX], c[PATH_MAX], inC[PATH_MAX];
	snprintf(outer, sizeof(outer), "%s/outer", g_dir);
	snprintf(b, sizeof(b), "%s/b", outer);
	snprintf(c, sizeof(c), "%s/c", outer);
	snprintf(inC, sizeof(inC), "%s/c/new.txt", outer);
	CHECK(mkdir(outer, 0777) == 0);
	CHECK(mkdir(b, 0777) == 0);
	const char* nested[] = { outer, b };
	stream = start(nested, 2, kFSEventStreamCreateFlagFileEvents);
	CHECK(rename(b, c) == 0);
	run_for(0.5);
	make_file(inC);
	run_for(1.0);
	CHECK(seen(inC, kFSEventStreamEventFlagItemCreated));
	stop(stream);

	nftw(g_dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
	printf("%s\n", g_failures == 0 ? "ALL PASS" : "FAILED");
	return g_failures == 0 ? 0 : 1;
}
