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

#ifndef DARLING_FILE_MANAGER_WORK_H
#define DARLING_FILE_MANAGER_WORK_H

#include <CarbonCore/MacErrors.h>
#include <atomic>
#include <CoreFoundation/CFRunLoop.h>
#include <functional>

__attribute__((visibility("hidden"))) OSErr enqueueFileManagerWork(std::function<void()> work);
// On the worker thread, runs the oldest queued item: a completion routine that waits for another request
// would otherwise wait for work its own thread has to do. False on other threads and when nothing is queued.
__attribute__((visibility("hidden"))) bool runFileManagerWorkOnWorker();
__attribute__((visibility("hidden"))) bool postFileManagerCompletion(CFRunLoopRef loop, CFStringRef mode, std::function<void()> completion);

enum class FileTransferState { running, canceled, committing };
__attribute__((visibility("hidden"))) OSStatus transferFileManagerPath(const char* sourcePath, const char* destDirPath,
	CFStringRef name, char** targetPath, OptionBits options, bool copy, std::atomic<FileTransferState>* control = nullptr);

#endif
