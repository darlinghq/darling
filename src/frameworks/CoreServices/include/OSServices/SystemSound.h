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

#ifndef _OSSERVICES_SYSTEMSOUND_H
#define _OSSERVICES_SYSTEMSOUND_H

#include <CarbonCore/Files.h>
#include <CoreFoundation/CFRunLoop.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

enum {
	kSystemSoundNoError = 0,
	kSystemSoundUnspecifiedError = -1500,
	kSystemSoundClientTimedOutError = -1501,
};

typedef UInt32 SystemSoundActionID;
typedef OSStatus (*SystemSoundCompletionProcPtr)(SystemSoundActionID actionID, void *userData);
typedef SystemSoundCompletionProcPtr SystemSoundCompletionUPP;

SystemSoundCompletionUPP NewSystemSoundCompletionUPP(SystemSoundCompletionProcPtr userRoutine);
void DisposeSystemSoundCompletionUPP(SystemSoundCompletionUPP userUPP);
OSStatus InvokeSystemSoundCompletionUPP(SystemSoundActionID actionID, void *userData, SystemSoundCompletionUPP userUPP);
void AlertSoundPlay(void);
void AlertSoundPlayCustomSound(SystemSoundActionID inAction);
void SystemSoundPlay(SystemSoundActionID inAction);
OSStatus SystemSoundGetActionID(const FSRef *userFile, SystemSoundActionID *outAction);
OSStatus SystemSoundRemoveActionID(SystemSoundActionID inAction);
OSStatus SystemSoundSetCompletionRoutine(SystemSoundActionID inAction, CFRunLoopRef inRunLoop, CFStringRef inRunLoopMode, SystemSoundCompletionUPP inCompletionRoutine, void *inUserData);
void SystemSoundRemoveCompletionRoutine(SystemSoundActionID inAction);

#ifdef __cplusplus
}
#endif
#endif

#endif
