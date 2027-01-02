// Copyright (C) 2027 Lubos Dolezel

// Time stamps, lists of several packets, system exclusive messages and the functions of MIDI Services that a system
// without devices answers. From the documentation of MIDI Services; what MIDISend does with the packets of a list, the
// size of the packets of MIDISendSysex and the error codes are those observed on macOS 10.14.4 (virtual endpoints).
#include <CoreMIDI/MIDIServices.h>
#include <CoreMIDI/MIDIDriver.h>
#include <CoreMIDI/MIDISetup.h>
#include <CoreMIDI/MIDIThruConnection.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL: line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static uint64_t ticks(double milliseconds)
{
    mach_timebase_info_data_t base;
    mach_timebase_info(&base);
    return (uint64_t)(milliseconds * 1e6 * base.denom / base.numer);
}

static double milliseconds(uint64_t from, uint64_t to)
{
    return ((double)to - (double)from) / (double)ticks(1);
}

// Everything that arrived, packet by packet
typedef struct {
    int list;            // the number of the list it came in
    MIDITimeStamp time;
    uint64_t arrival;
    UInt16 length;
    Byte data[256];
} Packet;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Packet packets[32];
static int packetCount, listCount;

static void readProc(const MIDIPacketList *list, void *refCon, void *connRefCon)
{
    const MIDIPacket *packet = &list->packet[0];
    uint64_t now = mach_absolute_time();

    (void)refCon;
    (void)connRefCon;
    pthread_mutex_lock(&lock);
    for (UInt32 i = 0; i < list->numPackets && packetCount < 32; i++) {
        Packet *p = &packets[packetCount++];
        p->list = listCount;
        p->time = packet->timeStamp;
        p->arrival = now;
        p->length = packet->length;
        memcpy(p->data, packet->data, packet->length < 256 ? packet->length : 256);
        packet = MIDIPacketNext(packet);
    }
    listCount++;
    pthread_mutex_unlock(&lock);
}

static void clear(void)
{
    pthread_mutex_lock(&lock);
    packetCount = listCount = 0;
    pthread_mutex_unlock(&lock);
}

static int arrived(int count, int timeout)
{
    int result;
    do {
        pthread_mutex_lock(&lock);
        result = packetCount;
        pthread_mutex_unlock(&lock);
        if (result >= count)
            return 1;
        usleep(5000);
    } while ((timeout -= 5) > 0);
    return 0;
}

static volatile int completions;

static void completed(MIDISysexSendRequest *request)
{
    CHECK(request->completionRefCon == &completions && request->complete);
    completions++;
}

static void testLists(MIDIPortRef port, MIDIEndpointRef destination)
{
    static union { MIDIPacketList list; Byte bytes[1024]; } u;
    const Byte on[3] = { 0x90, 60, 100 }, program[2] = { 0xC1, 7 }, sysex[7] = { 0xF0, 0x7E, 0x7F, 6, 1, 0xF7, 0 };
    uint64_t now = mach_absolute_time();

    // Packets of odd lengths follow each other without padding (on everything but arm)
    MIDIPacket *p = MIDIPacketListInit(&u.list);
    p = MIDIPacketListAdd(&u.list, sizeof(u), p, 0x0000000100000002ULL, 3, on);
    p = MIDIPacketListAdd(&u.list, sizeof(u), p, 0x0000000100000003ULL, 6, sysex);
    p = MIDIPacketListAdd(&u.list, sizeof(u), p, now, 2, program);
    CHECK(p != NULL && u.list.numPackets == 3);
#if !defined(__arm__) && !defined(__aarch64__)
    CHECK((Byte *)p - u.bytes == 4 + 13 + 16);
#endif
#ifdef __BIG_ENDIAN__
    CHECK(u.bytes[3] == 3 && u.bytes[7] == 1 && u.bytes[11] == 2 && u.bytes[12] == 0 && u.bytes[13] == 3);
#else
    CHECK(u.bytes[0] == 3 && u.bytes[4] == 2 && u.bytes[8] == 1 && u.bytes[12] == 3 && u.bytes[13] == 0);
#endif
    clear();
    CHECK(MIDISend(port, destination, &u.list) == noErr);
    CHECK(arrived(3, 2000));
    CHECK(listCount == 1);
    CHECK(packets[0].time == 0x0000000100000002ULL && packets[0].length == 3 && !memcmp(packets[0].data, on, 3));
    CHECK(packets[1].time == 0x0000000100000003ULL && packets[1].length == 6 && !memcmp(packets[1].data, sysex, 6));
    CHECK(packets[2].time == now && packets[2].length == 2 && !memcmp(packets[2].data, program, 2));
}

