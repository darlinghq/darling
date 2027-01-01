// Copyright (C) 2026 Lubos Dolezel
//
// A stream on a tree of 24,000 directories, more than are watched before FSEventStreamCreate() returns:
// - a file created in any directory before the stream is started is reported once it is started, by its
//   path or by an event for its directory, and a directory without a change is not reported;
// - so is a file created in a new directory;
// - after that, the files created in the directories are reported by their paths;
// - so is a file in a directory whose modification time was set back, and one in a directory that was
//   moved before the start;
// - streams that are stopped or invalidated right after the start are freed, once each, by the last
//   FSEventStreamRelease(), and none of them calls back afterwards;
// - a stream that is stopped and started again reports all directories;
// - FSEventStreamFlushSync() right after the start delivers all changes.
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define OUTER 120
#define INNER 200
#ifndef WAIT_SECONDS
#define WAIT_SECONDS 60
#endif
// Every tenth outer directory is moved. The last inner directory of each is never changed.
#define MOVED 10

static char g_top[1024];
static unsigned char g_directory[OUTER][INNER], g_file[OUTER][INNER], g_moved[OUTER][INNER], g_rescan[OUTER][INNER];
static int g_callbacks;
static bool g_newDirectory;
static int g_failures, g_freed;
static dispatch_queue_t g_queue;

static void expect(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		g_failures++;
}

static void callback(ConstFSEventStreamRef stream, void* info, size_t count, void* paths, const FSEventStreamEventFlags* flags, const FSEventStreamEventId* ids)
{
	const size_t length = strlen(g_top);
	__atomic_add_fetch(&g_callbacks, 1, __ATOMIC_SEQ_CST);
	for (size_t i = 0; i < count; i++)
	{
		const char* path = ((char**) paths)[i];
		int outer, inner, end = 0;
		if (strncmp(path, g_top, length) != 0)
			continue;
		path += length;
		if (strcmp(path, "/o0/new/file") == 0 || (strcmp(path, "/o0") == 0 && (flags[i] & kFSEventStreamEventFlagMustScanSubDirs)))
			g_newDirectory = true;
		if (sscanf(path, "/m%d/i%d", &outer, &inner) == 2 && outer < OUTER && inner < INNER)
			g_moved[outer][inner] = 1;
		if (sscanf(path, "/o%d/i%d%n", &outer, &inner, &end) != 2 || outer >= OUTER || inner >= INNER)
			continue;
		if (path[end] == 0 || strcmp(path + end, "/") == 0)
		{
			g_directory[outer][inner] = 1;
			if (flags[i] & kFSEventStreamEventFlagMustScanSubDirs)
				g_rescan[outer][inner] = 1;
		}
		else
			g_file[outer][inner] = 1;
	}
}

static void contextRelease(const void* info)
{
	__atomic_add_fetch(&g_freed, 1, __ATOMIC_SEQ_CST);
}

static FSEventStreamRef newStream(void)
{
	FSEventStreamContext context = { .release = contextRelease };
	CFStringRef path = CFStringCreateWithCString(NULL, g_top, kCFStringEncodingUTF8);
	CFArrayRef paths = CFArrayCreate(NULL, (const void**) &path, 1, &kCFTypeArrayCallBacks);
	FSEventStreamRef stream = FSEventStreamCreate(NULL, callback, &context, paths, kFSEventStreamEventIdSinceNow, 0.05, kFSEventStreamCreateFlagFileEvents);
	CFRelease(paths);
	CFRelease(path);
	FSEventStreamSetDispatchQueue(stream, g_queue);
	return stream;
}

static void makeFiles(const char* name, int step)
{
	char path[1200];
	for (int i = 0; i < OUTER * INNER; i += step)
	{
		if (i % INNER == INNER - 1)
			continue;
		snprintf(path, sizeof(path), "%s/o%d/i%d/%s", g_top, i / INNER, i % INNER, name);
		int fd = open(path, O_CREAT | O_WRONLY, 0644);
		if (fd >= 0)
			close(fd);
	}
}

// Waits until each directory (or every step-th) was reported; returns how many were not.
static int missing(bool filesOnly, int step, int seconds)
{
	__block int count = 0;
	for (int tenths = 0; tenths <= seconds * 10; tenths++)
	{
		dispatch_sync(g_queue, ^{
			count = 0;
			for (int i = 0; i < OUTER * INNER; i += step)
				count += i % INNER != INNER - 1 && !(g_file[i / INNER][i % INNER] || (!filesOnly && g_directory[i / INNER][i % INNER]));
		});
		if (count == 0 || seconds == 0)
			break;
		usleep(100000);
	}
	return count;
}

static void forget(void)
{
	dispatch_sync(g_queue, ^{
		memset(g_directory, 0, sizeof(g_directory));
		memset(g_file, 0, sizeof(g_file));
		memset(g_rescan, 0, sizeof(g_rescan));
	});
}

// How many directories were reported although nothing in them changed.
static int unchangedReported(void)
{
	__block int count = 0;
	dispatch_sync(g_queue, ^{
		for (int o = 0; o < OUTER; o++)
			count += g_file[o][INNER - 1] || g_directory[o][INNER - 1];
	});
	return count;
}

static void end(FSEventStreamRef stream)
{
	FSEventStreamStop(stream);
	FSEventStreamInvalidate(stream);
	FSEventStreamRelease(stream);
}

