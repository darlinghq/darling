// CFLAGS: -framework CoreFoundation -framework CoreServices
//
// Directory-level FSEvents streams (without kFSEventStreamCreateFlagFileEvents):
// - many changes in one directory within the latency arrive as a few events, not one for each change;
// - a change after a delivery, and changes in other directories, are still reported;
// - event IDs increase, and an event that stands for several changes has an ID from after the last one;
// - directories that are created or renamed while the stream runs are followed under their new path.
#include <CoreServices/CoreServices.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static char g_dir[PATH_MAX];
static size_t g_inA, g_inB, g_inNew, g_inMoved, g_total, g_unordered;
static FSEventStreamEventId g_lastId;

static size_t endsWith(const char *path, const char *name)
{
	size_t length = strlen(path), n = strlen(name);
	while (length > 1 && path[length - 1] == '/')
		length--;
	return length >= n && strncmp(path + length - n, name, n) == 0;
}

static void callback(ConstFSEventStreamRef stream, void *info, size_t count, void *paths,
	const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
	(void) stream;
	(void) info;
	(void) flags;
	for (size_t i = 0; i < count; i++) {
		const char *path = ((char **) paths)[i];
		g_inA += endsWith(path, "/a");
		g_inB += endsWith(path, "/b");
		g_inNew += endsWith(path, "/a/new");
		g_inMoved += endsWith(path, "/b/moved");
		g_unordered += ids[i] <= g_lastId;
		g_lastId = ids[i];
	}
	g_total += count;
}

static void change(const char *name, int times)
{
	char path[PATH_MAX + 32];
	snprintf(path, sizeof(path), "%s/%s", g_dir, name);
	for (int i = 0; i < times; i++) {
		int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
		if (fd < 0 || write(fd, "x", 1) != 1) {
			perror(path);
			exit(1);
		}
		close(fd);
	}
}

// Runs the run loop until an expected event is there (at most 30 s) and nothing more came for twice the latency.
static void waitFor(const size_t *expected)
{
	g_inA = g_inB = g_inNew = g_inMoved = g_total = 0;
	for (int i = 0; i < 150 && *expected == 0; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
	size_t before;
	do {
		before = g_total;
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 2.0, false);
	} while (g_total != before);
}

int main(void)
{
	char from[PATH_MAX + 32], to[PATH_MAX + 32], command[PATH_MAX + 32];
	snprintf(from, sizeof(from), "%s/fseventmerge.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
	if (!mkdtemp(from) || !realpath(from, g_dir)) {
		perror("mkdtemp");
		return 1;
	}
	snprintf(from, sizeof(from), "%s/a", g_dir);
	snprintf(to, sizeof(to), "%s/b", g_dir);
	mkdir(from, 0755);
	mkdir(to, 0755);
	sleep(1);

	CFStringRef dir = CFStringCreateWithFileSystemRepresentation(NULL, g_dir);
	CFArrayRef paths = CFArrayCreate(NULL, (const void **) &dir, 1, &kCFTypeArrayCallBacks);
	FSEventStreamRef stream = FSEventStreamCreate(NULL, callback, NULL, paths, kFSEventStreamEventIdSinceNow,
		1.0, 0);
	FSEventStreamScheduleWithRunLoop(stream, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	CHECK(FSEventStreamStart(stream));
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.5, false);

	// Two files in turn: Linux itself merges an event that is the same as the last unread one.
	for (int i = 0; i < 1000; i++) {
		change(i % 2 ? "a/file1" : "a/file0", 1);
		if (i == 500)
			change("b/file", 1);
	}
	waitFor(&g_inB);
	printf("1001 changes: %zu events, %zu for a, %zu for b\n", g_total, g_inA, g_inB);
	CHECK(g_inA >= 1);
	CHECK(g_inB >= 1);
	CHECK(g_total <= 50);

	change("a/file0", 1);
	waitFor(&g_inA);
	CHECK(g_inA >= 1);

	change("a/file0", 1);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.4, false);
	const FSEventStreamEventId between = FSEventsGetCurrentEventId();
	change("a/file1", 1);
	waitFor(&g_inA);
	CHECK(g_inA >= 1);
	CHECK(g_lastId > between);

	snprintf(from, sizeof(from), "%s/a/new", g_dir);
	CHECK(mkdir(from, 0755) == 0);
	waitFor(&g_inA);
	CHECK(g_inA >= 1);
	change("a/new/file", 1);
	waitFor(&g_inNew);
	CHECK(g_inNew >= 1);
	// Another new directory is no change in the first one.
	snprintf(to, sizeof(to), "%s/a/other", g_dir);
	CHECK(mkdir(to, 0755) == 0);
	waitFor(&g_inA);
	CHECK(g_inNew == 0);

	snprintf(to, sizeof(to), "%s/b/moved", g_dir);
	CHECK(rename(from, to) == 0);
	waitFor(&g_inB);
	CHECK(g_inA >= 1);
	CHECK(g_inB >= 1);
	change("b/moved/file", 1);
	waitFor(&g_inMoved);
	CHECK(g_inMoved >= 1);
	CHECK(g_inNew == 0);
	// The directory it was moved out of is still watched.
	change("a/file0", 1);
	waitFor(&g_inA);
	CHECK(g_inA >= 1);
	CHECK(g_unordered == 0);

	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
	CFRelease(paths);
	CFRelease(dir);
	snprintf(command, sizeof(command), "rm -rf '%s'", g_dir);
	system(command);
	if (failures == 0)
		puts("OK");
	return failures != 0;
}
