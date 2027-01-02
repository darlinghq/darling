/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel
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

#include <CoreMIDI/MIDIServices.h>
#include <CoreMIDI/MIDISetup.h>
#include <CoreMIDI/MIDIThruConnection.h>
#include <CoreMIDI/MIDIDriver.h>
#include <CoreServices/CoreServices.h>
#include <mach/mach_time.h>
#if __BLOCKS__
#include <Block.h>
#endif
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

/*
 * In-process CoreMIDI object registry and virtual endpoint router.
 * Supports MIDI 1.0 (MIDIPacketList) and MIDI 2.0 (MIDIEventList) clients,
 * virtual sources/destinations, input/output ports, source connections,
 * object properties, unique ID lookup, and live packet delivery.
 */

typedef enum {
    DARLING_MIDI_CLIENT = 1,
    DARLING_MIDI_INPUT_PORT,
    DARLING_MIDI_OUTPUT_PORT,
    DARLING_MIDI_SOURCE,
    DARLING_MIDI_DESTINATION,
} DarlingMIDIObjectKind;

typedef struct DarlingMIDIConnection {
    MIDIEndpointRef source;
    void *connRefCon;
    struct DarlingMIDIConnection *next;
} DarlingMIDIConnection;

typedef struct DarlingMIDIObject {
    MIDIObjectRef ref;
    DarlingMIDIObjectKind kind;
    MIDIClientRef ownerClient;
    MIDIUniqueID uniqueID;
    MIDIProtocolID protocol;
    CFMutableDictionaryRef properties;

    /* Callbacks */
    MIDINotifyProc notifyProc;
    void *notifyRefCon;

    MIDIReadProc readProc;
    void *readRefCon;

#if __BLOCKS__
    MIDINotifyBlock notifyBlock;
    MIDIReadBlock readBlock;
    MIDIReceiveBlock receiveBlock;
#endif

    /* Input port source connections */
    DarlingMIDIConnection *connections;

    struct DarlingMIDIObject *next;
} DarlingMIDIObject;

static pthread_mutex_t gMIDILock = PTHREAD_MUTEX_INITIALIZER;
static DarlingMIDIObject *gMIDIObjects = NULL;
static MIDIObjectRef gNextMIDIRef = 1;
static MIDIUniqueID gNextUniqueID = 1000;

static DarlingMIDIObject *findObjectLocked(MIDIObjectRef ref)
{
    if (ref == 0)
        return NULL;
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->ref == ref)
            return o;
    }
    return NULL;
}

static MIDIObjectType objectTypeForKind(DarlingMIDIObjectKind kind)
{
    switch (kind) {
    case DARLING_MIDI_SOURCE:
        return kMIDIObjectType_Source;
    case DARLING_MIDI_DESTINATION:
        return kMIDIObjectType_Destination;
    default:
        return kMIDIObjectType_Other;
    }
}

static DarlingMIDIObject *createObjectLocked(DarlingMIDIObjectKind kind, MIDIClientRef owner, CFStringRef name, MIDIProtocolID protocol)
{
    DarlingMIDIObject *obj = (DarlingMIDIObject *)calloc(1, sizeof(DarlingMIDIObject));
    if (!obj)
        return NULL;
    obj->ref = gNextMIDIRef++;
    obj->kind = kind;
    obj->ownerClient = owner;
    obj->uniqueID = gNextUniqueID++;
    obj->protocol = protocol ? protocol : kMIDIProtocol_1_0;
    obj->properties = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    if (name) {
        CFDictionarySetValue(obj->properties, kMIDIPropertyName, name);
        CFDictionarySetValue(obj->properties, kMIDIPropertyDisplayName, name);
    }
    CFNumberRef uidNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &obj->uniqueID);
    if (uidNum) {
        CFDictionarySetValue(obj->properties, kMIDIPropertyUniqueID, uidNum);
        CFRelease(uidNum);
    }
    SInt32 protoVal = (SInt32)obj->protocol;
    CFNumberRef protoNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &protoVal);
    if (protoNum) {
        CFDictionarySetValue(obj->properties, kMIDIPropertyProtocolID, protoNum);
        CFRelease(protoNum);
    }

    obj->next = gMIDIObjects;
    gMIDIObjects = obj;
    return obj;
}

static void freeObject(DarlingMIDIObject *obj)
{
    if (!obj)
        return;
    if (obj->properties)
        CFRelease(obj->properties);
#if __BLOCKS__
    if (obj->notifyBlock)
        Block_release(obj->notifyBlock);
    if (obj->readBlock)
        Block_release(obj->readBlock);
    if (obj->receiveBlock)
        Block_release(obj->receiveBlock);
#endif
    DarlingMIDIConnection *c = obj->connections;
    while (c) {
        DarlingMIDIConnection *next = c->next;
        free(c);
        c = next;
    }
    free(obj);
}

/*
 * Clients are told about changes on the run loop that was current when the first client
 * was created, as MIDIClientCreate documents.
 */
static CFRunLoopRef gNotifyRunLoop = NULL;

typedef union DarlingMIDINotice {
    MIDINotification header;
    MIDIObjectAddRemoveNotification addRemove;
    MIDIObjectPropertyChangeNotification property;
} DarlingMIDINotice;

static void deliverNotice(CFRunLoopTimerRef timer, void *info)
{
    DarlingMIDINotice *notice = (DarlingMIDINotice *)info;
    MIDIClientRef last = 0;

    (void)timer;
    for (;;) {
        DarlingMIDIObject *client = NULL;
        MIDINotifyProc proc = NULL;
        void *refCon = NULL;
#if __BLOCKS__
        MIDINotifyBlock block = NULL;
#endif

        /* The next client after the last one told; callbacks run unlocked and may dispose. */
        pthread_mutex_lock(&gMIDILock);
        for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
            if (o->kind == DARLING_MIDI_CLIENT && o->ref > last && (!client || o->ref < client->ref))
                client = o;
        }
        if (client) {
            last = client->ref;
            proc = client->notifyProc;
            refCon = client->notifyRefCon;
#if __BLOCKS__
            block = client->notifyBlock ? Block_copy(client->notifyBlock) : NULL;
#endif
        }
        pthread_mutex_unlock(&gMIDILock);

        if (!client)
            break;
        if (proc)
            proc(&notice->header, refCon);
#if __BLOCKS__
        if (block) {
            block(&notice->header);
            Block_release(block);
        }
#endif
    }
    if (notice->header.messageID == kMIDIMsgPropertyChanged)
        CFRelease(notice->property.propertyName);
    free(notice);
}

static void postNoticeLocked(const DarlingMIDINotice *source)
{
    static CFAbsoluteTime lastFireDate = 0;
    DarlingMIDINotice *notice;
    CFRunLoopTimerContext context = { 0 };
    CFRunLoopTimerRef timer;
    CFAbsoluteTime when;

    if (!gNotifyRunLoop || !(notice = (DarlingMIDINotice *)malloc(sizeof(*notice))))
        return;
    *notice = *source;
    if (notice->header.messageID == kMIDIMsgPropertyChanged)
        CFRetain(notice->property.propertyName);
    /* Distinct increasing fire dates keep the notifications in order. */
    when = CFAbsoluteTimeGetCurrent();
    if (when <= lastFireDate)
        when = lastFireDate + 0.000001;
    lastFireDate = when;
    context.info = notice;
    timer = CFRunLoopTimerCreate(kCFAllocatorDefault, when, 0, 0, 0, deliverNotice, &context);
    CFRunLoopAddTimer(gNotifyRunLoop, timer, kCFRunLoopCommonModes);
    CFRelease(timer);
    CFRunLoopWakeUp(gNotifyRunLoop);
}

