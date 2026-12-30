/* Copyright (C) 2026 Lubos Dolezel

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

#include <CarbonCore/Files.h>
#include <CarbonCore/MixedModeCallable.h>
#include "FileManagerWork.h"
#include <memory>
#include <mutex>
#include <unordered_map>

struct OpaqueFSVolumeOperation
{
	std::mutex lock;
	UInt32 status = 0;
	OSStatus result = noErr;
	FSVolumeRefNum volume = kFSInvalidVolumeRefNum;
	pid_t dissenter = 0;
	void* data = nullptr;
	bool running = false;
	bool canceled = false;
	bool callbackPending = false;
};

namespace
{
std::mutex operationsLock;
std::unordered_map<FSVolumeOperation, std::shared_ptr<OpaqueFSVolumeOperation>> operations;

struct VolumeRequest
{
	std::shared_ptr<OpaqueFSVolumeOperation> state;
	UInt32 status;
	OptionBits flags;
	CFTypeRef source = nullptr;
	CFURLRef directory = nullptr;
	CFRunLoopRef loop = nullptr;
	CFStringRef mode = nullptr;
	FSVolumeMountUPP mounted = nullptr;
	FSVolumeEjectUPP detached = nullptr;

	~VolumeRequest()
	{
		if (source)
			CFRelease(source);
		if (directory)
			CFRelease(directory);
		if (loop)
			CFRelease(loop);
		if (mode)
			CFRelease(mode);
	}
};

std::shared_ptr<OpaqueFSVolumeOperation> lookup(FSVolumeOperation operation)
{
	std::lock_guard<std::mutex> guard(operationsLock);
	auto found = operations.find(operation);
	return found == operations.end() ? nullptr : found->second;
}

void execute(const std::shared_ptr<VolumeRequest>& request)
{
	auto state = request->state;
	FSVolumeRefNum volume;
	bool canceled;
	{
		std::lock_guard<std::mutex> guard(state->lock);
		canceled = state->canceled;
		state->running = !canceled;
		volume = state->volume;
	}
	pid_t dissenter = 0;
	OSStatus result = userCanceledErr;
	if (!canceled)
	{
		switch (request->status)
		{
			case kAsyncMountInProgress:
				if (CFGetTypeID(request->source) == CFStringGetTypeID())
					result = FSMountLocalVolumeSync((CFStringRef) request->source, request->directory, &volume, request->flags);
				else
					result = FSMountServerVolumeSync((CFURLRef) request->source, request->directory, nullptr, nullptr, &volume, request->flags);
				break;
			case kAsyncUnmountInProgress:
				result = FSUnmountVolumeSync(volume, request->flags, &dissenter);
				break;
			case kAsyncEjectInProgress:
				result = FSEjectVolumeSync(volume, request->flags, &dissenter);
				break;
		}
	}
	void* data;
	{
		std::lock_guard<std::mutex> guard(state->lock);
		state->running = false;
		state->status = request->status + 1;
		state->result = result;
		state->volume = volume;
		state->dissenter = dissenter;
		data = state->data;
	}

	if (request->mounted || request->detached)
	{
		auto callback = [request, state, data, result, volume, dissenter] {
			{
				std::lock_guard<std::mutex> guard(state->lock);
				state->callbackPending = false;
			}
			if (request->mounted)
				InvokeFSVolumeMountUPP(state.get(), data, result, volume, request->mounted);
			else if (request->status == kAsyncUnmountInProgress)
				InvokeFSVolumeUnmountUPP(state.get(), data, result, volume, dissenter, request->detached);
			else
				InvokeFSVolumeEjectUPP(state.get(), data, result, volume, dissenter, request->detached);
		};
		if (!postFileManagerCompletion(request->loop, request->mode, callback))
			callback();
	}
}

OSStatus start(FSVolumeOperation operation, UInt32 progress, FSVolumeRefNum volume, CFTypeRef source,
	CFURLRef directory, void* data, OptionBits flags, FSVolumeMountUPP mounted, FSVolumeEjectUPP detached,
	CFRunLoopRef loop, CFStringRef mode)
{
	try
	{
		auto request = std::make_shared<VolumeRequest>();
		request->state = lookup(operation);
		if (!request->state || (directory && CFGetTypeID(directory) != CFURLGetTypeID()))
			return paramErr;
		request->status = progress;
		request->flags = flags;
		request->source = source ? CFRetain(source) : nullptr;
		request->directory = directory ? (CFURLRef) CFRetain(directory) : nullptr;
		request->loop = loop ? (CFRunLoopRef) CFRetain(loop) : nullptr;
		request->mode = mode ? (CFStringRef) CFRetain(mode) : nullptr;
		request->mounted = mounted;
		request->detached = detached;

		auto& state = *request->state;
		std::lock_guard<std::mutex> guard(state.lock);
		if ((state.status & 1) || state.callbackPending)
			return fBsyErr;
		OSErr error = enqueueFileManagerWork([request] { execute(request); });
		if (error != noErr)
			return error;
		state.status = progress;
		state.result = 1;
		state.volume = volume;
		state.dissenter = 0;
		state.data = data;
		state.canceled = false;
		state.callbackPending = mounted || detached;
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus getStatus(FSVolumeOperation operation, UInt32 expected, UInt32* status, OSStatus* result,
	FSVolumeRefNum* volume, pid_t* dissenter, void** data)
{
	auto state = lookup(operation);
	if (!state)
		return paramErr;
	std::lock_guard<std::mutex> guard(state->lock);
	if (state->status != expected && state->status != expected + 1)
		return paramErr;
	if (status)
		*status = state->status;
	if (result)
		*result = state->result;
	if (volume)
		*volume = state->volume;
	if (dissenter)
		*dissenter = state->dissenter;
	if (data)
		*data = state->data;
	return noErr;
}
}

FSVolumeMountUPP NewFSVolumeMountUPP(FSVolumeMountProcPtr userRoutine) { return userRoutine; }
FSVolumeUnmountUPP NewFSVolumeUnmountUPP(FSVolumeUnmountProcPtr userRoutine) { return userRoutine; }
FSVolumeEjectUPP NewFSVolumeEjectUPP(FSVolumeEjectProcPtr userRoutine) { return userRoutine; }
void DisposeFSVolumeMountUPP(FSVolumeMountUPP) {}
void DisposeFSVolumeUnmountUPP(FSVolumeUnmountUPP) {}
void DisposeFSVolumeEjectUPP(FSVolumeEjectUPP) {}

void InvokeFSVolumeMountUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum volume, FSVolumeMountUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(volumeOp, clientData, err, volume);
}
void InvokeFSVolumeUnmountUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum volume, pid_t dissenter,
	FSVolumeUnmountUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(volumeOp, clientData, err, volume, dissenter);
}
void InvokeFSVolumeEjectUPP(FSVolumeOperation volumeOp, void* clientData, OSStatus err, FSVolumeRefNum volume, pid_t dissenter,
	FSVolumeEjectUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(volumeOp, clientData, err, volume, dissenter);
}

OSStatus FSCreateVolumeOperation(FSVolumeOperation* volumeOp)
{
	if (!volumeOp)
		return paramErr;
	*volumeOp = nullptr;
	try
	{
		auto operation = std::make_shared<OpaqueFSVolumeOperation>();
		std::lock_guard<std::mutex> guard(operationsLock);
		operations.emplace(operation.get(), operation);
		*volumeOp = operation.get();
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus FSDisposeVolumeOperation(FSVolumeOperation volumeOp)
{
	std::lock_guard<std::mutex> guard(operationsLock);
	auto position = operations.find(volumeOp);
	if (position == operations.end())
		return paramErr;
	{
		std::lock_guard<std::mutex> stateGuard(position->second->lock);
		if ((position->second->status & 1) || position->second->callbackPending)
			return fBsyErr;
	}
	operations.erase(position);
	return noErr;
}

OSStatus FSMountLocalVolumeAsync(CFStringRef diskID, CFURLRef mountDir, FSVolumeOperation volumeOp, void* clientData,
	OptionBits flags, FSVolumeMountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode)
{
	if (!diskID || CFGetTypeID(diskID) != CFStringGetTypeID() || flags)
		return paramErr;
	return start(volumeOp, kAsyncMountInProgress, kFSInvalidVolumeRefNum, diskID, mountDir, clientData, flags,
		callback, nullptr, runloop, runloopMode);
}

OSStatus FSMountServerVolumeAsync(CFURLRef url, CFURLRef mountDir, CFStringRef user, CFStringRef password,
	FSVolumeOperation volumeOp, void* clientData, OptionBits flags, FSVolumeMountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode)
{
	if (!url || CFGetTypeID(url) != CFURLGetTypeID())
		return paramErr;
	// There is no network mount service to which credentials can be passed.
	(void) user;
	(void) password;
	return start(volumeOp, kAsyncMountInProgress, kFSInvalidVolumeRefNum, url, mountDir, clientData, flags,
		callback, nullptr, runloop, runloopMode);
}

OSStatus FSUnmountVolumeAsync(FSVolumeRefNum vRefNum, OptionBits flags, FSVolumeOperation volumeOp,
	void* clientData, FSVolumeUnmountUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode)
{
	return start(volumeOp, kAsyncUnmountInProgress, vRefNum, nullptr, nullptr, clientData, flags,
		nullptr, callback, runloop, runloopMode);
}
OSStatus FSEjectVolumeAsync(FSVolumeRefNum vRefNum, OptionBits flags, FSVolumeOperation volumeOp,
	void* clientData, FSVolumeEjectUPP callback, CFRunLoopRef runloop, CFStringRef runloopMode)
{
	return start(volumeOp, kAsyncEjectInProgress, vRefNum, nullptr, nullptr, clientData, flags,
		nullptr, callback, runloop, runloopMode);
}

OSStatus FSGetAsyncMountStatus(FSVolumeOperation volumeOp, FSMountStatus* status, OSStatus* volumeOpStatus,
	FSVolumeRefNum* mountedVolumeRefNum, void** clientData)
{
	return getStatus(volumeOp, kAsyncMountInProgress, status, volumeOpStatus, mountedVolumeRefNum, nullptr, clientData);
}
OSStatus FSGetAsyncUnmountStatus(FSVolumeOperation volumeOp, FSUnmountStatus* status, OSStatus* volumeOpStatus,
	FSVolumeRefNum* volumeRefNum, pid_t* dissenter, void** clientData)
{
	return getStatus(volumeOp, kAsyncUnmountInProgress, status, volumeOpStatus, volumeRefNum, dissenter, clientData);
}
OSStatus FSGetAsyncEjectStatus(FSVolumeOperation volumeOp, FSEjectStatus* status, OSStatus* volumeOpStatus,
	FSVolumeRefNum* volumeRefNum, pid_t* dissenter, void** clientData)
{
	return getStatus(volumeOp, kAsyncEjectInProgress, status, volumeOpStatus, volumeRefNum, dissenter, clientData);
}

OSStatus FSCancelVolumeOperation(FSVolumeOperation volumeOp)
{
	auto state = lookup(volumeOp);
	if (!state)
		return paramErr;
	std::lock_guard<std::mutex> guard(state->lock);
	if (!(state->status & 1))
		return paramErr;
	// Disk Arbitration does not cancel requests that it already accepted.
	if (state->running)
		return fBsyErr;
	state->canceled = true;
	return noErr;
}