static void testSchedule(MIDIPortRef port, MIDIEndpointRef destination, MIDIEndpointRef source)
{
    static union { MIDIPacketList list; Byte bytes[1024]; } u;
    Byte message[3] = { 0x90, 60, 100 };
    uint64_t now = mach_absolute_time();
    MIDIPacket *p = MIDIPacketListInit(&u.list);

    // 300 ms and 600 ms from now, and one sent later that is due before both
    clear();
    p = MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(300), 3, message);
    message[1] = 61;
    MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(600), 3, message);
    CHECK(MIDISend(port, destination, &u.list) == noErr);
    message[1] = 62;
    p = MIDIPacketListInit(&u.list);
    MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(150), 3, message);
    CHECK(MIDISend(port, destination, &u.list) == noErr);
    CHECK(arrived(3, 3000));
    CHECK(listCount == 3);
    CHECK(packets[0].data[1] == 62 && packets[1].data[1] == 60 && packets[2].data[1] == 61);
    for (int i = 0; i < 3; i++) {
        double late = milliseconds(packets[i].time, packets[i].arrival);
        CHECK(late >= 0 && late < 100);
    }

    // What is not due yet can be taken back
    clear();
    now = mach_absolute_time();
    p = MIDIPacketListInit(&u.list);
    MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(200), 3, message);
    CHECK(MIDISend(port, destination, &u.list) == noErr);
    CHECK(MIDIFlushOutput(destination) == noErr);
    CHECK(MIDIFlushOutput(0) == noErr);
    CHECK(MIDIFlushOutput(0x7ffff) == -50);
    CHECK(!arrived(1, 500));

    // A destination with an advance schedule time gets its messages when they are sent
    clear();
    CHECK(MIDIObjectSetIntegerProperty(destination, kMIDIPropertyAdvanceScheduleTimeMuSec, 1000) == noErr);
    now = mach_absolute_time();
    p = MIDIPacketListInit(&u.list);
    MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(5000), 3, message);
    CHECK(MIDISend(port, destination, &u.list) == noErr);
    CHECK(arrived(1, 2000));
    CHECK(packets[0].time > packets[0].arrival);
    CHECK(MIDIObjectSetIntegerProperty(destination, kMIDIPropertyAdvanceScheduleTimeMuSec, 0) == noErr);

    // The same for what a virtual source sends
    clear();
    now = mach_absolute_time();
    p = MIDIPacketListInit(&u.list);
    MIDIPacketListAdd(&u.list, sizeof(u), p, now + ticks(200), 3, message);
    CHECK(MIDIReceived(source, &u.list) == noErr);
    CHECK(arrived(1, 2000));
    CHECK(packets[0].arrival >= now + ticks(200));
}

static void testSysex(MIDIEndpointRef destination)
{
    static Byte message[700];
    MIDISysexSendRequest request;

    for (int i = 0; i < 700; i++)
        message[i] = i & 0x7F;
    message[0] = 0xF0;
    message[699] = 0xF7;
    memset(&request, 0, sizeof(request));
    request.destination = destination;
    request.data = message;
    request.bytesToSend = sizeof(message);
    request.completionProc = completed;
    request.completionRefCon = (void *)&completions;
    clear();
    completions = 0;
    CHECK(MIDISendSysex(&request) == noErr);
    for (int i = 0; i < 600 && !completions; i++)
        usleep(5000);
    CHECK(completions == 1 && request.complete && request.bytesToSend == 0 && request.data == message + 700);
    CHECK(arrived(3, 1000) && packetCount == 3);
    CHECK(packets[0].length == 256 && packets[1].length == 256 && packets[2].length == 188);
    CHECK(!memcmp(packets[0].data, message, 256) && !memcmp(packets[1].data, message + 256, 256)
        && !memcmp(packets[2].data, message + 512, 188));

    // Aborted by the sender
    request.data = message;
    request.bytesToSend = sizeof(message);
    request.complete = false;
    completions = 0;
    CHECK(MIDISendSysex(&request) == noErr);
    request.complete = true;
    for (int i = 0; i < 600 && !completions; i++)
        usleep(5000);
    CHECK(completions == 1 && request.bytesToSend > 0);

    // To nobody, which is no error
    request.destination = 0x7ffff;
    request.data = message;
    request.bytesToSend = sizeof(message);
    completions = 0;
    CHECK(MIDISendSysex(&request) == noErr);
    for (int i = 0; i < 600 && !completions; i++)
        usleep(5000);
    CHECK(completions == 1 && request.complete && request.bytesToSend == 0);
}