static void postSetupChangedLocked(void)
{
    DarlingMIDINotice notice = { { kMIDIMsgSetupChanged, sizeof(MIDINotification) } };
    postNoticeLocked(&notice);
}

/* Sources and destinations are the objects clients can see; ports and clients are not. */
static void postAddRemoveLocked(const DarlingMIDIObject *obj, MIDINotificationMessageID message)
{
    DarlingMIDINotice notice;

    if (obj->kind != DARLING_MIDI_SOURCE && obj->kind != DARLING_MIDI_DESTINATION)
        return;
    memset(&notice, 0, sizeof(notice));
    notice.addRemove.messageID = message;
    notice.addRemove.messageSize = sizeof(MIDIObjectAddRemoveNotification);
    notice.addRemove.parentType = kMIDIObjectType_Other;
    notice.addRemove.child = obj->ref;
    notice.addRemove.childType = objectTypeForKind(obj->kind);
    postNoticeLocked(&notice);
    postSetupChangedLocked();
}

static void postPropertyChangedLocked(const DarlingMIDIObject *obj, CFStringRef propertyID)
{
    DarlingMIDINotice notice;

    if (obj->kind != DARLING_MIDI_SOURCE && obj->kind != DARLING_MIDI_DESTINATION)
        return;
    memset(&notice, 0, sizeof(notice));
    notice.property.messageID = kMIDIMsgPropertyChanged;
    notice.property.messageSize = sizeof(MIDIObjectPropertyChangeNotification);
    notice.property.object = obj->ref;
    notice.property.objectType = objectTypeForKind(obj->kind);
    notice.property.propertyName = propertyID;
    postNoticeLocked(&notice);
}

static void removeConnectionsToSourceLocked(MIDIEndpointRef src)
{
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind != DARLING_MIDI_INPUT_PORT)
            continue;
        DarlingMIDIConnection **pp = &o->connections;
        while (*pp) {
            if ((*pp)->source == src) {
                DarlingMIDIConnection *dead = *pp;
                *pp = dead->next;
                free(dead);
            } else {
                pp = &(*pp)->next;
            }
        }
    }
}

static OSStatus disposeObjectLocked(MIDIObjectRef ref, DarlingMIDIObjectKind expectedKind1, DarlingMIDIObjectKind expectedKind2)
{
    DarlingMIDIObject **pp = &gMIDIObjects;
    while (*pp) {
        if ((*pp)->ref == ref) {
            DarlingMIDIObject *obj = *pp;
            if (expectedKind1 != 0 && obj->kind != expectedKind1 && obj->kind != expectedKind2)
                return kMIDIObjectNotFound;
            *pp = obj->next;
            if (obj->kind == DARLING_MIDI_SOURCE)
                removeConnectionsToSourceLocked(ref);
            postAddRemoveLocked(obj, kMIDIMsgObjectRemoved);
            freeObject(obj);
            return 0;
        }
        pp = &(*pp)->next;
    }
    return kMIDIObjectNotFound;
}

