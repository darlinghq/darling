// CFLAGS: -DDARLING=1 -framework CoreFoundation -framework NetFS
// Copyright (C) 2026 Lubos Dolezel
//
// The NetFS functions that the framework headers declare. Darling cannot mount
// network volumes, so the checks under DARLING state Darling's answers, not
// macOS's. A Mac gets only the string conversion, which mounts nothing and
// shows no dialog.

#include <NetFS/NetFS.h>
#include <NetFS/NetFSPlugin.h>
#include <NetFS/NetFSUtil.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main(void)
{
	char *string = NetFSCFStringtoCString(CFSTR("share"));
	CHECK(string != NULL && strcmp(string, "share") == 0);
	free(string);

#ifdef DARLING
	CFURLRef url = CFURLCreateWithString(NULL, CFSTR("smb://server.invalid/share"), NULL);

	CFArrayRef mountpoints = (CFArrayRef) 1;
	CHECK(NetFSMountURLSync(url, NULL, NULL, NULL, NULL, NULL, &mountpoints) == ENOSYS);
	CHECK(mountpoints == NULL);
	CHECK(NetFSMountURLSync(url, NULL, NULL, NULL, NULL, NULL, NULL) == ENOSYS);

	__block int reports = 0;
	dispatch_queue_t queue = dispatch_queue_create("netfs_no_mount", NULL);
	AsyncRequestID request = (AsyncRequestID) 1;
	CHECK(NetFSMountURLAsync(url, NULL, NULL, NULL, NULL, NULL, &request, queue,
		^(int status, AsyncRequestID requestID, CFArrayRef paths) { reports++; }) == ENOSYS);
	CHECK(request == NULL);
	dispatch_sync(queue, ^{});
	CHECK(reports == 0);
	dispatch_release(queue);

	CHECK(NetFSMountURLCancel(request) == EINVAL);
	CHECK(NetFSMountURLProbe(CFSTR("server.invalid")) == NULL);
	CHECK(NetFSCopyURLForRemountingVolume(url) == NULL);

	void *object = (void *) 1;
	CHECK(NetFS_CreateInterface(NULL, NULL) == NULL);
	REFIID iid = { 0 };
	CHECK(NetFSQueryInterface(NULL, iid, &object) == E_NOINTERFACE);
	CHECK(object == NULL);
	CHECK(NetFSInterface_AddRef(NULL) == 0);
	CHECK(NetFSInterface_Release(NULL) == 0);

	CFRelease(url);
#endif
	if (!failures)
		printf("PASS\n");
	return failures;
}
