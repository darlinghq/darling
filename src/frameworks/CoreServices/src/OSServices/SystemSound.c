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

#include <OSServices/SystemSound.h>

#if !__LP64__
#include <AudioToolbox/AudioServices.h>
#include <CarbonCore/MacErrors.h>
#include <pthread.h>
#include <stdlib.h>
#include <CarbonCore/MixedModeCallable.h>

SystemSoundCompletionUPP NewSystemSoundCompletionUPP(SystemSoundCompletionProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeSystemSoundCompletionUPP(SystemSoundCompletionUPP userUPP)
{
}

OSStatus InvokeSystemSoundCompletionUPP(SystemSoundActionID actionID, void* userData, SystemSoundCompletionUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(actionID, userData);
}

typedef struct SoundCompletion {
	struct SoundCompletion* next;
	SystemSoundActionID id;
	uintptr_t token;
	SystemSoundCompletionUPP routine;
	void* data;
} SoundCompletion;

static pthread_mutex_t completionLock = PTHREAD_MUTEX_INITIALIZER;
static SoundCompletion* completions;
static uintptr_t nextToken;

static SoundCompletion** completionSlot(SystemSoundActionID id)
{
	SoundCompletion** slot = &completions;
	while (*slot && (*slot)->id != id)
		slot = &(*slot)->next;
	return slot;
}

static void completeSound(SystemSoundID id, void* context)
{
	pthread_mutex_lock(&completionLock);
	SoundCompletion* entry = *completionSlot(id);
	SystemSoundCompletionUPP routine = NULL;
	void* data = NULL;
	if (entry && entry->token == (uintptr_t) context) {
		routine = entry->routine;
		data = entry->data;
	}
	pthread_mutex_unlock(&completionLock);
	if (routine)
		InvokeSystemSoundCompletionUPP(id, data, routine);
}

static OSStatus systemSoundResult(OSStatus status)
{
	return status == noErr || status == paramErr || status == memFullErr ? status : kSystemSoundUnspecifiedError;
}

void AlertSoundPlay(void)
{
	AudioServicesPlayAlertSound(kSystemSoundID_UserPreferredAlert);
}

void AlertSoundPlayCustomSound(SystemSoundActionID inAction)
{
	AudioServicesPlayAlertSound(inAction);
}

void SystemSoundPlay(SystemSoundActionID inAction)
{
	AudioServicesPlaySystemSound(inAction);
}

OSStatus SystemSoundGetActionID(const FSRef* userFile, SystemSoundActionID* outAction)
{
	if (outAction)
		*outAction = 0;
	if (!userFile || !outAction)
		return paramErr;
	FSRef ref = *userFile;
	CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
	if (!url)
		return kSystemSoundUnspecifiedError;
	OSStatus status = AudioServicesCreateSystemSoundID(url, outAction);
	CFRelease(url);
	return systemSoundResult(status);
}

OSStatus SystemSoundRemoveActionID(SystemSoundActionID inAction)
{
	pthread_mutex_lock(&completionLock);
	OSStatus status = AudioServicesDisposeSystemSoundID(inAction);
	if (status == noErr || inAction != kSystemSoundID_UserPreferredAlert) {
		SoundCompletion** slot = completionSlot(inAction);
		SoundCompletion* entry = *slot;
		if (entry) {
			*slot = entry->next;
			free(entry);
		}
	}
	pthread_mutex_unlock(&completionLock);
	return systemSoundResult(status);
}

OSStatus SystemSoundSetCompletionRoutine(SystemSoundActionID inAction, CFRunLoopRef inRunLoop,
	CFStringRef inRunLoopMode, SystemSoundCompletionUPP inCompletionRoutine, void* inUserData)
{
	if (!inCompletionRoutine)
		return paramErr;
	SoundCompletion* entry = malloc(sizeof(*entry));
	if (!entry)
		return memFullErr;
	pthread_mutex_lock(&completionLock);
	uintptr_t token = ++nextToken;
	OSStatus status = AudioServicesAddSystemSoundCompletion(inAction, inRunLoop, inRunLoopMode,
		completeSound, (void*) token);
	if (status == noErr) {
		// Audio Services clients may have removed the preceding registration.
		SoundCompletion** slot = completionSlot(inAction);
		SoundCompletion* old = *slot;
		*entry = (SoundCompletion) { old ? old->next : NULL, inAction, token, inCompletionRoutine, inUserData };
		*slot = entry;
		free(old);
	}
	pthread_mutex_unlock(&completionLock);
	if (status != noErr)
		free(entry);
	return systemSoundResult(status);
}

void SystemSoundRemoveCompletionRoutine(SystemSoundActionID inAction)
{
	pthread_mutex_lock(&completionLock);
	SoundCompletion** slot = completionSlot(inAction);
	SoundCompletion* entry = *slot;
	if (entry) {
		*slot = entry->next;
		AudioServicesRemoveSystemSoundCompletion(inAction);
		free(entry);
	}
	pthread_mutex_unlock(&completionLock);
}

#endif
