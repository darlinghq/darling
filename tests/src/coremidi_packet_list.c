// CFLAGS: -framework CoreMIDI -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// MIDIPacketList layout, MIDIPacketListInit/MIDIPacketListAdd and a MIDI system with no devices. The structures are
// packed to 4 bytes, and MIDIPacketListAdd returns NULL when the list of listSize bytes has no room for the packet.
#include <CoreMIDI/MIDIServices.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
    CHECK(offsetof(MIDIPacket, data) == 10);
    CHECK(sizeof(MIDIPacket) == 268);
    CHECK(offsetof(MIDIPacketList, packet) == 4);

    _Alignas(8) char buffer[1024];
    MIDIPacketList *list = (MIDIPacketList *)buffer;
    const Byte message[3] = { 0x90, 60, 64 };

    MIDIPacket *p = MIDIPacketListInit(list);
    CHECK(p == &list->packet[0] && list->numPackets == 0);
    // 4 header + 10 packet header + 3 data
    CHECK(MIDIPacketListAdd(list, 16, p, 1, 3, message) == NULL && list->numPackets == 0);
    p = MIDIPacketListAdd(list, 17, p, 1, 3, message);
    CHECK(p == &list->packet[0] && list->numPackets == 1);
    CHECK(p != NULL && p->timeStamp == 1 && p->length == 3 && memcmp(p->data, message, 3) == 0);

    MIDIPacket *q = MIDIPacketListAdd(list, sizeof buffer, p, 2, 3, message);
    CHECK(q == MIDIPacketNext(p) && list->numPackets == 2);
    CHECK(MIDIPacketListAdd(list, sizeof buffer, q, 3, (ByteCount)-1, message) == NULL && list->numPackets == 2);

    MIDIClientRef client = 1;
    CHECK(MIDIClientCreate(CFSTR("test"), NULL, NULL, &client) == 0);
    CHECK(MIDIClientDispose(client) == 0);
    CHECK(MIDIGetNumberOfDevices() == 0 && MIDIGetNumberOfSources() == 0 && MIDIGetNumberOfDestinations() == 0);
    CHECK(MIDIGetSource(0) == 0 && MIDIGetDestination(0) == 0);

    if (!failures)
        puts("PASS");
    return failures != 0;
}
