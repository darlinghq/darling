// A stream watches a path, not an inode:
// - a path that does not exist when the stream is created is watched from the moment it is created
//   (with every directory above it that is missing created after the stream started), on a run loop
//   and on a dispatch queue, with and without kFSEventStreamCreateFlagFileEvents;
// - kFSEventStreamCreateFlagWatchRoot reports kFSEventStreamEventFlagRootChanged, with the path as it
//   was given and the event ID 0, when the root or a directory above it is renamed, and a stream
//   without the flag reports nothing of the kind;
// - after such a rename, a directory created at the watched path again is watched, and with WatchRoot
//   that is reported as RootChanged as well, as is the creation of a root that did not exist yet.
// macOS 10.14.4 and 26.7.3 pass this test (black-box observation, x86_64).
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <ftw.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define WAIT_SECONDS 20.0

struct event
{
	char* path;
	FSEventStreamEventFlags flags;
	FSEventStreamEventId id;
};

struct sink
{
	pthread_mutex_t lock;
	struct event* events;
	size_t count;
	bool offQueue;
	dispatch_queue_t queue;
};

static char g_dir[PATH_MAX];
static int g_failures = 0;
static char g_queueKey;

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
	struct sink* sink = info;

	pthread_mutex_lock(&sink->lock);
	if (sink->queue != NULL && dispatch_get_specific(&g_queueKey) != &g_queueKey)
		sink->offQueue = true;
	sink->events = realloc(sink->events, sizeof(*sink->events) * (sink->count + count));
	for (size_t i = 0; i < count; i++)
	{
		sink->events[sink->count].path = strdup(((char**) paths)[i]);
		sink->events[sink->count].flags = flags[i];
		sink->events[sink->count].id = ids[i];
		sink->count++;
	}
	pthread_mutex_unlock(&sink->lock);
}

static void run_for(double seconds)
{
	CFAbsoluteTime deadline = CFAbsoluteTimeGetCurrent() + seconds;
	while (CFAbsoluteTimeGetCurrent() < deadline)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
}

static void join(char* out, const char* a, const char* b)
{
	snprintf(out, PATH_MAX, "%s/%s", a, b);
}

static void make_dir(const char* path)
{
	if (mkdir(path, 0777) != 0)
	{
		printf("FAIL: mkdir %s\n", path);
		g_failures++;
	}
}

static void make_file(const char* path)
{
	FILE* f = fopen(path, "w");
	if (f == NULL)
	{
		printf("FAIL: create %s\n", path);
		g_failures++;
		return;
	}
	fputs("x", f);
	fclose(f);
}

static void rename_path(const char* from, const char* to)
{
	if (rename(from, to) != 0)
	{
		printf("FAIL: rename %s\n", from);
		g_failures++;
	}
}

static void sink_init(struct sink* sink, dispatch_queue_t queue)
{
	memset(sink, 0, sizeof(*sink));
	pthread_mutex_init(&sink->lock, NULL);
	sink->queue = queue;
}

// Whether an event for `path` carried all of `flags`.
static bool has_event(struct sink* sink, const char* path, FSEventStreamEventFlags flags)
{
	bool found = false;
	pthread_mutex_lock(&sink->lock);
	for (size_t i = 0; i < sink->count; i++)
	{
		// Without FileEvents, macOS gives a directory's path with a trailing slash.
		const char* p = sink->events[i].path;
		size_t len = strlen(path);
		bool same = strcmp(p, path) == 0 || (strncmp(p, path, len) == 0 && strcmp(p + len, "/") == 0);
		if (same && (sink->events[i].flags & flags) == flags)
			found = true;
	}
	pthread_mutex_unlock(&sink->lock);
	return found;
}

static bool has_root_changed(struct sink* sink, const char* path, bool* idIsZero)
{
	bool found = false;
	*idIsZero = true;
	pthread_mutex_lock(&sink->lock);
	for (size_t i = 0; i < sink->count; i++)
	{
		if (strcmp(sink->events[i].path, path) == 0 && (sink->events[i].flags & kFSEventStreamEventFlagRootChanged))
		{
			found = true;
			if (sink->events[i].id != 0)
				*idIsZero = false;
		}
	}
	pthread_mutex_unlock(&sink->lock);
	return found;
}

