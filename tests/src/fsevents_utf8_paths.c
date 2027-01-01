// Copyright (C) 2026 Lubos Dolezel
//
// Paths of events carry names that are not ASCII byte for byte, as they are on disk:
// - in a directory that is there when the stream starts, also a name that begins with a byte order mark;
// - in two directories whose names differ only in being composed or decomposed;
// - in a directory created while the stream runs;
// - excluded paths: one that does not exist yet, relative to a current directory that is not ASCII, and a
//   symbolic link to a directory with a precomposed name;
// - names that are not UTF-8 (where the file system takes them) do no harm to the events around them, nor
//   to a directory whose name they are read as;
// - an ASCII path of a stream with UseCFTypes gives its C string directly.
// CFLAGS: -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_EVENTS 256

static char g_top[PATH_MAX];
static char* g_events[MAX_EVENTS];
static int g_count;
static int g_failures;
static dispatch_queue_t g_queue;
// All waits together take at most 15 s, so that a run where everything fails ends before the alarm.
static int g_ticks = 600;
static bool g_ascii, g_direct;

static bool tick(void)
{
	if (g_ticks == 0)
		return false;
	g_ticks--;
	usleep(25000);
	return true;
}

static void expect(bool ok, const char* what, int line)
{
	printf("%s %s (line %d)\n", ok ? "ok" : "FAIL", what, line);
	g_failures += !ok;
}
#define CHECK(cond, what) expect((cond), (what), __LINE__)

static void callback(ConstFSEventStreamRef stream, void* info, size_t count, void* paths,
	const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
	for (size_t i = 0; i < count && g_count < MAX_EVENTS; i++)
		g_events[g_count++] = strdup(((char**) paths)[i]);
}

static void cfCallback(ConstFSEventStreamRef stream, void* info, size_t count, void* paths,
	const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
	for (size_t i = 0; i < count; i++)
	{
		CFStringRef path = (CFStringRef) CFArrayGetValueAtIndex((CFArrayRef) paths, i);
		char bytes[PATH_MAX];
		if (CFStringGetCString(path, bytes, sizeof(bytes), kCFStringEncodingUTF8) && strstr(bytes, "/good/cf.txt"))
		{
			g_ascii = true;
			g_direct = CFStringGetCStringPtr(path, kCFStringEncodingUTF8) != NULL;
		}
	}
}

static const char* full(const char* relative)
{
	static char buffers[4][PATH_MAX + 64];
	static int next;
	char* buffer = buffers[next++ % 4];
	snprintf(buffer, sizeof(buffers[0]), "%s/%s", g_top, relative);
	return buffer;
}

static bool touch(const char* relative)
{
	int fd = open(full(relative), O_WRONLY | O_CREAT, 0644);
	if (fd < 0)
		return false;
	close(fd);
	return true;
}

static bool seen(const char* relative)
{
	const char* path = full(relative);
	__block bool found = false;
	dispatch_sync(g_queue, ^{
		for (int i = 0; i < g_count && !found; i++)
			found = strcmp(g_events[i], path) == 0;
	});
	return found;
}

static bool wait_for(const char* relative)
{
	while (!seen(relative) && tick())
		;
	return seen(relative);
}

// Whether there was an event for a path that begins like this.
static bool wait_for_start(const char* relative)
{
	const char* path = full(relative);
	__block bool found = false;
	do
	{
		dispatch_sync(g_queue, ^{
			for (int j = 0; j < g_count && !found; j++)
				found = strncmp(g_events[j], path, strlen(path)) == 0;
		});
	} while (!found && tick());
	return found;
}

static void forget(void)
{
	dispatch_sync(g_queue, ^{
		while (g_count > 0)
			free(g_events[--g_count]);
	});
}

static CFStringRef string(const char* bytes)
{
	return CFStringCreateWithCString(NULL, bytes, kCFStringEncodingUTF8);
}

static FSEventStreamRef newStream(FSEventStreamCallback function, FSEventStreamCreateFlags flags)
{
	CFStringRef path = string(full("w"));
	CFArrayRef paths = CFArrayCreate(NULL, (const void**) &path, 1, &kCFTypeArrayCallBacks);
	FSEventStreamRef stream = FSEventStreamCreate(NULL, function, NULL, paths, kFSEventStreamEventIdSinceNow, 0.05,
		flags | kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer);
	CFRelease(paths);
	CFRelease(path);
	FSEventStreamSetDispatchQueue(stream, g_queue);
	return stream;
}

static void end(FSEventStreamRef stream)
{
	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
}

static int remove_entry(const char* path, const struct stat* st, int type, struct FTW* ftw)
{
	remove(path);
	return 0;
}

