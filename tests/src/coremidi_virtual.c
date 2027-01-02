// Copyright (C) 2026 Lubos Dolezel

// CoreMIDI within one process, from the documentation of MIDI Services: a client, virtual
// endpoints and ports, delivery both ways, unique IDs, notifications and disposal.
#include <CoreMIDI/MIDIServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL: line %d: %s\n", __LINE__, #x); failures++; } } while (0)

typedef struct {
    int arrived; // and not looked at yet
    int count;
    MIDITimeStamp time;
    UInt16 length;
    Byte data[8];
    void *refCon, *connRefCon;
    pthread_t thread;
} Received;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void record(Received *r, const MIDIPacketList *list, void *connRefCon)
{
    pthread_mutex_lock(&lock);
    r->time = list->packet[0].timeStamp;
    r->length = list->packet[0].length;
    memcpy(r->data, list->packet[0].data, r->length < 8 ? r->length : 8);
    r->connRefCon = connRefCon;
    r->thread = pthread_self();
    r->count++;
    r->arrived++;
    pthread_mutex_unlock(&lock);
}

static void readProc(const MIDIPacketList *list, void *refCon, void *connRefCon)
{
    Received *r = refCon;
    r->refCon = refCon;
    record(r, list, connRefCon);
}

static int arrives(Received *r, int milliseconds)
{
    for (;; milliseconds -= 5) {
        pthread_mutex_lock(&lock);
        int arrived = r->arrived > 0;
        if (arrived)
            r->arrived--;
        pthread_mutex_unlock(&lock);
        if (arrived || milliseconds <= 0)
            return arrived;
        usleep(5000);
    }
}

static struct { int added, removed, setup, property; MIDIObjectRef child; MIDIObjectType childType; pthread_t thread; } notes;

static void notifyProc(const MIDINotification *message, void *refCon)
{
    CHECK(refCon == &notes);
    notes.thread = pthread_self();
    if (message->messageID == kMIDIMsgObjectAdded || message->messageID == kMIDIMsgObjectRemoved) {
        const MIDIObjectAddRemoveNotification *n = (const MIDIObjectAddRemoveNotification *)message;
        CHECK(message->messageSize == sizeof(*n));
        notes.child = n->child;
        notes.childType = n->childType;
        if (message->messageID == kMIDIMsgObjectAdded)
            notes.added++;
        else
            notes.removed++;
    } else if (message->messageID == kMIDIMsgSetupChanged) {
        notes.setup++;
    } else if (message->messageID == kMIDIMsgPropertyChanged) {
        notes.property++;
    }
}

static void spin(void)
{
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
}