/* Convert a MIDI 1.0 packet list into a MIDI 1.0 UMP MIDIEventList (best-effort for channel/system messages). */
static void packetListToEventList(const MIDIPacketList *pktlist, MIDIEventList *outList, size_t outListBytes)
{
    MIDIEventPacket *cur = MIDIEventListInit(outList, kMIDIProtocol_1_0);
    const MIDIPacket *pkt = &pktlist->packet[0];
    for (UInt32 i = 0; i < pktlist->numPackets; i++) {
        UInt16 pos = 0;
        while (pos < pkt->length) {
            uint8_t status = pkt->data[pos];
            uint32_t word = 0;
            UInt16 step = 1;
            if ((status & 0xF0) >= 0x80 && (status & 0xF0) <= 0xE0) {
                UInt16 msgLen = ((status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0) ? 2 : 3;
                if (pos + msgLen <= pkt->length) {
                    uint8_t d1 = (msgLen >= 2) ? pkt->data[pos + 1] : 0;
                    uint8_t d2 = (msgLen >= 3) ? pkt->data[pos + 2] : 0;
                    word = (0x2u << 28) | ((uint32_t)status << 16) | ((uint32_t)d1 << 8) | d2;
                    cur = MIDIEventListAdd(outList, outListBytes, cur, pkt->timeStamp, 1, &word);
                    if (!cur)
                        return;
                    step = msgLen;
                } else {
                    break;
                }
            } else if (status >= 0xF1 && status != 0xF7) {
                UInt16 msgLen = 1;
                if (status == 0xF1 || status == 0xF3) msgLen = 2;
                else if (status == 0xF2) msgLen = 3;
                if (pos + msgLen <= pkt->length) {
                    uint8_t d1 = (msgLen >= 2) ? pkt->data[pos + 1] : 0;
                    uint8_t d2 = (msgLen >= 3) ? pkt->data[pos + 2] : 0;
                    word = (0x1u << 28) | ((uint32_t)status << 16) | ((uint32_t)d1 << 8) | d2;
                    cur = MIDIEventListAdd(outList, outListBytes, cur, pkt->timeStamp, 1, &word);
                    if (!cur)
                        return;
                    step = msgLen;
                } else {
                    break;
                }
            }
            pos += step;
        }
        pkt = MIDIPacketNext(pkt);
    }
}

/* Convert a UMP MIDIEventList (type 1 system / type 2 MIDI 1.0 channel voice) to a MIDIPacketList. */
static void eventListToPacketList(const MIDIEventList *evtlist, MIDIPacketList *outList, size_t outListBytes)
{
    MIDIPacket *cur = MIDIPacketListInit(outList);
    const MIDIEventPacket *pkt = &evtlist->packet[0];
    for (uint32_t i = 0; i < evtlist->numPackets; i++) {
        for (uint32_t w = 0; w < pkt->wordCount; w++) {
            uint32_t word = pkt->words[w];
            uint8_t mt = (uint8_t)(word >> 28);
            if (mt == 0x2 || mt == 0x1) {
                Byte bytes[3];
                bytes[0] = (Byte)((word >> 16) & 0xFF);
                bytes[1] = (Byte)((word >> 8) & 0xFF);
                bytes[2] = (Byte)(word & 0xFF);
                ByteCount len = 3;
                if (mt == 0x2) {
                    uint8_t hi = bytes[0] & 0xF0;
                    if (hi == 0xC0 || hi == 0xD0) len = 2;
                } else {
                    if (bytes[0] == 0xF1 || bytes[0] == 0xF3) len = 2;
                    else if (bytes[0] == 0xF2) len = 3;
                    else len = 1;
                }
                cur = MIDIPacketListAdd(outList, outListBytes, cur, pkt->timeStamp, len, bytes);
                if (!cur)
                    return;
            } else if (mt == 0x4 && w + 1 < pkt->wordCount) {
                /* Basic MIDI 2.0 channel voice -> MIDI 1.0 downgrade for note/CC/program/pitch */
                uint32_t w2 = pkt->words[++w];
                uint8_t status = (uint8_t)((word >> 16) & 0xFF);
                uint8_t hi = status & 0xF0;
                Byte bytes[3] = { status, 0, 0 };
                ByteCount len = 3;
                if (hi == 0x80 || hi == 0x90) {
                    bytes[1] = (Byte)((word >> 8) & 0x7F);
                    bytes[2] = (Byte)((w2 >> 25) & 0x7F);
                    if (hi == 0x90 && bytes[2] == 0 && (w2 >> 16) != 0)
                        bytes[2] = 1;
                } else if (hi == 0xB0) {
                    bytes[1] = (Byte)((word >> 8) & 0x7F);
                    bytes[2] = (Byte)((w2 >> 25) & 0x7F);
                } else if (hi == 0xC0) {
                    bytes[1] = (Byte)((w2 >> 24) & 0x7F);
                    len = 2;
                } else if (hi == 0xE0) {
                    uint16_t v14 = (uint16_t)(w2 >> 18);
                    bytes[1] = (Byte)(v14 & 0x7F);
                    bytes[2] = (Byte)((v14 >> 7) & 0x7F);
                } else {
                    continue;
                }
                cur = MIDIPacketListAdd(outList, outListBytes, cur, pkt->timeStamp, len, bytes);
                if (!cur)
                    return;
            }
        }
        pkt = MIDIEventPacketNext(pkt);
    }
}

typedef struct DeliveryTarget {
    MIDIReadProc readProc;
    void *readRefCon;
#if __BLOCKS__
    MIDIReadBlock readBlock;
    MIDIReceiveBlock receiveBlock;
#endif
    void *connRefCon;
} DeliveryTarget;

static void setTarget(DeliveryTarget *target, const DarlingMIDIObject *obj, void *connRefCon)
{
    target->readProc = obj->readProc;
    target->readRefCon = obj->readRefCon;
#if __BLOCKS__
    target->readBlock = obj->readBlock ? Block_copy(obj->readBlock) : NULL;
    target->receiveBlock = obj->receiveBlock ? Block_copy(obj->receiveBlock) : NULL;
#endif
    target->connRefCon = connRefCon;
}

static void releaseTargets(DeliveryTarget *targets, size_t count)
{
#if __BLOCKS__
    for (size_t i = 0; i < count; i++) {
        if (targets[i].readBlock)
            Block_release(targets[i].readBlock);
        if (targets[i].receiveBlock)
            Block_release(targets[i].receiveBlock);
    }
#endif
    free(targets);
}

static void deliverPacketListToTargets(DeliveryTarget *targets, size_t count, const MIDIPacketList *pktlist)
{
    if (!targets || count == 0 || !pktlist)
        return;

#if __BLOCKS__
    uint8_t evtBuf[4096];
    MIDIEventList *evtList = NULL;
#endif

    for (size_t i = 0; i < count; i++) {
        if (targets[i].readProc) {
            targets[i].readProc(pktlist, targets[i].readRefCon, targets[i].connRefCon);
#if __BLOCKS__
        } else if (targets[i].readBlock) {
            targets[i].readBlock(pktlist, targets[i].connRefCon);
        } else if (targets[i].receiveBlock) {
            if (!evtList) {
                evtList = (MIDIEventList *)evtBuf;
                packetListToEventList(pktlist, evtList, sizeof(evtBuf));
            }
            if (evtList->numPackets > 0)
                targets[i].receiveBlock(evtList, targets[i].connRefCon);
#endif
        }
    }
}

static void deliverEventListToTargets(DeliveryTarget *targets, size_t count, const MIDIEventList *evtlist)
{
    if (!targets || count == 0 || !evtlist)
        return;

    uint8_t pktBuf[4096];
    MIDIPacketList *pktList = NULL;

    for (size_t i = 0; i < count; i++) {
#if __BLOCKS__
        if (targets[i].receiveBlock) {
            targets[i].receiveBlock(evtlist, targets[i].connRefCon);
            continue;
        }
#endif
        if (!pktList) {
            pktList = (MIDIPacketList *)pktBuf;
            eventListToPacketList(evtlist, pktList, sizeof(pktBuf));
        }
        if (pktList->numPackets > 0) {
            if (targets[i].readProc)
                targets[i].readProc(pktList, targets[i].readRefCon, targets[i].connRefCon);
#if __BLOCKS__
            else if (targets[i].readBlock)
                targets[i].readBlock(pktList, targets[i].connRefCon);
#endif
        }
    }
}

static DeliveryTarget *snapshotDestinationTargetLocked(MIDIEndpointRef dest, size_t *outCount)
{
    *outCount = 0;
    DarlingMIDIObject *obj = findObjectLocked(dest);
    if (!obj || obj->kind != DARLING_MIDI_DESTINATION)
        return NULL;
    DeliveryTarget *t = (DeliveryTarget *)calloc(1, sizeof(DeliveryTarget));
    if (!t)
        return NULL;
    setTarget(t, obj, NULL);
    *outCount = 1;
    return t;
}

static DeliveryTarget *snapshotSourceSubscribersLocked(MIDIEndpointRef src, size_t *outCount)
{
    *outCount = 0;
    size_t cap = 0;
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind != DARLING_MIDI_INPUT_PORT)
            continue;
        for (DarlingMIDIConnection *c = o->connections; c != NULL; c = c->next) {
            if (c->source == src)
                cap++;
        }
    }
    if (cap == 0)
        return NULL;
    DeliveryTarget *arr = (DeliveryTarget *)calloc(cap, sizeof(DeliveryTarget));
    if (!arr)
        return NULL;
    size_t idx = 0;
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind != DARLING_MIDI_INPUT_PORT)
            continue;
        for (DarlingMIDIConnection *c = o->connections; c != NULL; c = c->next) {
            if (c->source == src && idx < cap) {
                setTarget(&arr[idx++], o, c->connRefCon);
            }
        }
    }
    *outCount = idx;
    return arr;
}

/* ==================== Clients ==================== */

