// MIDIEventListInit/MIDIEventListAdd behaviour as observed on macOS 26.1 (probe P6): words with the
// timestamp of the current packet join that packet, another timestamp opens a new one, wordCount 0
// returns the passed-in packet unchanged, and NULL is returned when the bytes needed from the start
// of the list (8 header + 12 packet header + 4 per word) exceed listSize.
#include <CoreMIDI/MIDIServices.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
    CHECK(sizeof(MIDIEventList) == 276);
    CHECK(offsetof(MIDIEventList, packet) == 8);
    CHECK(kMIDIProtocol_1_0 == 1 && kMIDIProtocol_2_0 == 2);
    CHECK(sizeof(MIDIProtocolID) == 4 && (MIDIProtocolID)-1 < 0);

    _Alignas(8) char buffer[1024];
    MIDIEventList *list = (MIDIEventList *)buffer;
    const uint32_t a = 0x20903C40u, b = 0x20803C40u;

    MIDIEventPacket *p = MIDIEventListInit(list, kMIDIProtocol_1_0);
    CHECK(p == &list->packet[0]);
    CHECK(list->protocol == kMIDIProtocol_1_0 && list->numPackets == 0);

    MIDIEventPacket *p1 = MIDIEventListAdd(list, sizeof buffer, p, 100, 1, &a);
    CHECK(p1 == p && list->numPackets == 1 && p->timeStamp == 100 && p->wordCount == 1);

    MIDIEventPacket *p2 = MIDIEventListAdd(list, sizeof buffer, p1, 100, 1, &b);
    CHECK(p2 == p1 && list->numPackets == 1 && p->wordCount == 2);
    CHECK(p->words[0] == a && p->words[1] == b);

    MIDIEventPacket *p3 = MIDIEventListAdd(list, sizeof buffer, p2, 200, 1, &a);
    CHECK(p3 == (MIDIEventPacket *)((char *)p + 12 + 2 * 4));
    CHECK(list->numPackets == 2 && p3->timeStamp == 200 && p3->wordCount == 1 && p3->words[0] == a);
    CHECK(p->wordCount == 2);
    CHECK(MIDIEventPacketNext(p) == p3 && MIDIEventPacketNext(p3) == (MIDIEventPacket *)&p3->words[1]);

    MIDIEventPacket *z = MIDIEventListAdd(list, sizeof buffer, p3, 300, 0, &a);
    CHECK(z == p3 && list->numPackets == 2 && p3->wordCount == 1);

    // Capacity, first add into an empty list: 8 + 12 + 4 * words.
    uint32_t w[8] = { 0 };
    p = MIDIEventListInit(list, kMIDIProtocol_2_0);
    CHECK(MIDIEventListAdd(list, 23, p, 1, 1, w) == NULL);
    CHECK(MIDIEventListAdd(list, 24, p, 1, 1, w) == p);
    p = MIDIEventListInit(list, kMIDIProtocol_2_0);
    CHECK(MIDIEventListAdd(list, 51, p, 1, 8, w) == NULL);
    CHECK(MIDIEventListAdd(list, 52, p, 1, 8, w) == p);

    // Appending to the current packet needs only the extra words; a new packet needs a header.
    // The append-capacity limits below (28, 43, 44 bytes) are inferred from the rule, not probed.
    p = MIDIEventListInit(list, kMIDIProtocol_2_0);
    p = MIDIEventListAdd(list, 28, p, 1, 1, w);
    CHECK(p != NULL && MIDIEventListAdd(list, 28, p, 1, 1, w) == p && p->wordCount == 2);
    CHECK(MIDIEventListAdd(list, 28, p, 1, 1, w) == NULL && p->wordCount == 2);
    CHECK(MIDIEventListAdd(list, 43, p, 2, 1, w) == NULL && list->numPackets == 1);
    CHECK(MIDIEventListAdd(list, 44, p, 2, 1, w) != NULL && list->numPackets == 2);

    if (!failures)
        puts("PASS");
    return failures != 0;
}
