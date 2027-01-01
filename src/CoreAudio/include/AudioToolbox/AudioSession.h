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

#ifndef AUDIOTOOLBOX_AUDIOSESSION_H
#define AUDIOTOOLBOX_AUDIOSESSION_H

#include <CoreFoundation/CoreFoundation.h>
#include <CoreAudio/CoreAudioTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 AudioSessionPropertyID;

enum {
	kAudioSessionNoError = 0,
	kAudioSessionNotInitialized = '!ini',
	kAudioSessionAlreadyInitialized = 'init',
	kAudioSessionInitializationError = 'ini?',
	kAudioSessionUnsupportedPropertyError = 'pty?',
	kAudioSessionBadPropertySizeError = '!siz',
	kAudioSessionNotActiveError = '!act',
	kAudioServicesNoHardwareError = 'nohw',
	kAudioSessionNoCategorySet = '?cat',
	kAudioSessionIncompatibleCategory = '!cat',
	kAudioSessionUnspecifiedError = 'what',
};

enum {
	kAudioSessionBeginInterruption = 1,
	kAudioSessionEndInterruption = 0,
};

enum {
	kAudioSessionCategory_AmbientSound = 'ambi',
	kAudioSessionCategory_SoloAmbientSound = 'solo',
	kAudioSessionCategory_MediaPlayback = 'medi',
	kAudioSessionCategory_RecordAudio = 'reca',
	kAudioSessionCategory_PlayAndRecord = 'plar',
	kAudioSessionCategory_AudioProcessing = 'proc',
	kAudioSessionCategory_UserInterfaceSoundEffects = 'uifx',
	kAudioSessionCategory_LiveAudio = 'live',
};

enum {
	kAudioSessionOverrideAudioRoute_None = 0,
	kAudioSessionOverrideAudioRoute_Speaker = 'spkr',
};

enum {
	kAudioSessionSetActiveFlag_NotifyOthersOnDeactivation = (1 << 0),
};

enum {
	kAudioSessionProperty_PreferredHardwareSampleRate = 'hwsr',
	kAudioSessionProperty_PreferredHardwareIOBufferDuration = 'iobd',
	kAudioSessionProperty_AudioCategory = 'acat',
	kAudioSessionProperty_AudioRouteChange = 'roch',
	kAudioSessionProperty_CurrentHardwareSampleRate = 'chsr',
	kAudioSessionProperty_CurrentHardwareInputNumberChannels = 'chic',
	kAudioSessionProperty_CurrentHardwareOutputNumberChannels = 'choc',
	kAudioSessionProperty_CurrentHardwareOutputVolume = 'chov',
	kAudioSessionProperty_CurrentHardwareInputLatency = 'cilt',
	kAudioSessionProperty_CurrentHardwareOutputLatency = 'colt',
	kAudioSessionProperty_CurrentHardwareIOBufferDuration = 'chbd',
	kAudioSessionProperty_OtherAudioIsPlaying = 'othr',
	kAudioSessionProperty_OverrideAudioRoute = 'ovrd',
	kAudioSessionProperty_AudioInputAvailable = 'aiav',
	kAudioSessionProperty_ServerDied = 'died',
	kAudioSessionProperty_OtherMixableAudioShouldDuck = 'duck',
	kAudioSessionProperty_OverrideCategoryMixWithOthers = 'cmix',
	kAudioSessionProperty_OverrideCategoryDefaultToSpeaker = 'cspk',
	kAudioSessionProperty_OverrideCategoryEnableBluetoothInput = 'cblu',
	kAudioSessionProperty_InterruptionType = 'type',
	kAudioSessionProperty_Mode = 'mode',
	kAudioSessionProperty_InputSources = 'srcs',
	kAudioSessionProperty_OutputDestinations = 'dsts',
	kAudioSessionProperty_InputSource = 'isrc',
	kAudioSessionProperty_OutputDestination = 'odst',
	kAudioSessionProperty_InputGainAvailable = 'igav',
	kAudioSessionProperty_InputGainScalar = 'igsc',
	kAudioSessionProperty_AudioRouteDescription = 'crar',
	kAudioSessionProperty_AudioRoute = 'rout',
};

typedef void (*AudioSessionInterruptionListener)(void *inClientData, UInt32 inInterruptionState);

typedef void (*AudioSessionPropertyListener)(
	void *inClientData,
	AudioSessionPropertyID inID,
	UInt32 inDataSize,
	const void *inData);

extern OSStatus AudioSessionInitialize(
	CFRunLoopRef inRunLoop,
	CFStringRef inRunLoopMode,
	AudioSessionInterruptionListener inInterruptionListener,
	void *inClientData);

extern OSStatus AudioSessionSetActive(Boolean active);

extern OSStatus AudioSessionSetActiveWithFlags(Boolean active, UInt32 inFlags);

extern OSStatus AudioSessionGetProperty(
	AudioSessionPropertyID inID,
	UInt32 *ioDataSize,
	void *outData);

extern OSStatus AudioSessionSetProperty(
	AudioSessionPropertyID inID,
	UInt32 inDataSize,
	const void *inData);

extern OSStatus AudioSessionGetPropertySize(
	AudioSessionPropertyID inID,
	UInt32 *outDataSize);

extern OSStatus AudioSessionAddPropertyListener(
	AudioSessionPropertyID inID,
	AudioSessionPropertyListener inProc,
	void *inClientData);

extern OSStatus AudioSessionRemovePropertyListener(AudioSessionPropertyID inID);

extern OSStatus AudioSessionRemovePropertyListenerWithUserData(
	AudioSessionPropertyID inID,
	AudioSessionPropertyListener inProc,
	void *inClientData);

#ifdef __cplusplus
}
#endif

#endif /* AUDIOTOOLBOX_AUDIOSESSION_H */
