/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * The Note Allocator and the Tune Player (QuickTime Music Architecture). What
 * is heard is not checked: the events are observed through the Tune Player's
 * play procedure, its status and its completion procedure.
 */
#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <libkern/OSByteOrder.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned checks, failures;

#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

static volatile int done_calls, play_calls;
static long done_refcon, seeds[4];
static unsigned velocities[4];

static void done(const TuneStatus *status, long refCon)
{
    (void)status;
    done_refcon = refCon;
    ++done_calls;
}

static void play(unsigned long *event, long seed, long refCon)
{
    (void)refCon;
    if (play_calls < 4) {
        seeds[play_calls] = seed;
        velocities[play_calls] =
            (OSSwapBigToHostInt32((UInt32)event[0]) >> 11) & 0x7f;
    }
    ++play_calls;
}

static int wait_for(volatile int *value, int wanted)
{
    for (int i = 0; i < 500 && *value < wanted; ++i)
        usleep(10000);
    return *value >= wanted;
}

#define WORD(x) OSSwapHostToBigInt32(x)
/* Part, pitch, velocity and duration of a note event. */
#define NOTE(part, pitch, velocity, duration) \
    WORD(0x20000000u | (part) << 24 | ((pitch) - 32) << 18 | \
         (velocity) << 11 | (duration))
#define REST(duration) WORD(duration)
#define END WORD(0x60000000u)

static void note_allocator(void)
{
    NoteAllocator na = OpenDefaultComponent(kNoteAllocatorType, 0);
    NoteRequest request;
    NoteChannel channel = NULL;
    SynthesizerConnections input;
    long value = 0;

    CHECK(na != NULL);
    memset(&request, 0, sizeof(request));
    CHECK(NAStuffToneDescription(na, 1, &request.tone) == noErr);
    CHECK(OSSwapBigToHostInt32(request.tone.gmNumber) == 1);
    CHECK(request.tone.instrumentName[0] == 20);
    CHECK(NAStuffToneDescription(na, 0, &request.tone) == illegalInstrumentOSErr);
    CHECK(NAPickInstrument(na, NULL, NULL, &request.tone, 0, 0, 0, 0) == noErr);
    CHECK(NANewNoteChannel(na, &request, &channel) == noErr && channel != NULL);
    CHECK(NAPrerollNoteChannel(na, channel) == noErr);
    CHECK(NAPlayNote(na, channel, 60, 100) == noErr);
    CHECK(NAPlayNote(na, channel, 60, 0) == noErr);
    CHECK(NAPlayNote(na, channel, 60 * 256 + 128, 100) == noErr);
    CHECK(NAPlayNote(na, channel, 60 * 256 + 128, 0) == noErr);
    CHECK(NAPlayNote(na, channel, 200, 100) == paramErr);
    CHECK(NASetController(na, channel, 7, 64 << 8) == noErr);
    CHECK(NAGetController(na, channel, 7, &value) == noErr && value == 64 << 8);
    CHECK(NASetNoteChannelVolume(na, channel, 0x8000) == noErr);
    CHECK(NASetInstrumentNumber(na, channel, 41) == noErr);
    CHECK(NAResetNoteChannel(na, channel) == noErr);
    CHECK(NAGetController(na, channel, 7, &value) == noErr && value == 127 << 8);
    CHECK(NAUnrollNoteChannel(na, channel) == noErr);
    CHECK(NAGetDefaultMIDIInput(na, &input) == midiManagerAbsentOSErr);
    CHECK(NADisposeNoteChannel(na, channel) == noErr);
    CHECK(NAPlayNote(na, channel, 60, 100) == illegalNoteChannelOSErr);
    CHECK(CloseComponent(na) == noErr);
}

