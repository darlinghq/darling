// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

struct completion {
	unsigned count;
	OSStatus status;
	FSFileOperationStage stage;
};

static void completed(FSFileOperationRef operation, const FSRef* item, FSFileOperationStage stage,
	OSStatus status, CFDictionaryRef details, void* context)
{
	struct completion* state = context;
	if (stage == kFSOperationStageComplete)
	{
		++state->count;
		state->status = status;
		state->stage = stage;
	}
}

static void path_completed(FSFileOperationRef operation, const char* item, FSFileOperationStage stage,
	OSStatus status, CFDictionaryRef details, void* context)
{
	completed(operation, NULL, stage, status, details, context);
}

static void path_refused(FSFileOperationRef operation, const char* item, FSFileOperationStage stage,
	OSStatus status, CFDictionaryRef details, void* context)
{
	// an empty item leaves the count at zero
	if (item && *item)
		completed(operation, NULL, stage, status, details, context);
}

int main(void)
{
	char dir[] = "/tmp/carbon-copy.XXXXXX";
	CHECK(mkdtemp(dir) != NULL);
	char source[256], destination[256];
	snprintf(source, sizeof(source), "%s/source", dir);
	int fd = creat(source, 0600);
	CHECK(fd >= 0);
	CHECK(write(fd, "abc", 3) == 3 && close(fd) == 0);

	FSRef root, ref;
	CHECK(FSPathMakeRef((const UInt8*) dir, &root, NULL) == noErr);
	for (unsigned i = 0; i < 4; ++i)
	{
		struct completion completion = {0, 0, 0};
		FSFileOperationClientContext context = {0, &completion, NULL, NULL, NULL};
		FSFileOperationRef operation = FSFileOperationCreate(kCFAllocatorDefault);
		CHECK(operation && CFGetTypeID(operation) == FSFileOperationGetTypeID());
		CFRunLoopRef loop = CFRunLoopGetCurrent();
		CHECK(FSFileOperationScheduleWithRunLoop(operation, loop, kCFRunLoopDefaultMode) == noErr);
		CHECK(FSPathMakeRef((const UInt8*) source, &ref, NULL) == noErr);
		OSStatus error;
		switch (i)
		{
			case 0: error = FSCopyObjectAsync(operation, &ref, &root, CFSTR("new"), 0, completed, 0.1, &context); break;
			case 1: error = FSMoveObjectAsync(operation, &ref, &root, CFSTR("new"), 0, completed, 0.1, &context); break;
			case 2: error = FSPathCopyObjectAsync(operation, source, dir, CFSTR("new"), 0, path_completed, 0.1, &context); break;
			default: error = FSPathMoveObjectAsync(operation, source, dir, CFSTR("new"), 0, path_completed, 0.1, &context); break;
		}
		CHECK(error == noErr);
		for (unsigned n = 0; n < 100 && !completion.count; ++n)
			CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
		CHECK(completion.count == 1 && completion.status == noErr);
		FSFileOperationStage stage = 0;
		void* info = NULL;
		OSStatus status = 0;
		CHECK(FSFileOperationCopyStatus(operation, NULL, &stage, &status, NULL, &info) == noErr && stage == completion.stage);
		CHECK(FSPathFileOperationCopyStatus(operation, NULL, &stage, &status, NULL, &info) == noErr && status == noErr);
		CHECK(FSFileOperationCancel(NULL) != noErr);
		CHECK(FSFileOperationUnscheduleFromRunLoop(operation, loop, kCFRunLoopDefaultMode) == noErr);
		CFRelease(operation);
		snprintf(destination, sizeof(destination), "%s/new", dir);
		CHECK(access(destination, F_OK) == 0);
		if (i & 1)
			CHECK(rename(destination, source) == 0);
		else
			CHECK(unlink(destination) == 0);
	}
	// A refused copy leaves the destination alone, and its one callback still names an item
	snprintf(destination, sizeof(destination), "%s/kept", dir);
	fd = creat(destination, 0600);
	CHECK(fd >= 0);
	CHECK(write(fd, "keep", 4) == 4 && close(fd) == 0);
	struct completion refused = {0, 0, 0};
	FSFileOperationClientContext context = {0, &refused, NULL, NULL, NULL};
	FSFileOperationRef operation = FSFileOperationCreate(kCFAllocatorDefault);
	CHECK(operation);
	CHECK(FSFileOperationScheduleWithRunLoop(operation, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode) == noErr);
	CHECK(FSPathCopyObjectAsync(operation, source, dir, CFSTR("kept"), 0, path_refused, 0.1, &context) == noErr);
	for (unsigned n = 0; n < 100 && !refused.count; ++n)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
	CHECK(refused.count == 1 && refused.status == dupFNErr);
	CHECK(FSFileOperationUnscheduleFromRunLoop(operation, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode) == noErr);
	CFRelease(operation);
	struct stat kept;
	CHECK(stat(destination, &kept) == 0 && kept.st_size == 4);
	CHECK(unlink(destination) == 0);
	CHECK(unlink(source) == 0 && rmdir(dir) == 0);
	return 0;
}
