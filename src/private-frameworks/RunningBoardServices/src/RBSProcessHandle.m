/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#import <RunningBoardServices/RunningBoardServices.h>
#import "RBSInternal.h"
#import <Foundation/NSError.h>
#import <Foundation/NSSet.h>
#import <Foundation/NSString.h>
#include <errno.h>
#include <libproc.h>
#include <mach/mach.h>
#include <signal.h>
#include <sys/proc.h>
#include <sys/proc_info.h>
#include <unistd.h>

@implementation RBSProcessIdentifier
+ (RBSProcessIdentifier *)identifierWithPid:(pid_t)pid
{
	RBSProcessIdentifier *identifier = [[[self alloc] init] autorelease];
	identifier->_pid = pid;
	return identifier;
}

- (BOOL)isEqual:(id)object
{
	return self == object ||
	       ([object isKindOfClass:[RBSProcessIdentifier class]] && ((RBSProcessIdentifier *)object)->_pid == _pid);
}

- (NSUInteger)hash
{
	return (NSUInteger)_pid;
}
@end

@implementation RBSProcessEndowmentInfo
@synthesize endowmentNamespace = _endowmentNamespace;
@synthesize environment = _environment;

- (void)dealloc
{
	[_endowmentNamespace release];
	[_environment release];
	[super dealloc];
}
@end

@implementation RBSProcessState
@synthesize taskState = _taskState;
@synthesize endowmentNamespaces = _endowmentNamespaces;
@synthesize endowmentInfos = _endowmentInfos;

- (void)dealloc
{
	[_endowmentNamespaces release];
	[_endowmentInfos release];
	[super dealloc];
}
@end

@implementation RBSProcessLimitations
@synthesize runTime = _runTime;
@end

@implementation RBSProcessStateUpdate
@synthesize process = _process;
@synthesize state = _state;

+ (instancetype)updateForProcess:(RBSProcessHandle *)process state:(RBSProcessState *)state
{
	RBSProcessStateUpdate *update = [[[self alloc] init] autorelease];
	update->_process = [process retain];
	update->_state = [state retain];
	return update;
}

- (void)dealloc
{
	[_process release];
	[_state release];
	[super dealloc];
}
@end

// Process existence: kill(pid, 0) per POSIX; EPERM means the process exists.
static BOOL processExists(pid_t pid)
{
	return pid > 0 && (kill(pid, 0) == 0 || errno == EPERM);
}

// Every field -1: no field of an unknown token may read as a valid id (0 is root).
static audit_token_t invalidAuditToken(void)
{
	audit_token_t token;
	for (int i = 0; i < 8; i++)
		token.val[i] = (unsigned)-1;
	return token;
}

static audit_token_t captureAuditToken(pid_t pid)
{
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	mach_port_t task = MACH_PORT_NULL;
	BOOL isSelf = pid == getpid();
	BOOL haveTask = isSelf;
	if (isSelf)
		task = mach_task_self();
	else
		haveTask = task_for_pid(mach_task_self(), pid, &task) == KERN_SUCCESS;
	kern_return_t kr = haveTask ? task_info(task, TASK_AUDIT_TOKEN, (task_info_t)&token, &count) : KERN_FAILURE;
	if (haveTask && !isSelf)
		mach_port_deallocate(mach_task_self(), task);
	if (kr == KERN_SUCCESS)
		return token;

	// No task right: credentials from libproc; auid, asid and pidversion have no public source.
	token = invalidAuditToken();
	struct proc_bsdinfo info;
	if (proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, sizeof(info)) == sizeof(info)) {
		token.val[1] = info.pbi_uid;
		token.val[2] = info.pbi_gid;
		token.val[3] = info.pbi_ruid;
		token.val[4] = info.pbi_rgid;
		token.val[5] = (unsigned)pid;
	}
	return token;
}

@implementation RBSProcessHandle
@synthesize pid = _pid;

+ (RBSProcessHandle *)handleForIdentifier:(RBSProcessIdentifier *)identifier error:(NSError **)outError
{
	pid_t pid = identifier ? identifier->_pid : -1;
	if (!processExists(pid)) {
		if (outError)
			*outError = [NSError errorWithDomain:NSPOSIXErrorDomain code:ESRCH userInfo:nil];
		return nil;
	}
	RBSProcessHandle *handle = [[[self alloc] init] autorelease];
	handle->_pid = pid;
	handle->_identity = RBSProcessUniqueIdentity(pid);
	handle->_auditToken = captureAuditToken(pid);
	return handle;
}

+ (RBSProcessHandle *)currentProcess
{
	return [self handleForIdentifier:[RBSProcessIdentifier identifierWithPid:getpid()] error:NULL];
}

- (BOOL)isManaged
{
	return NO;
}

- (BOOL)isLive
{
	return processExists(_pid) && _identity != 0 && _identity == RBSProcessUniqueIdentity(_pid);
}

- (RBSProcessState *)currentState
{
	RBSProcessState *state = [[[RBSProcessState alloc] init] autorelease];
	state->_endowmentNamespaces = [[NSSet alloc] init];
	struct proc_bsdinfo info;
	BOOL haveInfo = [self isLive] && proc_pidinfo(_pid, PROC_PIDTBSDINFO, 0, &info, sizeof(info)) == sizeof(info);
	if (haveInfo && info.pbi_status == SZOMB) // exited, not yet reaped
		state->_taskState = RBSTaskStateNone;
	else if (haveInfo && info.pbi_status == SSTOP) // P12: SIGSTOP and ptrace stops map to RunningSuspended (invented)
		state->_taskState = RBSTaskStateRunningSuspended;
	else
		state->_taskState = [self isLive] ? RBSTaskStateRunningUnknown : RBSTaskStateNone; // P12: live maps to RunningUnknown (invented)
	return state;
}

- (RBSProcessLimitations *)activeLimitations
{
	return [[[RBSProcessLimitations alloc] init] autorelease];
}

- (RBSProcessHandle *)hostProcess
{
	return nil;
}

- (audit_token_t)auditToken
{
	return [self isLive] ? _auditToken : invalidAuditToken();
}

- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass:[RBSProcessHandle class]])
		return NO;
	RBSProcessHandle *other = object;
	return _identity != 0 && _pid == other->_pid && _identity == other->_identity;
}

- (NSUInteger)hash
{
	return (NSUInteger)_pid ^ (NSUInteger)_identity;
}
@end
