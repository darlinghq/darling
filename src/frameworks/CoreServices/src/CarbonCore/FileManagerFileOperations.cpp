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
#include <CoreFoundation/CFRuntime.h>
#include "FileManagerInternal.h"
#include "FileManagerWork.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace
{
struct Schedule
{
	CFRunLoopRef loop;
	CFStringRef mode;
};

struct FileOperation
{
	std::mutex lock;
	std::vector<Schedule> schedules;
	std::string source, destination, current;
	CFStringRef name = nullptr;
	FSFileOperationClientContext client = {};
	FSFileOperationStatusProcPtr refCallback = nullptr;
	FSPathFileOperationStatusProcPtr pathCallback = nullptr;
	FSFileOperationStage stage = kFSOperationStageUndefined;
	OSStatus result = noErr;
	std::atomic<FileTransferState> control{FileTransferState::running};
	bool notified = false;
	unsigned generation = 0;

	~FileOperation()
	{
		for (auto schedule : schedules)
		{
			CFRelease(schedule.loop);
			CFRelease(schedule.mode);
		}
		if (name)
			CFRelease(name);
		if (client.release && client.info)
			_MixedModeCallableProc(client.release)(client.info);
	}
};
}

struct __FSFileOperation
{
	CFRuntimeBase base;
	FileOperation* state;
};

