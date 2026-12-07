// FSEventStreamCreateRelativeToDevice creates a stream on the volume mounted at a device. Its paths
// are relative to the root of the volume, and so are the paths of its events.
// - A stream on a device and a path below the volume's root reports a file created there, with a path
//   relative to the volume's root and without a leading slash.
// - FSEventStreamGetDeviceBeingWatched returns the device for such a stream and 0 for any other.
// - FSEventStreamCopyPathsBeingWatched returns the paths without a leading slash, also when they were
//   given with one.
// - A device that is not mounted still gets a stream, which starts and watches that device.
// macOS 10.14.4 and 26.7.3 behave like this (black-box observation, x86_64).
// The test needs a scratch directory on a device listed as mounted; where there is none (mounts that the
// system does not list), it prints SKIP for that part. With several mount points, the first one listed
// is the volume's root.
#include <CoreServices/CoreServices.h>
#include <ftw.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

#define WAIT_SECONDS 20.0

static char g_dir[PATH_MAX];
static char g_expectedPath[PATH_MAX];
static bool g_sawFile = false;
static bool g_sawOtherPath = false;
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
	(void) flags;
	(void) ids;

	for (size_t i = 0; i < count; i++)
	{
		const char* path = ((char**) paths)[i];
		if (strcmp(path, g_expectedPath) == 0)
			g_sawFile = true;
		else if (strstr(path, "relative-to-device-file") != NULL)
			g_sawOtherPath = true;
	}
}

static void run_for(double seconds)
{
	CFAbsoluteTime deadline = CFAbsoluteTimeGetCurrent() + seconds;
	while (CFAbsoluteTimeGetCurrent() < deadline)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
}

// The mount points of the device, which is how many roots a path on it can be relative to.
static int mount_points_of(dev_t device, char* first, size_t size)
{
	struct statfs* mounts = NULL;
	int count = getmntinfo(&mounts, MNT_NOWAIT);
	int found = 0;

	for (int i = 0; i < count; i++)
	{
		struct stat st;
		if (stat(mounts[i].f_mntonname, &st) == 0 && st.st_dev == device)
		{
			if (found == 0)
				snprintf(first, size, "%s", mounts[i].f_mntonname);
			found++;
		}
	}
	return found;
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
	alarm((unsigned) WAIT_SECONDS * 2);

	// A device that is not mounted: a stream all the same.
	{
		const dev_t unmounted = (dev_t) 0x7fff1234;
		CFStringRef root = CFSTR("/");
		CFArrayRef rootPaths = CFArrayCreate(NULL, (const void**) &root, 1, &kCFTypeArrayCallBacks);
		FSEventStreamRef none = FSEventStreamCreateRelativeToDevice(NULL, callback, NULL, unmounted, rootPaths,
			kFSEventStreamEventIdSinceNow, 0.05, 0);
		CHECK(none != NULL);
		if (none != NULL)
		{
			CHECK(FSEventStreamGetDeviceBeingWatched(none) == unmounted);
			FSEventStreamScheduleWithRunLoop(none, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
			CHECK(FSEventStreamStart(none));
			run_for(0.2);
			FSEventStreamStop(none);
			FSEventStreamInvalidate(none);
			FSEventStreamRelease(none);
		}
		CFRelease(rootPaths);
	}

	// A scratch directory on a device listed as mounted.
	static const char* const bases[] = { "/private/var/tmp", "/var/tmp", "/tmp" };
	struct stat st;
	char mount[PATH_MAX] = "";
	int mounts = 0;
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && mounts == 0; i++)
	{
		snprintf(g_dir, sizeof(g_dir), "%s/fsevents-device-%d", bases[i], (int) getpid());
		if (mkdir(g_dir, 0777) != 0)
			continue;
		CHECK(stat(g_dir, &st) == 0);
		mounts = mount_points_of(st.st_dev, mount, sizeof(mount));
		if (mounts == 0)
			rmdir(g_dir);
	}
	if (mounts == 0)
	{
		printf("SKIP: no scratch directory is on a device listed as mounted\n");
		if (g_failures == 0)
			printf("ALL PASS\n");
		return g_failures == 0 ? 0 : 1;
	}

	printf("scratch directory %s on the volume mounted at %s\n", g_dir, mount);

	// The directory's path relative to the volume's root; it is given with a leading slash, and the
	// stream's paths and event paths have none.
	const char* relative = g_dir;
	if (strcmp(mount, "/") != 0)
	{
		CHECK(strncmp(g_dir, mount, strlen(mount)) == 0);
		relative = g_dir + strlen(mount);
	}
	const char* unslashed = relative;
	while (*unslashed == '/')
		unslashed++;
	snprintf(g_expectedPath, sizeof(g_expectedPath), "%s/relative-to-device-file", unslashed);

	CFStringRef cfRelative = CFStringCreateWithCString(NULL, relative, kCFStringEncodingUTF8);
	CFStringRef cfUnslashed = CFStringCreateWithCString(NULL, unslashed, kCFStringEncodingUTF8);
	CFArrayRef paths = CFArrayCreate(NULL, (const void**) &cfRelative, 1, &kCFTypeArrayCallBacks);

	FSEventStreamRef stream = FSEventStreamCreateRelativeToDevice(NULL, callback, NULL, st.st_dev, paths,
		kFSEventStreamEventIdSinceNow, 0.05, kFSEventStreamCreateFlagFileEvents);
	CHECK(stream != NULL);
	if (stream == NULL)
		return 1;

	CHECK(FSEventStreamGetDeviceBeingWatched(stream) == st.st_dev);

	CFArrayRef watched = FSEventStreamCopyPathsBeingWatched(stream);
	CHECK(watched != NULL && CFArrayGetCount(watched) == 1 && CFEqual(CFArrayGetValueAtIndex(watched, 0), cfUnslashed));
	if (watched != NULL)
		CFRelease(watched);

	FSEventStreamScheduleWithRunLoop(stream, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
	CHECK(FSEventStreamStart(stream));
	run_for(0.3);

	char file[PATH_MAX];
	snprintf(file, sizeof(file), "%s/relative-to-device-file", g_dir);
	FILE* f = fopen(file, "w");
	CHECK(f != NULL);
	if (f != NULL)
	{
		fputs("x", f);
		fclose(f);
	}
	run_for(1.0);

	printf("expected the event path %s\n", g_expectedPath);
	CHECK(g_sawFile);
	CHECK(!g_sawOtherPath);

	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);

	// A stream of the other kind watches no device.
	FSEventStreamRef plain = FSEventStreamCreate(NULL, callback, NULL, paths, kFSEventStreamEventIdSinceNow, 0.05, 0);
	CHECK(plain != NULL);
	if (plain != NULL)
	{
		CHECK(FSEventStreamGetDeviceBeingWatched(plain) == 0);
		FSEventStreamRelease(plain);
	}

	CFRelease(paths);
	CFRelease(cfRelative);
	CFRelease(cfUnslashed);
	nftw(g_dir, remove_entry, 16, FTW_DEPTH | FTW_PHYS);

	if (g_failures == 0)
		printf("ALL PASS\n");
	else
		printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
