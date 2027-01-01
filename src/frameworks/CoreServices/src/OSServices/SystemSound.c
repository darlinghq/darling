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
#include <AudioToolbox/AudioFile.h>
#include <AudioToolbox/AudioServices.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>

// AudioToolbox is above Core Services, so it is loaded when a sound call first needs it.
static void* audioToolbox;

static void openAudioToolbox(void)
{
	audioToolbox = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY | RTLD_LOCAL);
}

static void* loadAudioToolbox(const char* symbol)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, openAudioToolbox);
	return audioToolbox ? dlsym(audioToolbox, symbol) : NULL;
}

#define AUDIO_FUNCTION(name) __typeof__(&name) name = loadAudioToolbox(#name)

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
	// A file that is not a sound is 'typ?' (black-box observation on macOS 10.14.4).
	return status == noErr || status == paramErr || status == memFullErr ||
		status == kAudioFileUnsupportedFileTypeError ? status : kSystemSoundUnspecifiedError;
}

void AlertSoundPlay(void)
{
	AlertSoundPlayCustomSound(kSystemSoundID_UserPreferredAlert);
}

void AlertSoundPlayCustomSound(SystemSoundActionID inAction)
{
	AUDIO_FUNCTION(AudioServicesPlayAlertSound);
	if (AudioServicesPlayAlertSound)
		AudioServicesPlayAlertSound(inAction);
}

void SystemSoundPlay(SystemSoundActionID inAction)
{
	AUDIO_FUNCTION(AudioServicesPlaySystemSound);
	if (AudioServicesPlaySystemSound)
		AudioServicesPlaySystemSound(inAction);
}

OSStatus SystemSoundGetActionID(const FSRef* userFile, SystemSoundActionID* outAction)
{
	// The output is left alone on failure, as observed on macOS 10.14.4.
	if (!userFile || !outAction)
		return paramErr;
	AUDIO_FUNCTION(AudioServicesCreateSystemSoundID);
	if (!AudioServicesCreateSystemSoundID)
		return kSystemSoundUnspecifiedError;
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
	AUDIO_FUNCTION(AudioServicesDisposeSystemSoundID);
	if (!AudioServicesDisposeSystemSoundID)
		return kSystemSoundUnspecifiedError;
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
	AUDIO_FUNCTION(AudioServicesAddSystemSoundCompletion);
	if (!AudioServicesAddSystemSoundCompletion)
		return kSystemSoundUnspecifiedError;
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
	AUDIO_FUNCTION(AudioServicesRemoveSystemSoundCompletion);
	if (!AudioServicesRemoveSystemSoundCompletion)
		return;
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
