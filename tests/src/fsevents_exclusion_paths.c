// Copyright (C) 2026 Lubos Dolezel
//
// FSEventStreamSetExclusionPaths: nothing below an excluded directory is reported.
// - 1 to 8 paths are accepted. A call with none or with 9 fails and leaves no exclusions.
// - Every call replaces the list. A call on a started stream fails; after FSEventStreamStop it works.
// - The excluded directory itself is still reported, and so is a sibling whose name begins with its name.
// - A directory moved into an excluded one is reported at its old path only, one moved out at its new path.
// - Paths are resolved (symbolic links, the current directory) when they are set.
// - Excluded directories take no inotify watches (checked where /proc/self/fdinfo exists).
// Apart from the watches, the program's expectations are what macOS 26.7.3 does.
#include <CoreServices/CoreServices.h>
#include <dirent.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_EVENTS 4096

static char g_top[PATH_MAX];
static char* g_events[MAX_EVENTS];
static int g_count;
static int g_failures;
static dispatch_queue_t g_queue;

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

static const char* full(const char* relative)
{
	static char buffers[4][PATH_MAX + 64];
	static int next;
	char* buffer = buffers[next++ % 4];
	snprintf(buffer, sizeof(buffers[0]), "%s/%s", g_top, relative);
	return buffer;
}

static void touch(const char* relative)
{
	int fd = open(full(relative), O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd >= 0)
	{
		write(fd, "x", 1);
		close(fd);
	}
}

static CFArrayRef pathArray(const char* const* paths, int count)
{
	CFMutableArrayRef array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (int i = 0; i < count; i++)
	{
		CFStringRef path = CFStringCreateWithCString(NULL, paths[i], kCFStringEncodingUTF8);
		CFArrayAppendValue(array, path);
		CFRelease(path);
	}
	return array;
}

static Boolean exclude(FSEventStreamRef stream, const char* const* paths, int count)
{
	CFArrayRef array = pathArray(paths, count);
	Boolean result = FSEventStreamSetExclusionPaths(stream, array);
	CFRelease(array);
	return result;
}

static Boolean excludeOne(FSEventStreamRef stream, const char* path)
{
	return exclude(stream, &path, 1);
}

static FSEventStreamRef newStream(const char* watched)
{
	CFArrayRef array = pathArray(&watched, 1);
	FSEventStreamRef stream = FSEventStreamCreate(NULL, callback, NULL, array, kFSEventStreamEventIdSinceNow, 0.05,
		kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer);
	CFRelease(array);
	FSEventStreamSetDispatchQueue(stream, g_queue);
	return stream;
}

