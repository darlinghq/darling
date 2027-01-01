// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void)
{
	MPTaskID cursor = NULL;
	CHECK(MPGetNextTaskID(NULL, &cursor) == noErr && cursor != NULL);
	CHECK(MPGetNextTaskID(NULL, NULL) != noErr);
	MPCpuID cpu = NULL;
	CHECK(MPGetNextCpuID(NULL, &cpu) == noErr && cpu != NULL);

	// QUIRK: exception handlers, debuggers and task state are not offered; the values are those of Mac OS X 10.14.4
	MPQueueID queue = NULL;
	CHECK(MPCreateQueue(&queue) == noErr);
	MPTaskID task = MPCurrentTaskID();
	CHECK(MPSetExceptionHandler(task, queue) == kMPInsufficientResourcesErr);
	CHECK(MPThrowException(task, kTrapException) == unimpErr);
	CHECK(MPDisposeTaskException(task, 0) == kMPInsufficientResourcesErr);
	MPTaskInfo info = {0};
	info.version = kMPTaskInfoVersion;
	CHECK(MPExtractTaskState(task, kMPTaskStateTaskInfo, &info) == kMPInsufficientResourcesErr);
	CHECK(MPSetTaskState(task, kMPTaskStateTaskInfo, &info) == kMPInsufficientResourcesErr);
	CHECK(MPRegisterDebugger(queue, kMPLowLevelDebugger) == unimpErr);
	CHECK(MPUnregisterDebugger(queue) == unimpErr);
	CHECK(MPDeleteQueue(queue) == noErr);
	return 0;
}