static bool any_root_changed(struct sink* sink)
{
	bool any = false;
	pthread_mutex_lock(&sink->lock);
	for (size_t i = 0; i < sink->count; i++)
	{
		if (sink->events[i].flags & kFSEventStreamEventFlagRootChanged)
			any = true;
	}
	pthread_mutex_unlock(&sink->lock);
	return any;
}

// The RootChanged events for `path`, each of which must have the ID 0 (else *idIsZero is false).
static size_t count_root_changed(struct sink* sink, const char* path, bool* idIsZero)
{
	size_t n = 0;
	pthread_mutex_lock(&sink->lock);
	for (size_t i = 0; i < sink->count; i++)
	{
		if (strcmp(sink->events[i].path, path) == 0 && (sink->events[i].flags & kFSEventStreamEventFlagRootChanged))
		{
			n++;
			if (sink->events[i].id != 0)
				*idIsZero = false;
		}
	}
	pthread_mutex_unlock(&sink->lock);
	return n;
}

static size_t event_count(struct sink* sink)
{
	pthread_mutex_lock(&sink->lock);
	size_t count = sink->count;
	pthread_mutex_unlock(&sink->lock);
	return count;
}

static FSEventStreamRef start_stream(const char* path, FSEventStreamCreateFlags flags, struct sink* sink)
{
	CFStringRef cfPath = CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8);
	CFArrayRef paths = CFArrayCreate(NULL, (const void**) &cfPath, 1, &kCFTypeArrayCallBacks);
	FSEventStreamContext context = { 0, sink, NULL, NULL, NULL };
	FSEventStreamRef stream = FSEventStreamCreate(NULL, callback, &context, paths,
		kFSEventStreamEventIdSinceNow, 0.05, flags);
	CFRelease(paths);
	CFRelease(cfPath);

	if (stream == NULL)
	{
		printf("FAIL: FSEventStreamCreate %s\n", path);
		g_failures++;
		return NULL;
	}

	if (sink->queue != NULL)
		FSEventStreamSetDispatchQueue(stream, sink->queue);
	else
		FSEventStreamScheduleWithRunLoop(stream, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);

	if (!FSEventStreamStart(stream))
	{
		printf("FAIL: FSEventStreamStart %s\n", path);
		g_failures++;
	}
	return stream;
}

static void stop_stream(FSEventStreamRef stream)
{
	if (stream == NULL)
		return;
	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
}

// A path that does not exist yet, below a directory that does not exist either: nothing is reported
// before it is created, and everything in it is reported once it is.
static void check_missing_path(const char* name, bool onQueue, FSEventStreamCreateFlags flags)
{
	char top[PATH_MAX], mid[PATH_MAX], leaf[PATH_MAX], file[PATH_MAX], later[PATH_MAX];
	join(top, g_dir, name);
	join(mid, top, "mid");
	join(leaf, mid, "leaf");
	join(file, leaf, "a.txt");
	join(later, leaf, "b.txt");
	const bool fileEvents = (flags & kFSEventStreamCreateFlagFileEvents) != 0;

	struct sink sink;
	dispatch_queue_t queue = NULL;
	if (onQueue)
	{
		queue = dispatch_queue_create("fsevents root changes", DISPATCH_QUEUE_SERIAL);
		dispatch_queue_set_specific(queue, &g_queueKey, &g_queueKey, NULL);
	}
	sink_init(&sink, queue);

	FSEventStreamRef stream = start_stream(leaf, flags, &sink);
	run_for(0.5);
	printf("%s: before the path exists: %zu event(s)\n", name, event_count(&sink));
	CHECK(event_count(&sink) == 0);

	make_dir(top);
	make_dir(mid);
	make_dir(leaf);
	make_file(file);
	run_for(1.0);
	printf("%s: after the directories and a file were created: %zu event(s)\n", name, event_count(&sink));
	if (fileEvents)
	{
		CHECK(has_event(&sink, leaf, kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemIsDir));
		CHECK(has_event(&sink, file, kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemIsFile));
	}
	else
	{
		CHECK(has_event(&sink, leaf, 0));
	}

	size_t before = event_count(&sink);
	make_file(later);
	run_for(1.0);
	CHECK(event_count(&sink) > before);
	if (fileEvents)
		CHECK(has_event(&sink, later, kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemIsFile));
	if (onQueue)
		CHECK(!sink.offQueue);

	stop_stream(stream);
	if (queue != NULL)
		dispatch_release(queue);
}

