/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _QuickTimeMusic_H_
#define _QuickTimeMusic_H_

/* The Note Allocator and Tune Player of the QuickTime Music Architecture
 * (QuickTime Music Architecture, "Reference"). Like the rest of the Movie
 * Toolbox, 32-bit only. */

#include <MacTypes.h>
#include <CarbonCore/Components.h>
#include <CarbonCore/MacMemory.h>

#if !__LP64__

#ifdef __cplusplus
extern "C" {
#endif

/* Component types. */
enum {
    kNoteAllocatorType = 'nota',
    kNoteAllocatorComponentType = 'not2',
    kTunePlayerType = 'tune',
    kTunePlayerComponentType = 'tune'
};

/* TuneQueue flags. */
enum {
    kTuneStartNow = 1,
    kTuneDontClipNotes = 2,
    kTuneExcludeEdgeNotes = 4,
    kTuneQuickStart = 8,
    kTuneLoopUntil = 16,
    kTuneStartNewMaster = 16384
};

enum { kTuneQueueDepth = 8 };

/* NAPickInstrument flags. */
enum {
    kPickDontMix = 1,
    kPickSameSynth = 2,
    kPickUserInsts = 4,
    kPickEditAllowPick = 16
};

/* Drum kit instrument numbers; kFirstDrumkit itself is "no drum". */
enum {
    kFirstDrumkit = 16384,
    kLastDrumkit = kFirstDrumkit + 128
};

typedef ComponentInstance NoteAllocator;
typedef ComponentInstance TunePlayer;
typedef struct OpaqueNoteChannel *NoteChannel;
typedef struct TimeBaseRecord *TimeBase;

/* The type, numbers and the structures that hold them are big-endian, also on
 * a little-endian processor. */
typedef struct ToneDescription {
    OSType synthesizerType;
    Str31 synthesizerName;
    Str31 instrumentName;
    SInt32 instrumentNumber;
    SInt32 gmNumber;
} ToneDescription;

typedef struct NoteRequestInfo {
    UInt8 flags;
    UInt8 reserved;
    SInt16 polyphony;
    Fixed typicalPolyphony;
} NoteRequestInfo;

typedef struct NoteRequest {
    NoteRequestInfo info;
    ToneDescription tone;
} NoteRequest;

typedef struct SynthesizerConnections {
    OSType clientID;
    OSType inputPortID;
    OSType outputPortID;
    long midiChannel;
    long flags;
    long unique;
    long reserved1;
    long reserved2;
} SynthesizerConnections;

typedef struct TuneStatus {
    unsigned long *tune;
    unsigned long *tunePtr;
    SInt32 time;
    short queueCount;
    short queueSpots;
    SInt32 queueTime;
    long reserved[3];
} TuneStatus;

typedef void (*TuneCallBackProcPtr)(const TuneStatus *status, long refCon);
typedef TuneCallBackProcPtr TuneCallBackUPP;
typedef void (*TunePlayCallBackProcPtr)(unsigned long *event, long seed,
                                        long refCon);
typedef TunePlayCallBackProcPtr TunePlayCallBackUPP;

TuneCallBackUPP NewTuneCallBackUPP(TuneCallBackProcPtr userRoutine);
void DisposeTuneCallBackUPP(TuneCallBackUPP userUPP);
void InvokeTuneCallBackUPP(const TuneStatus *status, long refCon,
                           TuneCallBackUPP userUPP);
TunePlayCallBackUPP NewTunePlayCallBackUPP(TunePlayCallBackProcPtr userRoutine);
void DisposeTunePlayCallBackUPP(TunePlayCallBackUPP userUPP);
void InvokeTunePlayCallBackUPP(unsigned long *event, long seed, long refCon,
                               TunePlayCallBackUPP userUPP);

ComponentResult NANewNoteChannel(NoteAllocator na, NoteRequest *noteRequest,
                                 NoteChannel *outChannel);
ComponentResult NADisposeNoteChannel(NoteAllocator na, NoteChannel noteChannel);
ComponentResult NAGetNoteChannelInfo(NoteAllocator na, NoteChannel noteChannel,
                                     long *index, long *part);
ComponentResult NAPrerollNoteChannel(NoteAllocator na, NoteChannel noteChannel);
ComponentResult NAUnrollNoteChannel(NoteAllocator na, NoteChannel noteChannel);
ComponentResult NAResetNoteChannel(NoteAllocator na, NoteChannel noteChannel);
ComponentResult NASetNoteChannelVolume(NoteAllocator na,
                                       NoteChannel noteChannel, Fixed volume);
ComponentResult NAPlayNote(NoteAllocator na, NoteChannel noteChannel,
                           long pitch, long velocity);
ComponentResult NAGetController(NoteAllocator na, NoteChannel noteChannel,
                                long controllerNumber, long *controllerValue);
ComponentResult NASetController(NoteAllocator na, NoteChannel noteChannel,
                                long controllerNumber, long controllerValue);
ComponentResult NASetInstrumentNumber(NoteAllocator na,
                                      NoteChannel noteChannel,
                                      long instrumentNumber);
ComponentResult NAStuffToneDescription(NoteAllocator na, long gmNumber,
                                       ToneDescription *td);
/* No dialog is shown. */
ComponentResult NAPickInstrument(NoteAllocator na, void *filterProc,
                                 StringPtr prompt, ToneDescription *sd,
                                 unsigned long flags, long refCon,
                                 long reserved1, long reserved2);
ComponentResult NARegisterMusicDevice(NoteAllocator na, OSType synthType,
                                      Str31 name,
                                      SynthesizerConnections *connections);
ComponentResult NAGetDefaultMIDIInput(NoteAllocator na,
                                      SynthesizerConnections *sc);

ComponentResult TuneSetHeader(TunePlayer tp, unsigned long *header);
ComponentResult TuneSetHeaderWithSize(TunePlayer tp, unsigned long *header,
                                      unsigned long size);
ComponentResult TuneSetNoteChannels(TunePlayer tp, unsigned long count,
                                    NoteChannel *noteChannelList,
                                    TunePlayCallBackUPP playCallBackProc,
                                    long refCon);
ComponentResult TuneQueue(TunePlayer tp, unsigned long *tune, Fixed tuneRate,
                          unsigned long tuneStartPosition,
                          unsigned long tuneStopPosition,
                          unsigned long queueFlags,
                          TuneCallBackUPP callBackProc, long refCon);
ComponentResult TuneStop(TunePlayer tp, long stopFlags);
ComponentResult TuneGetStatus(TunePlayer tp, TuneStatus *status);
ComponentResult TuneSetVolume(TunePlayer tp, Fixed volume);
ComponentResult TuneGetVolume(TunePlayer tp);
ComponentResult TunePreroll(TunePlayer tp);
ComponentResult TuneUnroll(TunePlayer tp);
ComponentResult TuneGetTimeBase(TunePlayer tp, TimeBase *tb);
ComponentResult TuneSetTimeScale(TunePlayer tp, SInt32 scale);
ComponentResult TuneGetTimeScale(TunePlayer tp, SInt32 *scale);
ComponentResult TuneInstant(TunePlayer tp, unsigned long *tune,
                            unsigned long tunePosition);
ComponentResult TuneGetIndexedNoteChannel(TunePlayer tp, long i,
                                          NoteChannel *nc);
ComponentResult TuneSetSoundLocalization(TunePlayer tp, Handle data);
NoteAllocator TuneGetNoteAllocator(TunePlayer tp);

#ifdef __cplusplus
}
#endif

#endif /* !__LP64__ */

#endif