static void end(FSEventStreamRef stream)
{
	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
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

static void forget(void)
{
	dispatch_sync(g_queue, ^{
		while (g_count > 0)
			free(g_events[--g_count]);
	});
}

// Waits for the events of what was just done: a file made last and watched by every stream of the test.
static void settle(void)
{
	static int number;
	char name[64];
	snprintf(name, sizeof(name), "w/marker%d", ++number);
	touch(name);
	for (int i = 0; i < 200 && !seen(name); i++)
		usleep(25000);
	CHECK(seen(name), "events arrive");
}

static int countWatches(void)
{
	DIR* d = opendir("/proc/self/fdinfo");
	if (d == NULL)
		return -1;
	int count = 0;
	struct dirent* entry;
	while ((entry = readdir(d)) != NULL)
	{
		char path[PATH_MAX], line[512];
		snprintf(path, sizeof(path), "/proc/self/fdinfo/%s", entry->d_name);
		FILE* f = fopen(path, "r");
		if (f == NULL)
			continue;
		while (fgets(line, sizeof(line), f) != NULL)
			count += strncmp(line, "inotify wd:", 11) == 0;
		fclose(f);
	}
	closedir(d);
	return count;
}

int main(void)
{
	alarm(60);
	const char* tmp = getenv("TMPDIR");
	char dir[PATH_MAX];
	snprintf(dir, sizeof(dir), "%s/fsevents-exclusion-XXXXXX", tmp ? tmp : "/tmp");
	if (!mkdtemp(dir) || !realpath(dir, g_top) || chdir(g_top) != 0)
		return 1;
	const char* directories[] = {"w", "w/x", "w/y", "w/e1", "w/e1/deep", "w/e1/deep/deeper", "w/e2", "w/e3", "w/e4",
		"w/e5", "w/e6", "w/e7", "w/e8", "w/e9"};
	for (size_t i = 0; i < sizeof(directories) / sizeof(directories[0]); i++)
		mkdir(directories[i], 0755);
	symlink("x", "w/linktox");
	symlink("w", "linktow");
	g_queue = dispatch_queue_create("callbacks", DISPATCH_QUEUE_SERIAL);

	const char* nine[9];
	for (int i = 0; i < 9; i++)
	{
		char name[16];
		snprintf(name, sizeof(name), "w/e%d", i + 1);
		nine[i] = strdup(full(name));
	}

	FSEventStreamRef stream = newStream(full("w"));
	const int allWatches = countWatches();
	CHECK(exclude(stream, nine, 8), "8 paths are accepted");
	if (allWatches >= 0)
		CHECK(countWatches() == allWatches - 10, "excluded directories and what is below them are not watched");
	FSEventStreamStart(stream);
	forget();
	touch("w/e1/a");
	touch("w/e1/deep/deeper/a");
	touch("w/e8/a");
	touch("w/e9/a");
	touch("w/y/a");
	settle();
	CHECK(!seen("w/e1/a") && !seen("w/e1/deep/deeper/a") && !seen("w/e8/a"), "nothing below an excluded directory");
	CHECK(seen("w/e9/a") && seen("w/y/a"), "the other directories");
	CHECK(!excludeOne(stream, full("w/y")), "a started stream refuses");
	touch("w/y/b");
	touch("w/e1/b");
	settle();
	CHECK(seen("w/y/b") && !seen("w/e1/b"), "and keeps its exclusions");
	FSEventStreamStop(stream);
	CHECK(excludeOne(stream, full("w/y")), "a stopped stream accepts");
	FSEventStreamStart(stream);
	forget();
	touch("w/y/c");
	touch("w/e1/deep/deeper/c");
	settle();
	CHECK(!seen("w/y/c") && seen("w/e1/deep/deeper/c"), "the new list replaces the old one");
	end(stream);

	stream = newStream(full("w"));
	CHECK(excludeOne(stream, full("w/e1")), "1 path");
	CHECK(!exclude(stream, nine, 9), "9 paths fail");
	FSEventStreamStart(stream);
	forget();
	touch("w/e1/d");
	settle();
	CHECK(seen("w/e1/d"), "a failed call leaves no exclusions");
	end(stream);

	stream = newStream(full("w"));
	excludeOne(stream, full("w/e1"));
	CHECK(!exclude(stream, nine, 0), "no path fails");
	FSEventStreamStart(stream);
	forget();
	touch("w/e1/e");
	settle();
	CHECK(seen("w/e1/e"), "and leaves no exclusions");
	end(stream);

	// Moves across the border, the excluded directory itself, a directory that appears later
	stream = newStream(full("w"));
	const char* two[] = {full("w/e1"), full("w/later")};
	exclude(stream, two, 2);
	FSEventStreamStart(stream);
	forget();
	mkdir("w/later", 0755);
	touch("w/later/f");
	mkdir("w/yy", 0755);
	chmod("w/e1", 0700);
	settle();
	CHECK(seen("w/later") && !seen("w/later/f"), "a directory created later: itself, not its contents");
	CHECK(seen("w/yy"), "a new directory elsewhere");
	CHECK(seen("w/e1"), "the excluded directory itself");
	forget();
	mkdir("w/e1/sub", 0755);
	rename("w/e1/sub", "w/y/out");
	settle();
	CHECK(seen("w/y/out") && !seen("w/e1/sub"), "moved out: the new path only");
	touch("w/y/out/g");
	settle();
	CHECK(seen("w/y/out/g"), "and watched there");
	forget();
	rename("w/y/out", "w/e1/sub");
	touch("w/e1/sub/h");
	settle();
	CHECK(seen("w/y/out") && !seen("w/e1/sub") && !seen("w/e1/sub/h"), "moved in: the old path only");
	forget();
	rename("w/e1", "w/renamed");
	// A moved directory is watched under its new name once the move is read; let that happen first.
	settle();
	touch("w/renamed/sub/i");
	settle();
	CHECK(seen("w/e1") && seen("w/renamed") && seen("w/renamed/sub/i"), "the excluded directory renamed");
	forget();
	mkdir("w/e1", 0755);
	touch("w/e1/j");
	settle();
	CHECK(seen("w/e1") && !seen("w/e1/j"), "and made again");
	end(stream);

	// Paths as given
	stream = newStream(full("w"));
	const char* indirect[] = {full("w/linktox"), "./w/y/"};
	CHECK(exclude(stream, indirect, 2), "a symbolic link and a relative path");
	CHECK(chdir("w") == 0, "change the directory");
	FSEventStreamStart(stream);
	forget();
	touch("w/x/k");
	touch("w/y/k");
	mkdir("../w/yk", 0755);
	settle();
	CHECK(!seen("w/x/k") && !seen("w/y/k") && seen("w/yk"), "both are resolved when set");
	CHECK(chdir(g_top) == 0, "change back");
	end(stream);

	stream = newStream(full("linktow"));
	excludeOne(stream, full("w/e2"));
	FSEventStreamStart(stream);
	forget();
	touch("w/e2/l");
	touch("w/y/l");
	// (macOS reports the resolved path here, Darling the watched path as it was given)
	for (int i = 0; i < 200 && !seen("linktow/y/l") && !seen("w/y/l"); i++)
		usleep(25000);
	CHECK((seen("linktow/y/l") || seen("w/y/l")) && !seen("linktow/e2/l") && !seen("w/e2/l"),
		"a watched path through a symbolic link");
	end(stream);

	stream = newStream(full("w"));
	excludeOne(stream, g_top);
	FSEventStreamStart(stream);
	forget();
	touch("w/y/m");
	usleep(500000);
	CHECK(!seen("w/y/m"), "an excluded directory above the watched one");
	end(stream);

	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}