namespace
{
void finalize(CFTypeRef ref)
{
	delete static_cast<FSFileOperationRef>(const_cast<void*>(ref))->state;
}

FileOperation* get(FSFileOperationRef operation)
{
	if (!operation || CFGetTypeID(operation) != FSFileOperationGetTypeID())
		return nullptr;
	return operation->state;
}

std::shared_ptr<__FSFileOperation> retain(FSFileOperationRef operation)
{
	CFRetain(operation);
	return {operation, [](FSFileOperationRef object) { CFRelease(object); }};
}

// The item a status is about: the new one; without it the folder it was to go into, and the source while the work runs.
// QUIRK: a failed operation reports the destination folder as its current item. Observed on Mac OS X 10.14.4 (i386, tier 2;
// an existing destination name). Test: carboncore_file_operations.
const std::string& currentItemOf(const FileOperation& state)
{
	if (!state.current.empty())
		return state.current;
	return state.stage == kFSOperationStageComplete ? state.destination : state.source;
}

// Called with the operation lock held. An obsolete run-loop delivery leaves the next schedule in charge.
void notify(FSFileOperationRef operation)
{
	FileOperation& state = *operation->state;
	if (state.notified || state.schedules.empty() || state.stage != kFSOperationStageComplete
		|| (!state.refCallback && !state.pathCallback))
		return;

	auto object = retain(operation);
	auto schedule = state.schedules.front();
	unsigned generation = state.generation;
	postFileManagerCompletion(schedule.loop, schedule.mode, [object, generation] {
		FileOperation& state = *object->state;
		{
			std::lock_guard<std::mutex> guard(state.lock);
			if (generation != state.generation || state.notified)
				return;
			state.notified = true;
		}
		CFDictionaryRef dictionary = CFDictionaryCreate(nullptr, nullptr, nullptr, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		const std::string& item = currentItemOf(state);
		if (state.pathCallback)
			_MixedModeCallableProc(state.pathCallback)(object.get(), item.c_str(), state.stage,
				state.result, dictionary, state.client.info);
		else
		{
			FSRef ref;
			FSRef* current = fsRefOfItem((const UInt8*) item.c_str(), &ref, nullptr) == noErr ? &ref : nullptr;
			_MixedModeCallableProc(state.refCallback)(object.get(), current, state.stage, state.result, dictionary, state.client.info);
		}
		if (dictionary)
			CFRelease(dictionary);
	});
}

OSStatus start(FSFileOperationRef operation, const char* source, const char* destination, CFStringRef name,
	OptionBits flags, FSFileOperationStatusProcPtr refCallback, FSPathFileOperationStatusProcPtr pathCallback,
	CFTimeInterval interval, FSFileOperationClientContext* client, bool move)
{
	FileOperation* state = get(operation);
	if (!state || !source || !*source || !destination || !*destination || interval < 0 || (client && client->version))
		return paramErr;
	try
	{
		std::string src(source), dst(destination);
		auto owner = retain(operation);
		FSFileOperationClientContext context = client ? *client : FSFileOperationClientContext{};
		if (context.retain && context.info)
			context.info = const_cast<void*>(_MixedModeCallableProc(context.retain)(context.info));

		std::unique_lock<std::mutex> guard(state->lock);
		if (state->stage != kFSOperationStageUndefined)
		{
			guard.unlock();
			if (context.release && context.info)
				_MixedModeCallableProc(context.release)(context.info);
			return fBsyErr;
		}

		OSErr error = enqueueFileManagerWork([owner, flags, move] {
			auto& state = *owner->state;
			bool canceled;
			{
				std::lock_guard<std::mutex> guard(state.lock);
				canceled = state.control.load() == FileTransferState::canceled;
				if (!canceled)
					state.stage = kFSOperationStageRunning;
			}
			char* target = nullptr;
			OSStatus status = userCanceledErr;
			if (!canceled)
			{
				try
				{
					status = transferFileManagerPath(state.source.c_str(), state.destination.c_str(), state.name, &target,
						flags, !move, &state.control);
				}
				catch (const std::bad_alloc&)
				{
					status = memFullErr;
				}
			}
			std::lock_guard<std::mutex> guard(state.lock);
			try
			{
				if (target)
					state.current.assign(target);
				// Status and the final callback stay available until the caller releases the operation.
				state.result = status;
				state.stage = kFSOperationStageComplete;
				notify(owner.get());
			}
			catch (const std::bad_alloc&)
			{
				state.stage = kFSOperationStageComplete;
				state.result = memFullErr;
			}
			free(target);
		});
		if (error != noErr)
		{
			guard.unlock();
			if (context.release && context.info)
				_MixedModeCallableProc(context.release)(context.info);
			return error;
		}

		state->source = std::move(src);
		state->destination = std::move(dst);
		state->name = name ? (CFStringRef) CFRetain(name) : nullptr;
		state->client = context;
		state->refCallback = refCallback;
		state->pathCallback = pathCallback;
		state->stage = kFSOperationStagePreflighting;
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus startRef(FSFileOperationRef fileOp, const FSRef* source, const FSRef* destDir, CFStringRef name, OptionBits flags,
	FSFileOperationStatusProcPtr callback, CFTimeInterval interval, FSFileOperationClientContext* client, bool move)
{
	if (!source || !destDir)
		return paramErr;
	UInt8 src[4096], dst[4096];
	OSStatus error = FSRefMakePath(source, src, sizeof(src));
	if (!error)
		error = FSRefMakePath(destDir, dst, sizeof(dst));
	return error ? error : start(fileOp, (const char*) src, (const char*) dst, name, flags, callback, nullptr, interval, client, move);
}

OSStatus copyStatus(FSFileOperationRef operation, FSRef* ref, char** path, FSFileOperationStage* stage,
	OSStatus* error, CFDictionaryRef* dictionary, void** info)
{
	FileOperation* state = get(operation);
	if (!state)
		return paramErr;
	std::lock_guard<std::mutex> guard(state->lock);
	const std::string& current = currentItemOf(*state);
	if (path)
	{
		*path = current.empty() ? nullptr : strdup(current.c_str());
		if (!*path && !current.empty())
			return memFullErr;
	}
	if (ref)
	{
		*ref = {};
		if (!current.empty())
			fsRefOfItem((const UInt8*) current.c_str(), ref, nullptr);
	}
	if (stage)
		*stage = state->stage;
	if (error)
		*error = state->result;
	if (dictionary)
		*dictionary = CFDictionaryCreate(nullptr, nullptr, nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (info)
		*info = state->client.info;
	return noErr;
}
}

CFTypeID FSFileOperationGetTypeID(void)
{
	static CFTypeID type = [] {
		CFRuntimeClass spec = {};
		spec.className = "FSFileOperation";
		spec.finalize = finalize;
		// CoreFoundation keeps the class record, so it must live for the process.
		static const CFRuntimeClass persistent = spec;
		return _CFRuntimeRegisterClass(&persistent);
	}();
	return type;
}

FSFileOperationRef FSFileOperationCreate(CFAllocatorRef alloc)
{
	auto* operation = static_cast<FSFileOperationRef>(const_cast<void*>(_CFRuntimeCreateInstance(alloc,
		FSFileOperationGetTypeID(), sizeof(__FSFileOperation) - sizeof(CFRuntimeBase), nullptr)));
	if (!operation)
		return nullptr;
	operation->state = new (std::nothrow) FileOperation;
	if (operation->state)
		return operation;
	CFRelease(operation);
	return nullptr;
}

OSStatus FSFileOperationScheduleWithRunLoop(FSFileOperationRef fileOp, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	FileOperation* state = get(fileOp);
	if (!state || !runLoop || !runLoopMode)
		return paramErr;
	try
	{
		std::lock_guard<std::mutex> guard(state->lock);
		auto found = std::find_if(state->schedules.begin(), state->schedules.end(), [&](Schedule s) {
			return s.loop == runLoop && CFEqual(s.mode, runLoopMode);
		});
		if (found == state->schedules.end())
		{
			state->schedules.push_back({runLoop, runLoopMode});
			CFRetain(runLoop);
			CFRetain(runLoopMode);
			if (state->schedules.size() == 1)
			{
				++state->generation;
				notify(fileOp);
			}
		}
		return noErr;
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
}

OSStatus FSFileOperationUnscheduleFromRunLoop(FSFileOperationRef fileOp, CFRunLoopRef runLoop, CFStringRef runLoopMode)
{
	FileOperation* state = get(fileOp);
	if (!state || !runLoop || !runLoopMode)
		return paramErr;
	std::lock_guard<std::mutex> guard(state->lock);
	auto found = std::find_if(state->schedules.begin(), state->schedules.end(), [&](Schedule s) {
		return s.loop == runLoop && CFEqual(s.mode, runLoopMode);
	});
	if (found == state->schedules.end())
		return paramErr;
	bool first = found == state->schedules.begin();
	CFRelease(found->loop);
	CFRelease(found->mode);
	state->schedules.erase(found);
	if (first)
	{
		++state->generation;
		notify(fileOp);
	}
	return noErr;
}

OSStatus FSCopyObjectAsync(FSFileOperationRef fileOp, const FSRef* source, const FSRef* destDir, CFStringRef destName,
	OptionBits flags, FSFileOperationStatusProcPtr callback, CFTimeInterval interval, FSFileOperationClientContext* client)
{
	return startRef(fileOp, source, destDir, destName, flags, callback, interval, client, false);
}

OSStatus FSMoveObjectAsync(FSFileOperationRef fileOp, const FSRef* source, const FSRef* destDir, CFStringRef destName,
	OptionBits flags, FSFileOperationStatusProcPtr callback, CFTimeInterval interval, FSFileOperationClientContext* client)
{
	return startRef(fileOp, source, destDir, destName, flags, callback, interval, client, true);
}

OSStatus FSPathCopyObjectAsync(FSFileOperationRef fileOp, const char* sourcePath, const char* destDirPath, CFStringRef destName,
	OptionBits flags, FSPathFileOperationStatusProcPtr callback, CFTimeInterval interval, FSFileOperationClientContext* client)
{
	return start(fileOp, sourcePath, destDirPath, destName, flags, nullptr, callback, interval, client, false);
}

OSStatus FSPathMoveObjectAsync(FSFileOperationRef fileOp, const char* sourcePath, const char* destDirPath, CFStringRef destName,
	OptionBits flags, FSPathFileOperationStatusProcPtr callback, CFTimeInterval interval, FSFileOperationClientContext* client)
{
	return start(fileOp, sourcePath, destDirPath, destName, flags, nullptr, callback, interval, client, true);
}

OSStatus FSFileOperationCancel(FSFileOperationRef fileOp)
{
	FileOperation* state = get(fileOp);
	if (!state)
		return paramErr;
	std::lock_guard<std::mutex> guard(state->lock);
	if (state->stage != kFSOperationStagePreflighting && state->stage != kFSOperationStageRunning)
		return paramErr;
	FileTransferState expected = FileTransferState::running;
	if (!state->control.compare_exchange_strong(expected, FileTransferState::canceled)
		&& expected == FileTransferState::committing)
		return fBsyErr;
	return noErr;
}

OSStatus FSFileOperationCopyStatus(FSFileOperationRef fileOp, FSRef* currentItem, FSFileOperationStage* stage,
	OSStatus* error, CFDictionaryRef* statusDictionary, void** info)
{
	return copyStatus(fileOp, currentItem, nullptr, stage, error, statusDictionary, info);
}

OSStatus FSPathFileOperationCopyStatus(FSFileOperationRef fileOp, char** currentItem, FSFileOperationStage* stage,
	OSStatus* error, CFDictionaryRef* statusDictionary, void** info)
{
	return copyStatus(fileOp, nullptr, currentItem, stage, error, statusDictionary, info);
}
