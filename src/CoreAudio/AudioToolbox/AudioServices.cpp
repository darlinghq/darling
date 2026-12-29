/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <AudioToolbox/AudioServices.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <Block.h>
#include <dispatch/dispatch.h>

OSStatus AudioServicesAddSystemSoundCompletion(SystemSoundID inSystemSoundID, CFRunLoopRef inRunLoop, CFStringRef inRunLoopMode, AudioServicesSystemSoundCompletionProc inCompletionRoutine, void *inClientData)
{
    printf("STUB %s\n", __PRETTY_FUNCTION__);

    return 0;
}

OSStatus AudioServicesCreateSystemSoundID(CFURLRef inFileURL, SystemSoundID *outSystemSoundID)
{
    printf("STUB %s\n", __PRETTY_FUNCTION__);

    return 0;
}

OSStatus AudioServicesDisposeSystemSoundID(SystemSoundID inSystemSoundID)
{
    printf("STUB %s\n", __PRETTY_FUNCTION__);

    return 0;
}

void AudioServicesPlayAlertSound(SystemSoundID inSystemSoundID)
{
    // Like AudioServicesPlaySystemSound, but may also vibrate on devices that can; no sound output yet.
    AudioServicesPlaySystemSound(inSystemSoundID);
}

void AudioServicesPlaySystemSound(SystemSoundID inSystemSoundID)
{
    printf("STUB %s\n", __PRETTY_FUNCTION__);
}

#ifdef __BLOCKS__
// Darling plays no system sounds, so a sound is over as soon as it is asked for.
static void completeSoundAsync(void (^inCompletionBlock)(void))
{
    if (inCompletionBlock != NULL)
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), inCompletionBlock);
}

void AudioServicesPlayAlertSoundWithCompletion(SystemSoundID inSystemSoundID, void (^inCompletionBlock)(void))
{
    AudioServicesPlayAlertSound(inSystemSoundID);
    completeSoundAsync(inCompletionBlock);
}

void AudioServicesPlaySystemSoundWithCompletion(SystemSoundID inSystemSoundID, void (^inCompletionBlock)(void))
{
    AudioServicesPlaySystemSound(inSystemSoundID);
    completeSoundAsync(inCompletionBlock);
}
#endif

void AudioServicesRemoveSystemSoundCompletion(SystemSoundID inSystemSoundID)
{
    // AudioServicesAddSystemSoundCompletion doesn't register anything yet, so there is nothing to remove.
}

// Darling has no system sound server, so no Audio Services property (e.g. the user's alert
// volume or sound effect preferences) is available; callers keep their defaults.
OSStatus AudioServicesGetPropertyInfo(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 *outPropertyDataSize, Boolean *outWritable)
{
    return kAudioServicesUnsupportedPropertyError;
}

OSStatus AudioServicesGetProperty(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 *ioPropertyDataSize, void *outPropertyData)
{
    return kAudioServicesUnsupportedPropertyError;
}

OSStatus AudioServicesSetProperty(AudioServicesPropertyID inPropertyID, UInt32 inSpecifierSize, const void *inSpecifier, UInt32 inPropertyDataSize, const void *inPropertyData)
{
    return kAudioServicesUnsupportedPropertyError;
}

// Not in the public headers, so its parameters are unknown and none is read.
// GUESS: the result is an OSStatus. Darling has no spatializer to configure, so no mode can be set.
extern "C" OSStatus AudioSetSpatializationMode(void)
{
    return kAudio_UnimplementedError;
}