int main(void)
{
    static Byte buffer[256];
    MIDIPacketList *list = (MIDIPacketList *)buffer;
    const Byte noteOn[3] = { 0x90, 60, 100 };
    Received dest = { 0 }, input = { 0 };
    MIDIClientRef client = 0, other = 0;
    MIDIEndpointRef source = 0, destination = 0;
    MIDIPortRef inPort = 0, outPort = 0;
    MIDIObjectRef found = 0;
    MIDIObjectType type = kMIDIObjectType_Other;
    SInt32 sourceID = 0, destinationID = 0;
    CFStringRef name = NULL;
    int tag;

    ItemCount sources = MIDIGetNumberOfSources(), destinations = MIDIGetNumberOfDestinations();

    CHECK(MIDIClientCreate(CFSTR("test"), notifyProc, &notes, &client) == noErr && client != 0);
    CHECK(MIDIOutputPortCreate(client, CFSTR("out"), &outPort) == noErr && outPort != 0);
    CHECK(MIDIInputPortCreate(client, CFSTR("in"), readProc, &input, &inPort) == noErr && inPort != 0);
    CHECK(MIDIDestinationCreate(client, CFSTR("sink"), readProc, &dest, &destination) == noErr && destination != 0);
    spin();
    CHECK(notes.added == 1 && notes.setup >= 1);
    CHECK(notes.child == destination && notes.childType == kMIDIObjectType_Destination);
    CHECK(pthread_equal(notes.thread, pthread_self()));
    CHECK(MIDISourceCreate(client, CFSTR("keys"), &source) == noErr && source != 0);
    spin();
    CHECK(notes.added == 2 && notes.child == source && notes.childType == kMIDIObjectType_Source);
    CHECK(MIDIGetNumberOfSources() == sources + 1 && MIDIGetNumberOfDestinations() == destinations + 1);
    CHECK(MIDIGetSource(sources) == source && MIDIGetDestination(destinations) == destination);

    CHECK(MIDIObjectGetStringProperty(source, kMIDIPropertyName, &name) == noErr);
    CHECK(name && CFEqual(name, CFSTR("keys")));
    if (name)
        CFRelease(name);

    // MIDISend reaches the read procedure of the virtual destination, on another thread.
    MIDIPacket *packet = MIDIPacketListInit(list);
    CHECK(MIDIPacketListAdd(list, sizeof(buffer), packet, 1234, 3, noteOn) != NULL);
    CHECK(MIDISend(outPort, destination, list) == noErr);
    memset(buffer, 0, sizeof(buffer)); // the sender's list may be reused at once
    CHECK(arrives(&dest, 2000));
    CHECK(dest.refCon == &dest && dest.time == 1234 && dest.length == 3 && !memcmp(dest.data, noteOn, 3));
    CHECK(!pthread_equal(dest.thread, pthread_self()));

    // MIDIReceived reaches the input ports connected to the source.
    packet = MIDIPacketListInit(list);
    MIDIPacketListAdd(list, sizeof(buffer), packet, 99, 3, noteOn);
    CHECK(MIDIReceived(source, list) == noErr);
    CHECK(!arrives(&input, 200)); // not connected yet
    CHECK(MIDIPortConnectSource(inPort, source, &tag) == noErr);
    CHECK(MIDIReceived(source, list) == noErr);
    CHECK(arrives(&input, 2000));
    CHECK(input.connRefCon == &tag && input.time == 99 && !memcmp(input.data, noteOn, 3));
    CHECK(MIDIPortDisconnectSource(inPort, source) == noErr);
    CHECK(MIDIReceived(source, list) == noErr);
    CHECK(!arrives(&input, 200));

    // Unique IDs.
    CHECK(MIDIObjectGetIntegerProperty(source, kMIDIPropertyUniqueID, &sourceID) == noErr);
    CHECK(MIDIObjectGetIntegerProperty(destination, kMIDIPropertyUniqueID, &destinationID) == noErr);
    CHECK(sourceID != destinationID);
    CHECK(MIDIObjectFindByUniqueID(sourceID, &found, &type) == noErr);
    CHECK(found == source && type == kMIDIObjectType_Source);
    CHECK(MIDIObjectSetIntegerProperty(source, kMIDIPropertyUniqueID, destinationID) == kMIDIIDNotUnique);
    int properties = notes.property;
    CHECK(MIDIObjectSetIntegerProperty(source, kMIDIPropertyUniqueID, 424242) == noErr);
    spin();
    CHECK(notes.property == properties + 1);
    CHECK(MIDIObjectFindByUniqueID(424242, &found, &type) == noErr && found == source);
    CHECK(MIDIObjectFindByUniqueID(sourceID, &found, &type) == kMIDIObjectNotFound);

    // A source disposed while a port is connected to it.
    CHECK(MIDIPortConnectSource(inPort, source, &tag) == noErr);
    int removed = notes.removed;
    CHECK(MIDIEndpointDispose(source) == noErr);
    spin();
    CHECK(notes.removed == removed + 1 && notes.child == source);
    CHECK(MIDIReceived(source, list) != noErr);
    CHECK(!arrives(&input, 200));
    CHECK(MIDIGetNumberOfSources() == sources);

    // Disposing a client takes its ports and endpoints with it and leaves other clients alone.
    CHECK(MIDIClientCreate(CFSTR("other"), NULL, NULL, &other) == noErr);
    CHECK(MIDIClientDispose(0) == kMIDIInvalidClient);
    CHECK(MIDIClientDispose(client) == noErr);
    CHECK(MIDIGetNumberOfDestinations() == destinations);
    CHECK(MIDISend(outPort, destination, list) != noErr);
    CHECK(MIDIPortDispose(inPort) != noErr);
    CHECK(MIDIClientDispose(client) == kMIDIInvalidClient);
    CHECK(MIDIClientDispose(other) == noErr);

    if (!failures)
        puts("PASS");
    return failures != 0;
}
