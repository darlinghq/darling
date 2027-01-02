// Copyright (C) 2027 Lubos Dolezel

// A MusicPlayer whose sequence goes to a virtual MIDI destination: the destination gets the note-on and the note-off, in
// order and with time stamps.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreMIDI/MIDIServices.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL: line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct { MIDITimeStamp time; Byte data[3]; } notes[8];
static int count;

static void readProc(const MIDIPacketList *list, void *refCon, void *connRefCon)
{
    const MIDIPacket *packet = &list->packet[0];

    (void)refCon;
    (void)connRefCon;
    pthread_mutex_lock(&lock);
    for (UInt32 i = 0; i < list->numPackets; i++) {
        for (int at = 0; at + 3 <= packet->length && count < 8; at += 3) {
            notes[count].time = packet->timeStamp;
            memcpy(notes[count++].data, packet->data + at, 3);
        }
        packet = MIDIPacketNext(packet);
    }
    pthread_mutex_unlock(&lock);
}

int main(void)
{
    MIDIClientRef client = 0;
    MIDIEndpointRef destination = 0;
    MusicSequence sequence = NULL;
    MusicTrack track = NULL;
    MusicPlayer player = NULL;
    MIDINoteMessage note = { 2, 64, 90, 0, 0.5 };
    int received = 0;

    CHECK(MIDIClientCreate(CFSTR("test"), NULL, NULL, &client) == noErr);
    CHECK(MIDIDestinationCreate(client, CFSTR("synthesizer"), readProc, NULL, &destination) == noErr);
    CHECK(NewMusicSequence(&sequence) == noErr);
    CHECK(MusicSequenceNewTrack(sequence, &track) == noErr);
    CHECK(MusicTrackSetDestMIDIEndpoint(track, destination) == noErr);
    CHECK(MusicTrackNewMIDINoteEvent(track, 0.5, &note) == noErr);
    CHECK(NewMusicPlayer(&player) == noErr);
    CHECK(MusicPlayerSetSequence(player, sequence) == noErr);
    CHECK(MusicPlayerStart(player) == noErr);
    for (int i = 0; i < 1000 && received < 2; i++) {
        usleep(5000);
        pthread_mutex_lock(&lock);
        received = count;
        pthread_mutex_unlock(&lock);
    }
    CHECK(MusicPlayerStop(player) == noErr);
    CHECK(received >= 2);
    CHECK(notes[0].data[0] == 0x92 && notes[0].data[1] == 64 && notes[0].data[2] == 90);
    CHECK(notes[1].data[1] == 64 && (notes[1].data[0] == 0x82 || (notes[1].data[0] == 0x92 && notes[1].data[2] == 0)));
    CHECK(notes[0].time != 0 && notes[1].time > notes[0].time);
    CHECK(DisposeMusicPlayer(player) == noErr);
    CHECK(DisposeMusicSequence(sequence) == noErr);
    CHECK(MIDIClientDispose(client) == noErr);
    if (!failures)
        puts("PASS");
    return failures != 0;
}