OSStatus MIDIClientCreate(CFStringRef name, MIDINotifyProc notifyProc, void *notifyRefCon, MIDIClientRef *outClient)
{
    if (!outClient) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_CLIENT, 0, name, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->notifyProc = notifyProc;
    obj->notifyRefCon = notifyRefCon;
    if (!gNotifyRunLoop)
        gNotifyRunLoop = (CFRunLoopRef)CFRetain(CFRunLoopGetCurrent());
    *outClient = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

#if __BLOCKS__
OSStatus MIDIClientCreateWithBlock(CFStringRef name, MIDIClientRef *outClient, MIDINotifyBlock notifyBlock)
{
    if (!outClient) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_CLIENT, 0, name, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->notifyBlock = notifyBlock ? Block_copy(notifyBlock) : NULL;
    if (!gNotifyRunLoop)
        gNotifyRunLoop = (CFRunLoopRef)CFRetain(CFRunLoopGetCurrent());
    *outClient = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}
#endif

OSStatus MIDIClientDispose(MIDIClientRef client)
{
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *object = findObjectLocked(client);
    if (!object || object->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    /* Dispose all owned ports and endpoints */
    DarlingMIDIObject **pp = &gMIDIObjects;
    while (*pp) {
        if ((*pp)->ownerClient == client) {
            DarlingMIDIObject *child = *pp;
            *pp = child->next;
            if (child->kind == DARLING_MIDI_SOURCE)
                removeConnectionsToSourceLocked(child->ref);
            postAddRemoveLocked(child, kMIDIMsgObjectRemoved);
            freeObject(child);
        } else {
            pp = &(*pp)->next;
        }
    }
    OSStatus err = disposeObjectLocked(client, DARLING_MIDI_CLIENT, DARLING_MIDI_CLIENT);
    pthread_mutex_unlock(&gMIDILock);
    return (err == kMIDIObjectNotFound) ? kMIDIInvalidClient : err;
}

/* ==================== Virtual Endpoints ==================== */

OSStatus MIDIDestinationCreate(MIDIClientRef client, CFStringRef name, MIDIReadProc readProc, void *refCon, MIDIEndpointRef *outDest)
{
    if (!outDest) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_DESTINATION, client, name, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->readProc = readProc;
    obj->readRefCon = refCon;
    *outDest = obj->ref;
    postAddRemoveLocked(obj, kMIDIMsgObjectAdded);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

#if __BLOCKS__
OSStatus MIDIDestinationCreateWithBlock(MIDIClientRef client, CFStringRef name, MIDIEndpointRef *outDest, MIDIReadBlock readBlock)
{
    if (!outDest) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_DESTINATION, client, name, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->readBlock = readBlock ? Block_copy(readBlock) : NULL;
    *outDest = obj->ref;
    postAddRemoveLocked(obj, kMIDIMsgObjectAdded);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

int32_t MIDIDestinationCreateWithProtocol(MIDIClientRef client, CFStringRef name,
    MIDIProtocolID protocol, MIDIEndpointRef *outDest, MIDIReceiveBlock readBlock)
{
    if (!outDest) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_DESTINATION, client, name, protocol);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->receiveBlock = readBlock ? Block_copy(readBlock) : NULL;
    *outDest = obj->ref;
    postAddRemoveLocked(obj, kMIDIMsgObjectAdded);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}
#endif

OSStatus MIDISourceCreate(MIDIClientRef client, CFStringRef name, MIDIEndpointRef *outSrc)
{
    return MIDISourceCreateWithProtocol(client, name, kMIDIProtocol_1_0, outSrc);
}

int32_t MIDISourceCreateWithProtocol(MIDIClientRef client, CFStringRef name,
    MIDIProtocolID protocol, MIDIEndpointRef *outSrc)
{
    if (!outSrc) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_SOURCE, client, name, protocol);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    *outSrc = obj->ref;
    postAddRemoveLocked(obj, kMIDIMsgObjectAdded);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIEndpointDispose(MIDIEndpointRef endpt)
{
    pthread_mutex_lock(&gMIDILock);
    OSStatus err = disposeObjectLocked(endpt, DARLING_MIDI_SOURCE, DARLING_MIDI_DESTINATION);
    pthread_mutex_unlock(&gMIDILock);
    return (err == kMIDIObjectNotFound) ? kMIDIUnknownEndpoint : err;
}

/* ==================== Ports ==================== */

OSStatus MIDIInputPortCreate(MIDIClientRef client, CFStringRef portName, MIDIReadProc readProc, void *refCon, MIDIPortRef *outPort)
{
    if (!outPort) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_INPUT_PORT, client, portName, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->readProc = readProc;
    obj->readRefCon = refCon;
    *outPort = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

#if __BLOCKS__
OSStatus MIDIInputPortCreateWithBlock(MIDIClientRef client, CFStringRef portName, MIDIPortRef *outPort, MIDIReadBlock readBlock)
{
    if (!outPort) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_INPUT_PORT, client, portName, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->readBlock = readBlock ? Block_copy(readBlock) : NULL;
    *outPort = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

int32_t MIDIInputPortCreateWithProtocol(MIDIClientRef client, CFStringRef portName,
    MIDIProtocolID protocol, MIDIPortRef *outPort, MIDIReceiveBlock receiveBlock)
{
    if (!outPort) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_INPUT_PORT, client, portName, protocol);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    obj->receiveBlock = receiveBlock ? Block_copy(receiveBlock) : NULL;
    *outPort = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}
#endif

OSStatus MIDIOutputPortCreate(MIDIClientRef client, CFStringRef portName, MIDIPortRef *outPort)
{
    if (!outPort) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *c = findObjectLocked(client);
    if (!c || c->kind != DARLING_MIDI_CLIENT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidClient;
    }
    DarlingMIDIObject *obj = createObjectLocked(DARLING_MIDI_OUTPUT_PORT, client, portName, kMIDIProtocol_1_0);
    if (!obj) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    *outPort = obj->ref;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIPortDispose(MIDIPortRef port)
{
    pthread_mutex_lock(&gMIDILock);
    OSStatus err = disposeObjectLocked(port, DARLING_MIDI_INPUT_PORT, DARLING_MIDI_OUTPUT_PORT);
    pthread_mutex_unlock(&gMIDILock);
    return (err == kMIDIObjectNotFound) ? kMIDIInvalidPort : err;
}

OSStatus MIDIPortConnectSource(MIDIPortRef port, MIDIEndpointRef source, void *connRefCon)
{
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *p = findObjectLocked(port);
    if (!p || p->kind != DARLING_MIDI_INPUT_PORT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidPort;
    }
    DarlingMIDIObject *s = findObjectLocked(source);
    if (!s || s->kind != DARLING_MIDI_SOURCE) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownEndpoint;
    }
    for (DarlingMIDIConnection *c = p->connections; c != NULL; c = c->next) {
        if (c->source == source) {
            c->connRefCon = connRefCon;
            pthread_mutex_unlock(&gMIDILock);
            return 0;
        }
    }
    DarlingMIDIConnection *conn = (DarlingMIDIConnection *)calloc(1, sizeof(DarlingMIDIConnection));
    if (!conn) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownError;
    }
    conn->source = source;
    conn->connRefCon = connRefCon;
    conn->next = p->connections;
    p->connections = conn;
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIPortDisconnectSource(MIDIPortRef port, MIDIEndpointRef source)
{
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *p = findObjectLocked(port);
    if (!p || p->kind != DARLING_MIDI_INPUT_PORT) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIInvalidPort;
    }
    DarlingMIDIConnection **pp = &p->connections;
    while (*pp) {
        if ((*pp)->source == source) {
            DarlingMIDIConnection *dead = *pp;
            *pp = dead->next;
            free(dead);
            pthread_mutex_unlock(&gMIDILock);
            return 0;
        }
        pp = &(*pp)->next;
    }
    pthread_mutex_unlock(&gMIDILock);
    return kMIDINoConnection;
}

/* ==================== Enumeration ==================== */

ItemCount MIDIGetNumberOfSources(void)
{
    ItemCount count = 0;
    pthread_mutex_lock(&gMIDILock);
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind == DARLING_MIDI_SOURCE)
            count++;
    }
    pthread_mutex_unlock(&gMIDILock);
    return count;
}

MIDIEndpointRef MIDIGetSource(ItemCount sourceIndex)
{
    ItemCount idx = 0;
    MIDIEndpointRef result = 0;
    pthread_mutex_lock(&gMIDILock);
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind == DARLING_MIDI_SOURCE) {
            if (idx == sourceIndex) {
                result = o->ref;
                break;
            }
            idx++;
        }
    }
    pthread_mutex_unlock(&gMIDILock);
    return result;
}

ItemCount MIDIGetNumberOfDestinations(void)
{
    ItemCount count = 0;
    pthread_mutex_lock(&gMIDILock);
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind == DARLING_MIDI_DESTINATION)
            count++;
    }
    pthread_mutex_unlock(&gMIDILock);
    return count;
}

MIDIEndpointRef MIDIGetDestination(ItemCount destIndex)
{
    ItemCount idx = 0;
    MIDIEndpointRef result = 0;
    pthread_mutex_lock(&gMIDILock);
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->kind == DARLING_MIDI_DESTINATION) {
            if (idx == destIndex) {
                result = o->ref;
                break;
            }
            idx++;
        }
    }
    pthread_mutex_unlock(&gMIDILock);
    return result;
}

ItemCount MIDIGetNumberOfDevices(void) { return 0; }
MIDIDeviceRef MIDIGetDevice(ItemCount deviceIndex) { (void)deviceIndex; return 0; }
ItemCount MIDIGetNumberOfExternalDevices(void) { return 0; }
MIDIDeviceRef MIDIGetExternalDevice(ItemCount deviceIndex) { (void)deviceIndex; return 0; }
ItemCount MIDIDeviceGetNumberOfEntities(MIDIDeviceRef device) { (void)device; return 0; }
MIDIEntityRef MIDIDeviceGetEntity(MIDIDeviceRef device, ItemCount entityIndex) { (void)device; (void)entityIndex; return 0; }
ItemCount MIDIEntityGetNumberOfDestinations(MIDIEntityRef entity) { (void)entity; return 0; }
ItemCount MIDIEntityGetNumberOfSources(MIDIEntityRef entity) { (void)entity; return 0; }
MIDIEndpointRef MIDIEntityGetSource(MIDIEntityRef entity, ItemCount sourceIndex) { (void)entity; (void)sourceIndex; return 0; }
MIDIEndpointRef MIDIEntityGetDestination(MIDIEntityRef entity, ItemCount destIndex) { (void)entity; (void)destIndex; return 0; }

