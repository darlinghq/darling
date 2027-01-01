/*
 This file is part of Darling.

 Copyright (C) 2021 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#include <NetFS/NetFS.h>
#include <NetFS/NetFSPlugin.h>
#include <NetFS/NetFSUtil.h>
#import <Foundation/Foundation.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* GetCompleteMountURL(void)
{
    if (verbose) puts("STUB: GetCompleteMountURL called");
    return NULL;
}

void* GetURLFromURLRemountInfo(void)
{
    if (verbose) puts("STUB: GetURLFromURLRemountInfo called");
    return NULL;
}

void* GetURLRemountInfo(void)
{
    if (verbose) puts("STUB: GetURLRemountInfo called");
    return NULL;
}

void* GetURLRemountInfoSize(void)
{
    if (verbose) puts("STUB: GetURLRemountInfoSize called");
    return NULL;
}

void* MountCompleteURL(void)
{
    if (verbose) puts("STUB: MountCompleteURL called");
    return NULL;
}

void* MountServerURL(void)
{
    if (verbose) puts("STUB: MountServerURL called");
    return NULL;
}

void* MountURLWithAuthentication(void)
{
    if (verbose) puts("STUB: MountURLWithAuthentication called");
    return NULL;
}

void* NetFSClearAllURLApprovals(void)
{
    if (verbose) puts("STUB: NetFSClearAllURLApprovals called");
    return NULL;
}

void* NetFSCopyHostAndPort(void)
{
    if (verbose) puts("STUB: NetFSCopyHostAndPort called");
    return NULL;
}

void* NetFSCopyNormalizedURLString(void)
{
    if (verbose) puts("STUB: NetFSCopyNormalizedURLString called");
    return NULL;
}

void* NetFSGetMountInfo(void)
{
    if (verbose) puts("STUB: NetFSGetMountInfo called");
    return NULL;
}

void* NetFSGetMountInfoByFSID(void)
{
    if (verbose) puts("STUB: NetFSGetMountInfoByFSID called");
    return NULL;
}

void* NetFSGetSupportedSchemes(void)
{
    if (verbose) puts("STUB: NetFSGetSupportedSchemes called");
    return NULL;
}

void* NetFSGetURLApprovalState(void)
{
    if (verbose) puts("STUB: NetFSGetURLApprovalState called");
    return NULL;
}

void* NetFSLogToMessageTracer(void)
{
    if (verbose) puts("STUB: NetFSLogToMessageTracer called");
    return NULL;
}

void* NetFSMountURLWithAuthenticationSync(void)
{
    if (verbose) puts("STUB: NetFSMountURLWithAuthenticationSync called");
    return NULL;
}

void* NetFSSetURLApprovalState(void)
{
    if (verbose) puts("STUB: NetFSSetURLApprovalState called");
    return NULL;
}

void* PremountHomeDirectoryWithAuthentication(void)
{
    if (verbose) puts("STUB: PremountHomeDirectoryWithAuthentication called");
    return NULL;
}

void* RemountInfoQueryInterface(void)
{
    if (verbose) puts("STUB: RemountInfoQueryInterface called");
    return NULL;
}

void* UnmountServerURL(void)
{
    if (verbose) puts("STUB: UnmountServerURL called");
    return NULL;
}

void* netfs_Cancel(void)
{
    if (verbose) puts("STUB: netfs_Cancel called");
    return NULL;
}

void* netfs_CancelAsyncMount(void)
{
    if (verbose) puts("STUB: netfs_CancelAsyncMount called");
    return NULL;
}

void* netfs_CloseSession(void)
{
    if (verbose) puts("STUB: netfs_CloseSession called");
    return NULL;
}

void* netfs_ConnectToServerAsync(void)
{
    if (verbose) puts("STUB: netfs_ConnectToServerAsync called");
    return NULL;
}

void* netfs_ConnectToServerSync(void)
{
    if (verbose) puts("STUB: netfs_ConnectToServerSync called");
    return NULL;
}

void* netfs_CreateSessionRef(void)
{
    if (verbose) puts("STUB: netfs_CreateSessionRef called");
    return NULL;
}

void* netfs_CreateURL(void)
{
    if (verbose) puts("STUB: netfs_CreateURL called");
    return NULL;
}

void* netfs_EnumerateShares(void)
{
    if (verbose) puts("STUB: netfs_EnumerateShares called");
    return NULL;
}

void* netfs_GetServerInfo(void)
{
    if (verbose) puts("STUB: netfs_GetServerInfo called");
    return NULL;
}

void* netfs_Mount(void)
{
    if (verbose) puts("STUB: netfs_Mount called");
    return NULL;
}

void* netfs_MountURLWithAuthenticationAsync(void)
{
    if (verbose) puts("STUB: netfs_MountURLWithAuthenticationAsync called");
    return NULL;
}

void* netfs_MountURLWithAuthenticationSync(void)
{
    if (verbose) puts("STUB: netfs_MountURLWithAuthenticationSync called");
    return NULL;
}

void* netfs_OpenSession(void)
{
    if (verbose) puts("STUB: netfs_OpenSession called");
    return NULL;
}

void* netfs_ParseURL(void)
{
    if (verbose) puts("STUB: netfs_ParseURL called");
    return NULL;
}

void* netfs_log_message_tracer(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer called");
    return NULL;
}

void* netfs_log_message_tracer_auth_type(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_auth_type called");
    return NULL;
}

void* netfs_log_message_tracer_automounted(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_automounted called");
    return NULL;
}

void* netfs_log_message_tracer_executable_name(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_executable_name called");
    return NULL;
}

void* netfs_log_message_tracer_result(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_result called");
    return NULL;
}

void* netfs_log_message_tracer_result_on_fail(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_result_on_fail called");
    return NULL;
}

void* netfs_log_message_tracer_scheme(void)
{
    if (verbose) puts("STUB: netfs_log_message_tracer_scheme called");
    return NULL;
}

int NetFSUnmountHomeDirectory(const char* home, const char* path, uid_t uid, int flags) {
	if (verbose) puts("STUB: NetFSUnmountHomeDirectory called");
	return -1;
};

int NetFSMountHomeDirectoryWithAuthentication(const char* url, const char* home, const char* path, uid_t uid, size_t mount_dir_length, const char* mount_dir, const char* username, const char* authenticator, int flags, unsigned int* out_was_remounted) {
	if (verbose) puts("STUB: NetFSMountHomeDirectoryWithAuthentication called");
	return -1;
};

// Darling cannot mount network volumes, so every mount request is refused.
// GUESS: ENOSYS. The header allows any errno. ENOTSUP, EINVAL and EAUTH are avoided
// because callers read them as a request for credentials.
int NetFSMountURLSync(CFURLRef url, CFURLRef mountpath, CFStringRef user, CFStringRef passwd,
	CFMutableDictionaryRef open_options, CFMutableDictionaryRef mount_options,
	CFArrayRef *mountpoints)
{
	if (mountpoints)
		*mountpoints = NULL;
	return ENOSYS;
}

// GUESS: a request refused at once does not call mount_report. The header covers a
// finished mount and a cancelled request, not this case.
int NetFSMountURLAsync(CFURLRef url, CFURLRef mountpath, CFStringRef user, CFStringRef passwd,
	CFMutableDictionaryRef open_options, CFMutableDictionaryRef mount_options,
	AsyncRequestID *requestID, dispatch_queue_t dispatchq, NetFSMountURLBlock mount_report)
{
	if (requestID)
		*requestID = NULL;
	return ENOSYS;
}

// GUESS: EINVAL, since no request can be pending.
int NetFSMountURLCancel(AsyncRequestID requestID)
{
	return EINVAL;
}

CFStringRef NetFSMountURLProbe(CFStringRef hostname)
{
	return NULL;
}

// No path is on a volume mounted by this framework.
CFURLRef NetFSCopyURLForRemountingVolume(CFURLRef localPathURL)
{
	return NULL;
}

// GUESS: UTF-8. The header only says that the string is allocated with malloc().
char *NetFSCFStringtoCString(CFStringRef string)
{
	const char *utf8 = [(NSString *)string UTF8String];
	return utf8 ? strdup(utf8) : NULL;
}

// NetFS_CreateInterface never makes an interface, so there is no reference to count.
ULONG NetFSInterface_AddRef(void *interface)
{
	return 0;
}

ULONG NetFSInterface_Release(void *interface)
{
	return 0;
}

NetFSInterface *NetFS_CreateInterface(CFUUIDRef factoryID, void *interfaceFTbl)
{
	return NULL;
}

HRESULT NetFSQueryInterface(void *interface, REFIID iid, LPVOID *ppv)
{
	if (ppv)
		*ppv = NULL;
	return E_NOINTERFACE;
}
