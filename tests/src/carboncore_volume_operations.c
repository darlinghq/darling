// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static unsigned callbacks;

static void mount_complete(FSVolumeOperation operation, void* context, OSStatus error, FSVolumeRefNum volume)
{
	if (context == &callbacks && error == nsvErr)
		++callbacks;
}

static void unmount_complete(FSVolumeOperation operation, void* context, OSStatus error, FSVolumeRefNum volume, pid_t pid)
{
	mount_complete(operation, context, error, volume);
}

int main(void)
{
	FSVolumeOperation operation = NULL;
	CHECK(FSCreateVolumeOperation(&operation) == noErr && operation);
	FSVolumeMountUPP mount = NewFSVolumeMountUPP(mount_complete);
	FSVolumeUnmountUPP unmount = NewFSVolumeUnmountUPP(unmount_complete);
	FSVolumeEjectUPP eject = NewFSVolumeEjectUPP(unmount_complete);
	InvokeFSVolumeMountUPP(operation, &callbacks, nsvErr, 0, mount);
	InvokeFSVolumeUnmountUPP(operation, &callbacks, nsvErr, 0, 0, unmount);
	InvokeFSVolumeEjectUPP(operation, &callbacks, nsvErr, 0, 0, eject);
	CHECK(callbacks == 3);
	FSVolumeRefNum volume = 0;
	CHECK(FSMountLocalVolumeSync(NULL, NULL, &volume, 0) != noErr);
	CHECK(FSMountServerVolumeSync(NULL, NULL, NULL, NULL, &volume, 0) != noErr);
	CFRunLoopRef loop = CFRunLoopGetCurrent();
	CHECK(FSMountLocalVolumeAsync(NULL, NULL, operation, &callbacks, 0, mount, loop, kCFRunLoopDefaultMode) != noErr);
	CHECK(FSMountServerVolumeAsync(NULL, NULL, NULL, NULL, operation, &callbacks, 0, mount, loop, kCFRunLoopDefaultMode) != noErr);
	CHECK(FSUnmountVolumeAsync(0, 0, NULL, &callbacks, unmount, loop, kCFRunLoopDefaultMode) != noErr);
	CHECK(FSEjectVolumeAsync(0, 0, NULL, &callbacks, eject, loop, kCFRunLoopDefaultMode) != noErr);
	OSStatus error = 0;
	FSMountStatus mounting = 0;
	FSUnmountStatus unmounting = 0;
	FSEjectStatus ejecting = 0;
	CHECK(FSGetAsyncMountStatus(NULL, &mounting, &error, &volume, NULL) != noErr);
	CHECK(FSGetAsyncUnmountStatus(NULL, &unmounting, &error, &volume, NULL, NULL) != noErr);
	CHECK(FSGetAsyncEjectStatus(NULL, &ejecting, &error, &volume, NULL, NULL) != noErr);
	CHECK(FSCancelVolumeOperation(NULL) != noErr);

	// A volume that does not exist: the callback comes once, on the run loop, and unmounts nothing
	callbacks = 0;
	CHECK(FSUnmountVolumeAsync(-32767, 0, operation, &callbacks, unmount, loop, kCFRunLoopDefaultMode) == noErr);
	CHECK(callbacks == 0);
	for (unsigned i = 0; i < 100 && !callbacks; ++i)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
	CHECK(callbacks == 1);
	CHECK(FSGetAsyncUnmountStatus(operation, &unmounting, &error, &volume, NULL, NULL) == noErr);
	CHECK(unmounting == kAsyncUnmountComplete && error == nsvErr);
	CHECK(FSCancelVolumeOperation(operation) != noErr);
	CHECK(FSDisposeVolumeOperation(operation) == noErr);
	DisposeFSVolumeMountUPP(mount);
	DisposeFSVolumeUnmountUPP(unmount);
	DisposeFSVolumeEjectUPP(eject);
	return 0;
}