static void remove_top(void)
{
	chdir("/");
	nftw(g_top, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

int main(void)
{
	alarm(60);
	const char* tmp = getenv("TMPDIR");
	char dir[PATH_MAX];
	snprintf(dir, sizeof(dir), "%s/fsevents-utf8-XXXXXX", tmp ? tmp : "/tmp");
	if (!mkdtemp(dir) || !realpath(dir, g_top))
		return 1;

// UTF-8; the names are precomposed unless they say otherwise
#define OLD "w/a\xc3\xb1o"
#define NEW "w/sp\xc3\xa4ter"
#define CWD "w/r\xc3\xa9pertoire"
#define NOT_YET CWD "/sp\xc3\xa4ter-not-yet"
#define NAME "\xc3\xbc.txt"
#define MARKED "\xef\xbb\xbf" "bom"
#define COMPOSED "w/caf\xc3\xa9"
#define DECOMPOSED "w/cafe\xcc\x81"
#define LINKED "w/\xc3\xa9xcl"
// Precomposed as well: it is the excluded path as given that must not be decomposed.
#define LINK "w/l\xc3\xafnk"
// Not UTF-8: read as MacRoman, this is the composed name above.
#define ALIAS "w/caf\x8e"
	mkdir(full("w"), 0755);
	mkdir(full("w/good"), 0755);
	mkdir(full(OLD), 0755);
	mkdir(full(CWD), 0755);
	mkdir(full(COMPOSED), 0755);
	// A file system that does not tell the two spellings apart refuses the second.
	const bool twins = mkdir(full(DECOMPOSED), 0755) == 0;
	mkdir(full(LINKED), 0755);
	CHECK(symlink(full(LINKED), full(LINK)) == 0, "a symbolic link");
	// Latin-1 and MacRoman bytes; macOS file systems refuse them.
	const bool bytes = mkdir(full("w/old\xe9"), 0755) == 0;
	CHECK(bytes || errno == EILSEQ, "a directory whose name is not UTF-8");
	if (bytes)
		CHECK(mkdir(full(ALIAS), 0755) == 0, "a second one");
	g_queue = dispatch_queue_create("callbacks", DISPATCH_QUEUE_SERIAL);

	FSEventStreamRef stream = newStream(callback, 0);
	CHECK(chdir(full(CWD)) == 0, "change the directory");
	CFStringRef excluded[] = { string("sp\xc3\xa4ter-not-yet"), string(full(LINK)) };
	CFArrayRef exclusions = CFArrayCreate(NULL, (const void**) excluded, 2, &kCFTypeArrayCallBacks);
	CHECK(FSEventStreamSetExclusionPaths(stream, exclusions), "exclusions");
	CFRelease(exclusions);
	CFRelease(excluded[0]);
	CFRelease(excluded[1]);
	CHECK(FSEventStreamStart(stream), "start");

	// Without this, a stream that reports nothing would look like the failures below.
	touch("w/good/control");
	if (!wait_for("w/good/control"))
	{
		printf("FAIL: no events at all, FSEvents does not work here\n");
		end(stream);
		remove_top();
		return 1;
	}

	touch(OLD "/" NAME);
	CHECK(wait_for(OLD "/" NAME), "a file in a directory that was there");
	touch(OLD "/" MARKED);
	CHECK(wait_for(OLD "/" MARKED), "a name that begins with a byte order mark");
	touch("w/good/" NAME);
	CHECK(wait_for("w/good/" NAME), "a name that is not ASCII in a directory that is");
	touch(COMPOSED "/twin");
	CHECK(wait_for(COMPOSED "/twin"), "the composed spelling");
	if (twins)
	{
		touch(DECOMPOSED "/twin");
		CHECK(wait_for(DECOMPOSED "/twin"), "the decomposed spelling");
	}

	mkdir(full(NEW), 0755);
	CHECK(wait_for(NEW), "a new directory");
	touch(NEW "/" NAME);
	CHECK(wait_for(NEW "/" NAME), "a file in the new directory");

	mkdir(full(NOT_YET), 0755);
	CHECK(wait_for(NOT_YET), "the excluded directory itself");
	touch(NOT_YET "/hidden");
	touch(LINKED "/hidden");
	touch(CWD "/" NAME);
	CHECK(wait_for(CWD "/" NAME), "a file next to the excluded directory");
	CHECK(!seen(NOT_YET "/hidden"), "nothing below the directory that did not exist");
	CHECK(!seen(LINKED "/hidden"), "nothing below the linked directory");

	if (bytes)
	{
		CHECK(rename(full(ALIAS), full("away")) == 0, "move the alias away");
		touch(COMPOSED "/still");
		CHECK(wait_for(COMPOSED "/still"), "its namesake is still watched");
		forget();
		CHECK(mkdir(full(ALIAS), 0755) == 0, "make the alias again");
		touch("w/good/marker");
		CHECK(wait_for("w/good/marker"), "events go on");
		CHECK(!seen(COMPOSED "/still"), "the namesake's contents are not reported again");
		CHECK(touch(OLD "/file\xe9"), "a file whose name is not UTF-8");
		CHECK(wait_for_start(OLD "/file"), "is reported");
	}
	touch(OLD "/after-" NAME);
	CHECK(wait_for(OLD "/after-" NAME), "the events that follow");
	end(stream);

	stream = newStream(cfCallback, kFSEventStreamCreateFlagUseCFTypes);
	CHECK(FSEventStreamStart(stream), "a stream with UseCFTypes");
	touch("w/good/cf.txt");
	__block bool ascii = false;
	do
	{
		dispatch_sync(g_queue, ^{ ascii = g_ascii; });
	} while (!ascii && tick());
	CHECK(ascii, "an ASCII path");
	CHECK(g_direct, "gives its C string");
	end(stream);

	remove_top();

	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