static void tune_player(void)
{
    TunePlayer tp = OpenDefaultComponent(kTunePlayerType, 0);
    static UInt32 header[24], tune[3], short_tune[3];
    NoteAllocator na;
    NoteChannel channel = NULL;
    TuneStatus status;
    SInt32 scale = 0;

    CHECK(tp != NULL);
    na = TuneGetNoteAllocator(tp);
    CHECK(na != NULL);

    /* One part, number 1: a note request general event and the end. */
    header[0] = WORD(0xf0000000u | 1u << 16 | 23);
    CHECK(NAStuffToneDescription(na, 1,
                                 &((NoteRequest *)&header[1])->tone) == noErr);
    header[22] = WORD(0xc0000000u | 1u << 16 | 23);
    header[23] = END;
    CHECK(TuneSetHeader(tp, (unsigned long *)header) == noErr);
    CHECK(TuneGetIndexedNoteChannel(tp, 0, NULL) == 1);
    CHECK(TuneGetIndexedNoteChannel(tp, 1, &channel) == 1 && channel != NULL);
    CHECK(TunePreroll(tp) == noErr);
    CHECK(TuneGetTimeScale(tp, &scale) == noErr && scale == 600);
    CHECK(TuneSetVolume(tp, 0x8000) == noErr && TuneGetVolume(tp) == 0x8000);

    tune[0] = NOTE(1, 60, 100, 300);
    tune[1] = REST(300);
    tune[2] = END;
    CHECK(TuneQueue(tp, (unsigned long *)tune, 0x10000, 0, 0xffffffffu, 0,
                    NewTuneCallBackUPP(done), 42) == noErr);
    CHECK(TuneGetStatus(tp, &status) == noErr);
    CHECK(status.tune == (unsigned long *)tune);
    CHECK(status.queueCount == 1 && status.queueSpots == kTuneQueueDepth - 1);
    CHECK(status.time >= 0 && status.time < 300);
    CHECK(wait_for(&done_calls, 1) && done_refcon == 42);
    CHECK(TuneGetStatus(tp, &status) == noErr && status.queueCount == 0);

    /* The queue's depth. */
    for (int i = 0; i < kTuneQueueDepth; ++i)
        CHECK(TuneQueue(tp, (unsigned long *)tune, 0x10000, 0, 0, 0, NULL, 0)
              == noErr);
    CHECK(TuneQueue(tp, (unsigned long *)tune, 0x10000, 0, 0, 0, NULL, 0)
          == tunePlayerFullOSErr);
    CHECK(TuneStop(tp, 0) == noErr);
    CHECK(TuneGetStatus(tp, &status) == noErr && status.queueCount == 0);

    /* A looping tune goes on until it is stopped. */
    CHECK(TuneQueue(tp, (unsigned long *)tune, 0x80000, 0, 0, kTuneLoopUntil,
                    done, 1) == noErr);
    usleep(400000);
    CHECK(TuneGetStatus(tp, &status) == noErr && status.queueCount == 1);
    CHECK(done_calls == 1);
    CHECK(TuneStop(tp, 0) == noErr);

    /* With no note channels every part is the program's: the start and the
     * end of a note, with one seed. */
    short_tune[0] = NOTE(1, 60, 100, 60);
    short_tune[1] = REST(120);
    short_tune[2] = END;
    CHECK(TuneSetNoteChannels(tp, 0, NULL, NewTunePlayCallBackUPP(play), 0)
          == noErr);
    CHECK(TuneGetIndexedNoteChannel(tp, 0, NULL) == 0);
    CHECK(TuneQueue(tp, (unsigned long *)short_tune, 0x10000, 0, 0, 0, done, 2)
          == noErr);
    CHECK(wait_for(&done_calls, 2));
    CHECK(play_calls == 2);
    CHECK(velocities[0] == 100 && velocities[1] == 0 && seeds[0] == seeds[1]);
    CHECK(CloseComponent(tp) == noErr);
}

int main(void)
{
    note_allocator();
    tune_player();
    printf("quicktime_tune_player: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