OSStatus MIDIEntityGetDevice(MIDIEntityRef entity, MIDIDeviceRef *outDevice)
{
    (void)entity;
    if (outDevice)
        *outDevice = 0;
    return kMIDIObjectNotFound;
}

/* Virtual endpoints belong to no entity, and there are no other endpoints. */
OSStatus MIDIEndpointGetEntity(MIDIEndpointRef endpoint, MIDIEntityRef *outEntity)
{
    (void)endpoint;
    if (outEntity)
        *outEntity = 0;
    return kMIDIObjectNotFound;
}

/* ==================== Properties & Lookup ==================== */

OSStatus MIDIObjectGetIntegerProperty(MIDIObjectRef obj, CFStringRef propertyID, SInt32 *outValue)
{
    if (!propertyID || !outValue) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFTypeRef val = CFDictionaryGetValue(o->properties, propertyID);
    if (!val) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownProperty;
    }
    if (CFGetTypeID(val) != CFNumberGetTypeID()) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIWrongPropertyType;
    }
    CFNumberGetValue((CFNumberRef)val, kCFNumberSInt32Type, outValue);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectSetIntegerProperty(MIDIObjectRef obj, CFStringRef propertyID, SInt32 value)
{
    if (!propertyID) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    if (CFEqual(propertyID, kMIDIPropertyUniqueID)) {
        for (DarlingMIDIObject *other = gMIDIObjects; other != NULL; other = other->next) {
            if (other != o && other->uniqueID == value) {
                pthread_mutex_unlock(&gMIDILock);
                return kMIDIIDNotUnique;
            }
        }
        o->uniqueID = value;
    }
    CFNumberRef num = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &value);
    if (num) {
        CFDictionarySetValue(o->properties, propertyID, num);
        CFRelease(num);
        postPropertyChangedLocked(o, propertyID);
    }
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectGetStringProperty(MIDIObjectRef obj, CFStringRef propertyID, CFStringRef *str)
{
    if (!propertyID || !str) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFTypeRef val = CFDictionaryGetValue(o->properties, propertyID);
    if (!val) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownProperty;
    }
    if (CFGetTypeID(val) != CFStringGetTypeID()) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIWrongPropertyType;
    }
    *str = (CFStringRef)CFRetain(val);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectSetStringProperty(MIDIObjectRef obj, CFStringRef propertyID, CFStringRef str)
{
    if (!propertyID || !str) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFDictionarySetValue(o->properties, propertyID, str);
    postPropertyChangedLocked(o, propertyID);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectGetDataProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDataRef *outData)
{
    if (!propertyID || !outData) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFTypeRef val = CFDictionaryGetValue(o->properties, propertyID);
    if (!val) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownProperty;
    }
    if (CFGetTypeID(val) != CFDataGetTypeID()) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIWrongPropertyType;
    }
    *outData = (CFDataRef)CFRetain(val);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectSetDataProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDataRef data)
{
    if (!propertyID || !data) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFDictionarySetValue(o->properties, propertyID, data);
    postPropertyChangedLocked(o, propertyID);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectGetDictionaryProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDictionaryRef *outDict)
{
    if (!propertyID || !outDict) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFTypeRef val = CFDictionaryGetValue(o->properties, propertyID);
    if (!val) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownProperty;
    }
    if (CFGetTypeID(val) != CFDictionaryGetTypeID()) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIWrongPropertyType;
    }
    *outDict = (CFDictionaryRef)CFRetain(val);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectSetDictionaryProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDictionaryRef dict)
{
    if (!propertyID || !dict) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFDictionarySetValue(o->properties, propertyID, dict);
    postPropertyChangedLocked(o, propertyID);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectGetProperties(MIDIObjectRef obj, CFPropertyListRef *outProperties, Boolean deep)
{
    (void)deep;
    if (!outProperties) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    *outProperties = CFDictionaryCreateCopy(kCFAllocatorDefault, o->properties);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectRemoveProperty(MIDIObjectRef obj, CFStringRef propertyID)
{
    if (!propertyID) return -50;
    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *o = findObjectLocked(obj);
    if (!o) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIObjectNotFound;
    }
    CFDictionaryRemoveValue(o->properties, propertyID);
    postPropertyChangedLocked(o, propertyID);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDIObjectFindByUniqueID(MIDIUniqueID inUniqueID, MIDIObjectRef *outObject, MIDIObjectType *outObjectType)
{
    pthread_mutex_lock(&gMIDILock);
    for (DarlingMIDIObject *o = gMIDIObjects; o != NULL; o = o->next) {
        if (o->uniqueID == inUniqueID) {
            if (outObject) *outObject = o->ref;
            if (outObjectType) *outObjectType = objectTypeForKind(o->kind);
            pthread_mutex_unlock(&gMIDILock);
            return 0;
        }
    }
    pthread_mutex_unlock(&gMIDILock);
    if (outObject) *outObject = 0;
    if (outObjectType) *outObjectType = kMIDIObjectType_Other;
    return kMIDIObjectNotFound;
}

/* ==================== Packet Builders & Delivery ==================== */

MIDIPacket *MIDIPacketListAdd(MIDIPacketList *pktlist, ByteCount listSize, MIDIPacket *curPacket, MIDITimeStamp time, ByteCount nData, const Byte *data)
{
    MIDIPacket *dest;
    uintptr_t needed;

    if (!pktlist || !curPacket || !data || nData > UINT16_MAX)
        return NULL;

    dest = (pktlist->numPackets == 0) ? curPacket : MIDIPacketNext(curPacket);
    needed = (uintptr_t)dest - (uintptr_t)pktlist + offsetof(MIDIPacket, data);
    if (needed > listSize || nData > listSize - needed)
        return NULL;

    dest->timeStamp = time;
    dest->length = (UInt16)nData;
    memcpy(dest->data, data, nData);
    pktlist->numPackets++;
    return dest;
}

MIDIPacket *MIDIPacketListInit(MIDIPacketList *pktlist)
{
    if (!pktlist)
        return NULL;
    pktlist->numPackets = 0;
    return &pktlist->packet[0];
}

/*
 * Read procedures run on a thread of CoreMIDI's own, not on the sender's: MIDISend and
 * MIDIReceived copy the packets and return. A packet whose time stamp is in the future is
 * delivered at that time. Who receives is decided at delivery, so a port or endpoint
 * disposed in between is not called.
 */
typedef struct DarlingMIDIDelivery {
    struct DarlingMIDIDelivery *next;
    uint64_t time; /* when it is due */
    struct DarlingMIDISysex *sysex; /* not a list, but the next step of a system exclusive message */
    MIDIEndpointRef endpoint;
    Boolean toDestination;
    Boolean isEventList;
    _Alignas(8) char list[1];
} DarlingMIDIDelivery;

static void continueSysex(DarlingMIDIDelivery *delivery);

/* By time, and by order of sending for the same time. */
static DarlingMIDIDelivery *gDeliveries = NULL;
static pthread_cond_t gDeliveryCondition = PTHREAD_COND_INITIALIZER;
static Boolean gDeliveryThreadRuns = false;

static void deliver(DarlingMIDIDelivery *delivery)
{
    size_t count = 0;
    DeliveryTarget *targets;

    if (delivery->sysex) {
        continueSysex(delivery);
        return;
    }
    pthread_mutex_lock(&gMIDILock);
    if (delivery->toDestination)
        targets = snapshotDestinationTargetLocked(delivery->endpoint, &count);
    else
        targets = snapshotSourceSubscribersLocked(delivery->endpoint, &count);
    pthread_mutex_unlock(&gMIDILock);
    if (targets) {
        if (delivery->isEventList)
            deliverEventListToTargets(targets, count, (const MIDIEventList *)delivery->list);
        else
            deliverPacketListToTargets(targets, count, (const MIDIPacketList *)delivery->list);
        releaseTargets(targets, count);
    }
    free(delivery);
}

/* The time until a later host time, or an hour if that is sooner. */
static struct timespec intervalUntil(uint64_t time, uint64_t now)
{
    const double longest = 3600e9;
    mach_timebase_info_data_t base;
    struct timespec interval;
    double nanoseconds;

    mach_timebase_info(&base);
    nanoseconds = (double)(time - now) * base.numer / base.denom;
    if (nanoseconds > longest)
        nanoseconds = longest;
    interval.tv_sec = (time_t)(nanoseconds / 1e9);
    interval.tv_nsec = (long)(nanoseconds - (double)interval.tv_sec * 1e9);
    return interval;
}

static void *deliveryThread(void *unused)
{
    (void)unused;
    pthread_setname_np("com.apple.coremidi.delivery");
    pthread_mutex_lock(&gMIDILock);
    for (;;) {
        DarlingMIDIDelivery *delivery = gDeliveries;
        uint64_t now = mach_absolute_time();

        if (!delivery) {
            pthread_cond_wait(&gDeliveryCondition, &gMIDILock);
        } else if (delivery->time > now) {
            struct timespec interval = intervalUntil(delivery->time, now);
            pthread_cond_timedwait_relative_np(&gDeliveryCondition, &gMIDILock, &interval);
        } else {
            gDeliveries = delivery->next;
            pthread_mutex_unlock(&gMIDILock);
            deliver(delivery);
            pthread_mutex_lock(&gMIDILock);
        }
    }
    return NULL;
}

static Boolean startDeliveryThreadLocked(void)
{
    pthread_attr_t attributes;
    struct sched_param priority;
    pthread_t thread;

    if (gDeliveryThreadRuns)
        return true;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    if (pthread_attr_getschedparam(&attributes, &priority) == 0) {
        priority.sched_priority = sched_get_priority_max(SCHED_OTHER);
        pthread_attr_setschedparam(&attributes, &priority);
    }
    gDeliveryThreadRuns = pthread_create(&thread, &attributes, deliveryThread, NULL) == 0;
    pthread_attr_destroy(&attributes);
    return gDeliveryThreadRuns;
}

static void addDeliveryLocked(DarlingMIDIDelivery *delivery)
{
    DarlingMIDIDelivery **pp = &gDeliveries;

    while (*pp && (*pp)->time <= delivery->time)
        pp = &(*pp)->next;
    delivery->next = *pp;
    *pp = delivery;
    if (gDeliveries == delivery)
        pthread_cond_signal(&gDeliveryCondition);
}

/* A destination that asks for its messages in advance does its own scheduling. */
static Boolean schedulesItselfLocked(const DarlingMIDIObject *obj)
{
    CFTypeRef value = CFDictionaryGetValue(obj->properties, kMIDIPropertyAdvanceScheduleTimeMuSec);
    SInt32 advance = 0;

    if (obj->kind != DARLING_MIDI_DESTINATION || !value || CFGetTypeID(value) != CFNumberGetTypeID())
        return false;
    CFNumberGetValue((CFNumberRef)value, kCFNumberSInt32Type, &advance);
    return advance != 0;
}

/* The two kinds of lists, seen as a header and a number of packets of varying length. */
static size_t listHeaderBytes(Boolean isEventList)
{
    return isEventList ? offsetof(MIDIEventList, packet) : offsetof(MIDIPacketList, packet);
}

static UInt32 listCount(const void *list, Boolean isEventList)
{
    return isEventList ? ((const MIDIEventList *)list)->numPackets : ((const MIDIPacketList *)list)->numPackets;
}

static MIDITimeStamp packetTime(const void *packet, Boolean isEventList)
{
    return isEventList ? ((const MIDIEventPacket *)packet)->timeStamp : ((const MIDIPacket *)packet)->timeStamp;
}

static const char *packetEnd(const void *packet, Boolean isEventList)
{
    if (isEventList)
        return (const char *)MIDIEventPacketNext((const MIDIEventPacket *)packet);
    return (const char *)&((const MIDIPacket *)packet)->data[((const MIDIPacket *)packet)->length];
}

static const char *packetAfter(const void *packet, Boolean isEventList)
{
    if (isEventList)
        return (const char *)MIDIEventPacketNext((const MIDIEventPacket *)packet);
    return (const char *)MIDIPacketNext((const MIDIPacket *)packet);
}

/* A delivery of count packets of a list, which are the bytes from first to end. */
static DarlingMIDIDelivery *createDelivery(MIDIEndpointRef endpoint, Boolean toDestination, Boolean isEventList,
    const void *list, UInt32 count, const char *first, const char *end, uint64_t time)
{
    size_t header = listHeaderBytes(isEventList);
    DarlingMIDIDelivery *delivery = (DarlingMIDIDelivery *)malloc(
        offsetof(DarlingMIDIDelivery, list) + header + (size_t)(end - first));

    if (!delivery)
        return NULL;
    delivery->next = NULL;
    delivery->time = time;
    delivery->sysex = NULL;
    delivery->endpoint = endpoint;
    delivery->toDestination = toDestination;
    delivery->isEventList = isEventList;
    memcpy(delivery->list, list, header);
    memcpy(delivery->list + header, first, (size_t)(end - first));
    if (isEventList)
        ((MIDIEventList *)delivery->list)->numPackets = count;
    else
        ((MIDIPacketList *)delivery->list)->numPackets = count;
    return delivery;
}

static OSStatus queueDelivery(MIDIEndpointRef endpoint, Boolean toDestination, Boolean isEventList, const void *list)
{
    UInt32 count = listCount(list, isEventList), i = 0;
    const char *packet = (const char *)list + listHeaderBytes(isEventList);
    uint64_t now, latest;

    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *obj = findObjectLocked(endpoint);
    if (!obj || obj->kind != (toDestination ? DARLING_MIDI_DESTINATION : DARLING_MIDI_SOURCE)) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIUnknownEndpoint;
    }
    if (!startDeliveryThreadLocked()) {
        pthread_mutex_unlock(&gMIDILock);
        return kMIDIMessageSendErr;
    }
    now = mach_absolute_time();
    latest = schedulesItselfLocked(obj) ? UINT64_MAX : now; /* of the time stamps that are delivered now */
    do {
        /* Packets that are due stay together in one list; each later one is a list of its own. */
        const char *first = packet, *end = packet;
        uint64_t time = now;
        UInt32 run = 0;

        while (i < count) {
            MIDITimeStamp stamp = packetTime(packet, isEventList);
            if (stamp > latest && run > 0)
                break;
            end = packetEnd(packet, isEventList);
            packet = packetAfter(packet, isEventList);
            run++;
            i++;
            if (stamp > latest) {
                time = stamp;
                break;
            }
        }
        DarlingMIDIDelivery *delivery = createDelivery(endpoint, toDestination, isEventList, list, run, first, end, time);
        if (!delivery) {
            pthread_mutex_unlock(&gMIDILock);
            return kMIDIMessageSendErr;
        }
        addDeliveryLocked(delivery);
    } while (i < count);
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

OSStatus MIDISend(MIDIPortRef port, MIDIEndpointRef dest, const MIDIPacketList *pktlist)
{
    (void)port;
    if (!pktlist)
        return -50;
    return queueDelivery(dest, true, false, pktlist);
}

OSStatus MIDIReceived(MIDIEndpointRef src, const MIDIPacketList *pktlist)
{
    if (!pktlist)
        return -50;
    return queueDelivery(src, false, false, pktlist);
}

/* Forgets what was sent to the destination, or to all of them, and is not due yet. */
OSStatus MIDIFlushOutput(MIDIEndpointRef dest)
{
    pthread_mutex_lock(&gMIDILock);
    if (dest) {
        DarlingMIDIObject *obj = findObjectLocked(dest);
        /* QUIRK: an unknown destination gives paramErr, where other calls give kMIDIUnknownEndpoint. Not documented.
         * Evidence: black-box observation on macOS 10.14.4 (tier 2). Test: coremidi_scheduling, testSchedule(). */
        if (!obj || obj->kind != DARLING_MIDI_DESTINATION) {
            pthread_mutex_unlock(&gMIDILock);
            return paramErr;
        }
    }
    DarlingMIDIDelivery **pp = &gDeliveries;
    uint64_t now = mach_absolute_time();
    while (*pp) {
        DarlingMIDIDelivery *delivery = *pp;
        if (delivery->time > now && !delivery->sysex && delivery->toDestination && (!dest || delivery->endpoint == dest)) {
            *pp = delivery->next;
            free(delivery);
        } else {
            pp = &delivery->next;
        }
    }
    pthread_mutex_unlock(&gMIDILock);
    return 0;
}

/* Asks the drivers to look for their devices again; there are no drivers. */
OSStatus MIDIRestart(void) { return 0; }

/*
 * System exclusive messages go out in packets of up to 256 bytes, no faster than the
 * destination takes them.
 *
 * QUIRK: the packets have 256 bytes and the time stamp 0, and a request for an unknown destination succeeds and is
 * completed in the same time as any other. Not documented. Evidence: black-box observation on macOS 10.14.4 (tier 2).
 * Test: coremidi_scheduling, testSysex().
 */
#define SYSEX_PACKET_BYTES 256
#define SYSEX_DEFAULT_SPEED 3125 /* bytes per second, that of a MIDI 1.0 cable */

typedef struct DarlingMIDISysex {
    MIDISysexSendRequest *request;
    UInt32 speed;
} DarlingMIDISysex;

/* Sends the next packet, and has the delivery thread go on when the destination has had the time to take it. */
static void sendSysexPacket(DarlingMIDISysex *sysex, DarlingMIDIDelivery *step)
{
    MIDISysexSendRequest *request = sysex->request;
    UInt32 bytes = request->bytesToSend < SYSEX_PACKET_BYTES ? request->bytesToSend : SYSEX_PACKET_BYTES;
    mach_timebase_info_data_t base;
    MIDIPacketList list;

    if (bytes) {
        MIDIPacketListAdd(&list, sizeof(list), MIDIPacketListInit(&list), 0, bytes, request->data);
        queueDelivery(request->destination, true, false, &list);
        request->data += bytes;
        request->bytesToSend -= bytes;
    }
    mach_timebase_info(&base);
    step->time = mach_absolute_time() + (uint64_t)bytes * 1000000000 / sysex->speed * base.denom / base.numer;
    pthread_mutex_lock(&gMIDILock);
    addDeliveryLocked(step);
    pthread_mutex_unlock(&gMIDILock);
}

static void continueSysex(DarlingMIDIDelivery *step)
{
    DarlingMIDISysex *sysex = step->sysex;
    MIDISysexSendRequest *request = sysex->request;

    if (!request->complete && request->bytesToSend) {
        sendSysexPacket(sysex, step);
        return;
    }
    free(sysex);
    free(step);
    /* Who waits for complete without a procedure may free the request at once. */
    MIDICompletionProc completionProc = request->completionProc;
    request->complete = true;
    if (completionProc)
        completionProc(request);
}

OSStatus MIDISendSysex(MIDISysexSendRequest *request)
{
    DarlingMIDISysex *sysex;
    DarlingMIDIDelivery *step;
    Boolean running;
    SInt32 speed = 0;

    if (!request || (!request->data && request->bytesToSend))
        return paramErr;
    if (MIDIObjectGetIntegerProperty(request->destination, kMIDIPropertyMaxSysExSpeed, &speed) != 0 || speed <= 0)
        speed = SYSEX_DEFAULT_SPEED;
    pthread_mutex_lock(&gMIDILock);
    running = startDeliveryThreadLocked();
    pthread_mutex_unlock(&gMIDILock);
    sysex = (DarlingMIDISysex *)calloc(1, sizeof(*sysex));
    step = (DarlingMIDIDelivery *)calloc(1, sizeof(*step));
    if (!running || !sysex || !step) {
        free(sysex);
        free(step);
        return kMIDIMessageSendErr;
    }
    sysex->request = request;
    sysex->speed = (UInt32)speed;
    step->sysex = sysex;
    request->complete = false;
    sendSysexPacket(sysex, step);
    return 0;
}

#define MIDI_EVENT_PACKET_HEADER_BYTES (offsetof(MIDIEventPacket, words))

MIDIEventPacket *MIDIEventListInit(MIDIEventList *evtlist, MIDIProtocolID protocol)
{
    evtlist->protocol = protocol;
    evtlist->numPackets = 0;
    return &evtlist->packet[0];
}

MIDIEventPacket *MIDIEventListAdd(MIDIEventList *evtlist, unsigned long listSize,
    MIDIEventPacket *curPacket, MIDITimeStamp time, unsigned long wordCount, const uint32_t *words)
{
    if (wordCount == 0)
        return curPacket;

    MIDIEventPacket *target = curPacket;
    unsigned long existing = 0;
    if (evtlist->numPackets > 0) {
        if (curPacket->timeStamp == time) {
            existing = curPacket->wordCount;
        } else {
            target = (MIDIEventPacket *)((char *)curPacket + MIDI_EVENT_PACKET_HEADER_BYTES
                + curPacket->wordCount * sizeof(uint32_t));
        }
    }

    uintptr_t end = (uintptr_t)target - (uintptr_t)evtlist + MIDI_EVENT_PACKET_HEADER_BYTES
        + (existing + wordCount) * sizeof(uint32_t);
    if (end > listSize)
        return NULL;

    if (target != curPacket || evtlist->numPackets == 0) {
        target->timeStamp = time;
        target->wordCount = 0;
        evtlist->numPackets++;
    }
    for (unsigned long i = 0; i < wordCount; i++)
        target->words[target->wordCount + i] = words[i];
    target->wordCount += (uint32_t)wordCount;
    return target;
}

int32_t MIDISendEventList(MIDIPortRef port, MIDIEndpointRef dest, const MIDIEventList *evtlist)
{
    (void)port;
    if (!evtlist)
        return -50;
    return queueDelivery(dest, true, true, evtlist);
}

int32_t MIDIReceivedEventList(MIDIEndpointRef src, const MIDIEventList *evtlist)
{
    if (!evtlist)
        return -50;
    return queueDelivery(src, false, true, evtlist);
}

/* ==================== Setups, Drivers & Thru Connections ==================== */

/*
 * QUIRK: the functions for setups and serial ports return unimpErr. Not documented, apart from being deprecated. Evidence:
 * black-box observation of MIDISetupGetCurrent, MIDIGetSerialPortDrivers and MIDIGetSerialPortOwner on macOS 10.14.4
 * (tier 2). GUESS: the other ones do the same. Those that create devices do it here because there are no devices.
 * Test: coremidi_scheduling, testNoDevices().
 */

OSStatus MIDISetupCreate(MIDISetupRef *outSetup) { if (outSetup) *outSetup = 0; return unimpErr; }
OSStatus MIDISetupDispose(MIDISetupRef setup) { (void)setup; return unimpErr; }
OSStatus MIDISetupInstall(MIDISetupRef setup) { (void)setup; return unimpErr; }
OSStatus MIDISetupGetCurrent(MIDISetupRef *outSetup) { if (outSetup) *outSetup = 0; return unimpErr; }
OSStatus MIDISetupToData(MIDISetupRef setup, CFDataRef *outData) { (void)setup; if (outData) *outData = NULL; return unimpErr; }
OSStatus MIDISetupFromData(CFDataRef data, MIDISetupRef *outSetup) { (void)data; if (outSetup) *outSetup = 0; return unimpErr; }

OSStatus MIDIDeviceAddEntity(MIDIDeviceRef device, CFStringRef name, Boolean embedded, ItemCount numSourceEndpoints,
    ItemCount numDestinationEndpoints, MIDIEntityRef *newEntity)
{
    (void)device; (void)name; (void)embedded; (void)numSourceEndpoints; (void)numDestinationEndpoints;
    if (newEntity)
        *newEntity = 0;
    return unimpErr;
}

OSStatus MIDIDeviceRemoveEntity(MIDIDeviceRef device, MIDIEntityRef entity) { (void)device; (void)entity; return unimpErr; }

OSStatus MIDIEntityAddOrRemoveEndpoints(MIDIEntityRef entity, ItemCount numSourceEndpoints, ItemCount numDestinationEndpoints)
{
    (void)entity; (void)numSourceEndpoints; (void)numDestinationEndpoints;
    return unimpErr;
}

OSStatus MIDISetupAddDevice(MIDIDeviceRef device) { (void)device; return unimpErr; }
OSStatus MIDISetupRemoveDevice(MIDIDeviceRef device) { (void)device; return unimpErr; }
OSStatus MIDISetupAddExternalDevice(MIDIDeviceRef device) { (void)device; return unimpErr; }
OSStatus MIDISetupRemoveExternalDevice(MIDIDeviceRef device) { (void)device; return unimpErr; }

OSStatus MIDIGetSerialPortOwner(CFStringRef portName, CFStringRef *outDriverName)
{
    (void)portName;
    if (outDriverName)
        *outDriverName = NULL;
    return unimpErr;
}

OSStatus MIDISetSerialPortOwner(CFStringRef portName, CFStringRef driverName) { (void)portName; (void)driverName; return unimpErr; }
OSStatus MIDIGetSerialPortDrivers(CFArrayRef *outDriverNames) { if (outDriverNames) *outDriverNames = NULL; return unimpErr; }

OSStatus MIDIExternalDeviceCreate(CFStringRef name, CFStringRef manufacturer, CFStringRef model, MIDIDeviceRef *outDevice)
{
    (void)name; (void)manufacturer; (void)model;
    if (outDevice)
        *outDevice = 0;
    return unimpErr;
}

OSStatus MIDIDeviceCreate(MIDIDriverRef owner, CFStringRef name, CFStringRef manufacturer, CFStringRef model, MIDIDeviceRef *outDevice)
{
    (void)owner;
    return MIDIExternalDeviceCreate(name, manufacturer, model, outDevice);
}

OSStatus MIDIDeviceDispose(MIDIDeviceRef device) { (void)device; return kMIDIObjectNotFound; }
ItemCount MIDIDeviceListGetNumberOfDevices(MIDIDeviceListRef list) { (void)list; return 0; }
MIDIDeviceRef MIDIDeviceListGetDevice(MIDIDeviceListRef list, ItemCount index) { (void)list; (void)index; return 0; }
OSStatus MIDIDeviceListAddDevice(MIDIDeviceListRef list, MIDIDeviceRef device) { (void)list; (void)device; return kMIDIObjectNotFound; }
OSStatus MIDIDeviceListDispose(MIDIDeviceListRef list) { (void)list; return kMIDIObjectNotFound; }
/* The reference constants are those of a driver's endpoints. */
OSStatus MIDIEndpointSetRefCons(MIDIEndpointRef endpoint, void *ref1, void *ref2) { (void)endpoint; (void)ref1; (void)ref2; return paramErr; }
OSStatus MIDIEndpointGetRefCons(MIDIEndpointRef endpoint, void **ref1, void **ref2) { (void)endpoint; (void)ref1; (void)ref2; return paramErr; }
CFRunLoopRef MIDIGetDriverIORunLoop(void) { return NULL; }
MIDIDeviceListRef MIDIGetDriverDeviceList(MIDIDriverRef driver) { (void)driver; return 0; }
OSStatus MIDIDriverEnableMonitoring(MIDIDriverRef driver, Boolean enabled) { (void)driver; (void)enabled; return unimpErr; }

/* No endpoints and no changes: zeroes, except that every channel is mapped to itself. */
void MIDIThruConnectionParamsInitialize(MIDIThruConnectionParams *params)
{
    memset(params, 0, sizeof(*params));
    for (UInt8 channel = 0; channel < 16; channel++)
        params->channelMap[channel] = channel;
}

OSStatus MIDIThruConnectionCreate(CFStringRef persistentOwnerID, CFDataRef params, MIDIThruConnectionRef *outConnection)
{
    (void)persistentOwnerID; (void)params;
    if (outConnection)
        *outConnection = 0;
    return unimpErr;
}

OSStatus MIDIThruConnectionDispose(MIDIThruConnectionRef connection) { (void)connection; return kMIDIObjectNotFound; }

OSStatus MIDIThruConnectionGetParams(MIDIThruConnectionRef connection, CFDataRef *outParams)
{
    (void)connection;
    if (outParams)
        *outParams = NULL;
    return kMIDIObjectNotFound;
}

OSStatus MIDIThruConnectionSetParams(MIDIThruConnectionRef connection, CFDataRef params)
{
    (void)connection; (void)params;
    return kMIDIObjectNotFound;
}

/* The list of connections, which is an empty one. */
OSStatus MIDIThruConnectionFind(CFStringRef persistentOwnerID, CFDataRef *outConnectionList)
{
    (void)persistentOwnerID;
    if (!outConnectionList)
        return paramErr;
    *outConnectionList = CFDataCreate(kCFAllocatorDefault, NULL, 0);
    return *outConnectionList ? 0 : kMIDIUnknownError;
}

/* ==================== Private Stubs ==================== */

void* MIDIConfigCheckVirginState(void) { return NULL; }
void* MIDIConfigDelete(void) { return NULL; }
void* MIDIConfigDuplicate(void) { return NULL; }
void* MIDIConfigExists(void) { return NULL; }
void* MIDIConfigGetCurrent(void) { return NULL; }
void* MIDIConfigGetList(void) { return NULL; }
void* MIDIConfigInstall(void) { return NULL; }
void* MIDIConfigNew(void) { return NULL; }
void* MIDIConfigRename(void) { return NULL; }
void* MIDIDeviceDBGetManufModelProperties(void) { return NULL; }
void* MIDIDeviceDBGetManufacturers(void) { return NULL; }
void* MIDIDeviceDBGetModels(void) { return NULL; }
void* MIDIGet32BitOnlyDrivers(void) { return NULL; }
void* MIDIServerIs32Bit(void) { return NULL; }
void* MIDIServerRun(void) { return NULL; }
void* MIDISetNotificationRunLoop(void) { return NULL; }
void* MIDITimerTaskCreate(void) { return NULL; }
void* MIDITimerTaskDispose(void) { return NULL; }
void* MIDITimerTaskSetNextWakeTime(void) { return NULL; }