static void testNoDevices(MIDIEndpointRef destination)
{
    MIDIEntityRef entity = 77;
    MIDIDeviceRef device = 77;
    MIDIThruConnectionParams params;
    CFDataRef connections = NULL;
    MIDISetupRef setup = 0;
    CFArrayRef drivers = NULL;
    CFStringRef driver = NULL;

    CHECK(MIDIEndpointGetEntity(destination, &entity) == kMIDIObjectNotFound && entity == 0);
    CHECK(MIDIEntityGetDevice(0, &device) == kMIDIObjectNotFound && device == 0);
    CHECK(MIDIDeviceGetNumberOfEntities(0) == 0 && MIDIDeviceGetEntity(0, 0) == 0);
    CHECK(MIDIEntityGetSource(0, 0) == 0 && MIDIEntityGetDestination(0, 0) == 0);
    CHECK(MIDIGetNumberOfExternalDevices() == 0 && MIDIGetExternalDevice(0) == 0);
    CHECK(MIDIRestart() == noErr);
    CHECK(MIDISetupGetCurrent(&setup) == -4 && MIDIGetSerialPortDrivers(&drivers) == -4);
    CHECK(MIDIGetSerialPortOwner(CFSTR("port"), &driver) == -4);
    CHECK(offsetof(MIDIThruConnectionParams, channelMap) == 140 && sizeof(params) == 204);
    memset(&params, 0xAA, sizeof(params));
    MIDIThruConnectionParamsInitialize(&params);
    CHECK(params.numSources == 0 && params.numDestinations == 0 && params.channelMap[0] == 0 && params.channelMap[15] == 15);
    CHECK(MIDIThruConnectionParamsSize(&params) == sizeof(params));
    CHECK(MIDIThruConnectionFind(CFSTR("org.darlinghq.test"), &connections) == noErr);
    CHECK(connections && CFDataGetLength(connections) == 0);
    if (connections)
        CFRelease(connections);
    CHECK(CFEqual(kMIDIPropertyFactoryPatchNameFile, CFSTR("factoryPatchFile")));
    CHECK(CFEqual(kMIDIPropertyUserPatchNameFile, CFSTR("userPatchFile")));
    CHECK(CFEqual(kMIDIDriverPropertyUsesSerial, CFSTR("MIDIDriverUsesSerial")));
}

static void testProperties(MIDIEndpointRef source)
{
    const UInt8 bytes[3] = { 1, 2, 3 };
    CFDataRef data = CFDataCreate(NULL, bytes, 3), gotData = NULL;
    CFStringRef string = NULL;
    CFPropertyListRef all = NULL;
    CFDictionaryRef dictionary = NULL;
    SInt32 number = 0;

    CHECK(MIDIObjectSetIntegerProperty(source, kMIDIPropertyReceiveChannels, 0x12345678) == noErr);
    CHECK(MIDIObjectGetIntegerProperty(source, kMIDIPropertyReceiveChannels, &number) == noErr && number == 0x12345678);
    CHECK(MIDIObjectGetStringProperty(source, kMIDIPropertyReceiveChannels, &string) == kMIDIWrongPropertyType);
    CHECK(MIDIObjectSetStringProperty(source, kMIDIPropertyModel, CFSTR("model")) == noErr);
    CHECK(MIDIObjectGetStringProperty(source, kMIDIPropertyModel, &string) == noErr && CFEqual(string, CFSTR("model")));
    CHECK(MIDIObjectSetDataProperty(source, CFSTR("data"), data) == noErr);
    CHECK(MIDIObjectGetDataProperty(source, CFSTR("data"), &gotData) == noErr && CFEqual(data, gotData));
    CHECK(MIDIObjectGetProperties(source, &all, false) == noErr && CFGetTypeID(all) == CFDictionaryGetTypeID());
    CHECK(MIDIObjectSetDictionaryProperty(source, kMIDIPropertyNameConfiguration, all) == noErr);
    CHECK(MIDIObjectGetDictionaryProperty(source, kMIDIPropertyNameConfiguration, &dictionary) == noErr
        && CFEqual(CFDictionaryGetValue(dictionary, kMIDIPropertyModel), CFSTR("model")));
    CHECK(MIDIObjectRemoveProperty(source, kMIDIPropertyModel) == noErr);
    CHECK(MIDIObjectGetStringProperty(source, kMIDIPropertyModel, &string) == kMIDIUnknownProperty);
    CFRelease(data);
}

int main(void)
{
    MIDIClientRef client = 0;
    MIDIEndpointRef source = 0, destination = 0;
    MIDIPortRef inPort = 0, outPort = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    CHECK(MIDIClientCreate(CFSTR("test"), NULL, NULL, &client) == noErr);
    CHECK(MIDIOutputPortCreate(client, CFSTR("out"), &outPort) == noErr);
    CHECK(MIDIInputPortCreate(client, CFSTR("in"), readProc, NULL, &inPort) == noErr);
    CHECK(MIDIDestinationCreate(client, CFSTR("sink"), readProc, NULL, &destination) == noErr);
    CHECK(MIDISourceCreate(client, CFSTR("keys"), &source) == noErr);
    CHECK(MIDIPortConnectSource(inPort, source, NULL) == noErr);
    testLists(outPort, destination);
    testSchedule(outPort, destination, source);
    testSysex(destination);
    testNoDevices(destination);
    testProperties(source);
    CHECK(MIDIClientDispose(client) == noErr);
    if (!failures)
        puts("PASS");
    return failures != 0;
}