// The root of a stream with WatchRoot is renamed: RootChanged for the path as given, with ID 0, and
// none for a stream without the flag that watches the same path.
static void check_root_renamed(void)
{
	char top[PATH_MAX], root[PATH_MAX], moved[PATH_MAX];
	join(top, g_dir, "rename-root");
	join(root, top, "root");
	join(moved, top, "root.old");
	make_dir(top);
	make_dir(root);

	struct sink watching, plain;
	sink_init(&watching, NULL);
	sink_init(&plain, NULL);
	FSEventStreamRef withFlag = start_stream(root, kFSEventStreamCreateFlagWatchRoot, &watching);
	FSEventStreamRef without = start_stream(root, 0, &plain);
	run_for(0.3);

	rename_path(root, moved);
	run_for(1.0);

	bool idIsZero;
	CHECK(has_root_changed(&watching, root, &idIsZero));
	CHECK(idIsZero);
	CHECK(!any_root_changed(&plain));

	stop_stream(withFlag);
	stop_stream(without);
}

// A directory above the root is renamed; the root's path now leads nowhere. Then a directory is created
// at the watched path again, and what happens in it is reported.
static void check_ancestor_renamed(void)
{
	char top[PATH_MAX], a[PATH_MAX], a2[PATH_MAX], root[PATH_MAX], file[PATH_MAX];
	join(top, g_dir, "rename-ancestor");
	join(a, top, "a");
	join(a2, top, "a2");
	char ab[PATH_MAX];
	join(ab, a, "b");
	join(root, ab, "root");
	join(file, root, "again.txt");
	make_dir(top);
	make_dir(a);
	make_dir(ab);
	make_dir(root);

	struct sink sink;
	sink_init(&sink, NULL);
	FSEventStreamRef stream = start_stream(root,
		kFSEventStreamCreateFlagWatchRoot | kFSEventStreamCreateFlagFileEvents, &sink);
	run_for(0.3);

	rename_path(a, a2);
	run_for(1.0);
	bool idIsZero;
	CHECK(has_root_changed(&sink, root, &idIsZero));
	CHECK(idIsZero);

	idIsZero = true;
	size_t gone = count_root_changed(&sink, root, &idIsZero);
	make_dir(a);
	make_dir(ab);
	make_dir(root);
	make_file(file);
	run_for(1.0);
	CHECK(has_event(&sink, file, kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemIsFile));
	// The path leads to a directory again: that is a change along it too.
	CHECK(count_root_changed(&sink, root, &idIsZero) > gone);
	CHECK(idIsZero);

	stop_stream(stream);
}

// A root that does not exist yet, with WatchRoot: RootChanged (path as given, ID 0) when it is created,
// then what is created in it.
static void check_missing_root_appears(void)
{
	char top[PATH_MAX], root[PATH_MAX], file[PATH_MAX];
	join(top, g_dir, "appear");
	join(root, top, "root");
	join(file, root, "a.txt");

	struct sink sink;
	sink_init(&sink, NULL);
	FSEventStreamRef stream = start_stream(root,
		kFSEventStreamCreateFlagWatchRoot | kFSEventStreamCreateFlagFileEvents, &sink);
	run_for(0.3);
	CHECK(!any_root_changed(&sink));

	make_dir(top);
	make_dir(root);
	make_file(file);
	run_for(1.0);
	bool idIsZero = true;
	CHECK(count_root_changed(&sink, root, &idIsZero) > 0);
	CHECK(idIsZero);
	CHECK(has_event(&sink, file, kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemIsFile));

	stop_stream(stream);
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
	alarm((unsigned) WAIT_SECONDS * 6);

	// Not /tmp, a symbolic link: macOS reports the resolved path.
	snprintf(g_dir, sizeof(g_dir), "/private/tmp/fsevents-root-changes-%d", (int) getpid());
	if (mkdir(g_dir, 0777) != 0)
	{
		printf("FAIL: mkdir %s\n", g_dir);
		return 1;
	}

	check_missing_path("missing-runloop-files", false, kFSEventStreamCreateFlagFileEvents);
	check_missing_path("missing-queue-files", true, kFSEventStreamCreateFlagFileEvents);
	check_missing_path("missing-runloop-dirs", false, 0);
	check_root_renamed();
	check_ancestor_renamed();
	check_missing_root_appears();

	nftw(g_dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);

	if (g_failures == 0)
		printf("ALL PASS\n");
	else
		printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