int main(void)
{
	char path[1200], text[200];
	const char* tmp = getenv("TMPDIR");
	char dir[1024];
	snprintf(dir, sizeof(dir), "%s/fsevents-large-XXXXXX", tmp ? tmp : "/tmp");
	if (!mkdtemp(dir) || !realpath(dir, g_top))
		return 1;
	for (int o = 0; o < OUTER; o++)
	{
		snprintf(path, sizeof(path), "%s/o%d", g_top, o);
		mkdir(path, 0755);
		for (int i = 0; i < INNER; i++)
		{
			snprintf(path, sizeof(path), "%s/o%d/i%d", g_top, o, i);
			mkdir(path, 0755);
		}
	}
	sleep(1);
	g_queue = dispatch_queue_create("callbacks", DISPATCH_QUEUE_SERIAL);

	FSEventStreamRef stream = newStream();
	makeFiles("before", 1);
	snprintf(path, sizeof(path), "%s/o0/new", g_top);
	mkdir(path, 0755);
	strcat(path, "/file");
	close(open(path, O_CREAT | O_WRONLY, 0644));
	FSEventStreamStart(stream);
	int left = missing(false, 1, WAIT_SECONDS);
	snprintf(text, sizeof(text), "changes before the start are reported (%d directories missing)", left);
	expect(left == 0, text);
	left = unchangedReported();
	snprintf(text, sizeof(text), "directories without a change are not reported (%d of %d)", left, OUTER);
	expect(left == 0, text);
	__block bool newDirectory;
	dispatch_sync(g_queue, ^{ newDirectory = g_newDirectory; });
	expect(newDirectory, "a file in a new directory is reported");

	forget();
	makeFiles("after", 10);
	left = missing(true, 10, WAIT_SECONDS);
	snprintf(text, sizeof(text), "later files are reported by their paths (%d missing)", left);
	expect(left == 0, text);
	end(stream);
	expect(g_freed == 1, "the stream is freed by its last release");

	struct timespec from, to;
	clock_gettime(CLOCK_MONOTONIC, &from);
	for (int i = 0; i < 20; i++)
	{
		stream = newStream();
		FSEventStreamStart(stream);
		if (i % 2)
			usleep(i * 1000);
		if (i % 4 < 2)
			end(stream);
		else
		{
			FSEventStreamInvalidate(stream);
			FSEventStreamStop(stream);
			FSEventStreamRelease(stream);
		}
		if (g_freed != i + 2)
			break;
	}
	clock_gettime(CLOCK_MONOTONIC, &to);
	snprintf(text, sizeof(text), "streams that end during the walk are freed (%d of 20)", g_freed - 1);
	expect(g_freed == 21, text);
	dispatch_sync(g_queue, ^{});
	const int callbacks = g_callbacks;
	makeFiles("nobody", 100);
	usleep(500000);
	expect(g_callbacks == callbacks, "a freed stream does not call back");
	printf("# time 20 short streams %.0f ms\n", (to.tv_sec - from.tv_sec) * 1e3 + (to.tv_nsec - from.tv_nsec) / 1e6);

	forget();
	stream = newStream();
	makeFiles("paused", 1);
	FSEventStreamStart(stream);
	FSEventStreamStop(stream);
	FSEventStreamStart(stream);
	left = missing(false, 1, WAIT_SECONDS);
	snprintf(text, sizeof(text), "a stream that is started again reports all changes (%d missing)", left);
	expect(left == 0, text);
	end(stream);

	forget();
	sleep(1);
	stream = newStream();
	makeFiles("flush", 1);
	FSEventStreamStart(stream);
	FSEventStreamFlushSync(stream);
	left = missing(false, 1, 0);
	snprintf(text, sizeof(text), "a flush delivers all changes (%d missing)", left);
	expect(left == 0, text);
	end(stream);

	forget();
	sleep(1);
	stream = newStream();
	const struct timeval past[2] = { { 1000000000, 0 }, { 1000000000, 0 } };
	// Every fourth directory: each one queues three events, and the kernel keeps at most 16,384.
	makeFiles("unpacked", 4);
	for (int i = 0; i < OUTER * INNER; i += 4)
	{
		if (i % INNER == INNER - 1)
			continue;
		snprintf(path, sizeof(path), "%s/o%d/i%d", g_top, i / INNER, i % INNER);
		utimes(path, past);
	}
	for (int o = 0; o < OUTER; o += MOVED)
	{
		char to[1200];
		snprintf(path, sizeof(path), "%s/o%d", g_top, o);
		snprintf(to, sizeof(to), "%s/m%d", g_top, o);
		rename(path, to);
	}
	FSEventStreamStart(stream);
	int notMoved = 0;
	for (int tenths = 0; tenths < WAIT_SECONDS * 10; tenths++)
	{
		__block int count = 0;
		__block int lost = 0;
		dispatch_sync(g_queue, ^{
			for (int i = 0; i < OUTER * INNER; i += 4)
			{
				const int o = i / INNER, n = i % INNER;
				if (n == INNER - 1)
					continue;
				if (o % MOVED == 0)
					lost += !g_moved[o][n] && !g_file[o][n];
				else
					count += !g_file[o][n] && !g_rescan[o][n]; // utimes() itself is reported for the directory
			}
		});
		left = count;
		notMoved = lost;
		if (left == 0 && notMoved == 0)
			break;
		usleep(100000);
	}
	snprintf(text, sizeof(text), "directories whose modification time was set back are reported (%d missing)", left);
	expect(left == 0, text);
	snprintf(text, sizeof(text), "changes in directories that were moved are reported (%d missing)", notMoved);
	expect(notMoved == 0, text);
	end(stream);

	pid_t child = fork();
	if (child == 0)
	{
		execl("/bin/rm", "rm", "-rf", g_top, NULL);
		_exit(127);
	}
	waitpid(child, NULL, 0);
	printf("%s\n", g_failures ? "FAILED" : "ALL PASS");
	return g_failures != 0;
}
