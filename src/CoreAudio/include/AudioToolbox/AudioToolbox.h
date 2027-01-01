#ifndef AUDIOTOOLBOX_H
#define AUDIOTOOLBOX_H

#include <TargetConditionals.h>
#include <AudioToolbox/AudioQueue.h>
#include <AudioToolbox/AudioServices.h>
#include <AudioToolbox/AudioSession.h>
#include <AudioToolbox/AudioFile.h>
#include <AudioToolbox/AudioFileStream.h>
#include <AudioToolbox/AudioConverter.h>
#include <AudioToolbox/AUGraph.h>
#include <AudioToolbox/AudioUnitParameters.h>
#include <AudioToolbox/AudioUnitUtilities.h>
#include <AudioToolbox/AudioFormat.h>
#include <AudioToolbox/AudioUnit.h>
#include <AudioToolbox/ExtendedAudioFile.h>
#include <AudioToolbox/MusicDevice.h>
#include <AudioToolbox/MusicPlayer.h>
#include <AudioToolbox/AudioCodec.h>
#include <AudioToolbox/AUParameters.h>
#include <AudioToolbox/AUAudioUnit.h>
#include <AudioToolbox/AUAudioUnitImplementation.h>

// macOS only, as in Apple's AudioToolbox.h; the CA helper classes expect CoreServices/Carbon headers.
#if !TARGET_OS_IPHONE
#include <AudioToolbox/AudioHardwareService.h>
#include <CoreServices/CoreServices.h>
#endif

// OpenAL expects this
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

extern void CAShow(void* inObject);

#ifdef __cplusplus
}
#endif

#endif
