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

#import <CoreMIDI/CoreMIDI.h>
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <Block.h>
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
    MIDINotifyBlock notifyBlock;

    MIDIReadProc readProc;
    void *readRefCon;
    MIDIReadBlock readBlock;
    MIDIReceiveBlock receiveBlock;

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
    if (obj->notifyBlock)
        Block_release(obj->notifyBlock);
    if (obj->readBlock)
        Block_release(obj->readBlock);
    if (obj->receiveBlock)
        Block_release(obj->receiveBlock);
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
        MIDINotifyBlock block = NULL;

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
            block = client->notifyBlock ? Block_copy(client->notifyBlock) : NULL;
        }
        pthread_mutex_unlock(&gMIDILock);

        if (!client)
            break;
        if (proc)
            proc(&notice->header, refCon);
        if (block) {
            block(&notice->header);
            Block_release(block);
        }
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
    MIDIReadBlock readBlock;
    MIDIReceiveBlock receiveBlock;
    void *connRefCon;
} DeliveryTarget;

static void releaseTargets(DeliveryTarget *targets, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (targets[i].readBlock)
            Block_release(targets[i].readBlock);
        if (targets[i].receiveBlock)
            Block_release(targets[i].receiveBlock);
    }
    free(targets);
}

static void deliverPacketListToTargets(DeliveryTarget *targets, size_t count, const MIDIPacketList *pktlist)
{
    if (!targets || count == 0 || !pktlist)
        return;

    uint8_t evtBuf[4096];
    MIDIEventList *evtList = NULL;

    for (size_t i = 0; i < count; i++) {
        if (targets[i].readProc) {
            targets[i].readProc(pktlist, targets[i].readRefCon, targets[i].connRefCon);
        } else if (targets[i].readBlock) {
            targets[i].readBlock(pktlist, targets[i].connRefCon);
        } else if (targets[i].receiveBlock) {
            if (!evtList) {
                evtList = (MIDIEventList *)evtBuf;
                packetListToEventList(pktlist, evtList, sizeof(evtBuf));
            }
            if (evtList->numPackets > 0)
                targets[i].receiveBlock(evtList, targets[i].connRefCon);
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
        if (targets[i].receiveBlock) {
            targets[i].receiveBlock(evtlist, targets[i].connRefCon);
        } else if (targets[i].readProc || targets[i].readBlock) {
            if (!pktList) {
                pktList = (MIDIPacketList *)pktBuf;
                eventListToPacketList(evtlist, pktList, sizeof(pktBuf));
            }
            if (pktList->numPackets > 0) {
                if (targets[i].readProc)
                    targets[i].readProc(pktList, targets[i].readRefCon, targets[i].connRefCon);
                else if (targets[i].readBlock)
                    targets[i].readBlock(pktList, targets[i].connRefCon);
            }
        }
    }
}

static DeliveryTarget *snapshotDestinationTargetLocked(MIDIEndpointRef dest, size_t *outCount)
{
    *outCount = 0;
    DarlingMIDIObject *obj = findObjectLocked(dest);
    if (!obj || obj->kind != DARLING_MIDI_DESTINATION)
        return NULL;
    if (!obj->readProc && !obj->readBlock && !obj->receiveBlock)
        return NULL;
    DeliveryTarget *t = (DeliveryTarget *)calloc(1, sizeof(DeliveryTarget));
    if (!t)
        return NULL;
    t->readProc = obj->readProc;
    t->readRefCon = obj->readRefCon;
    t->readBlock = obj->readBlock ? Block_copy(obj->readBlock) : NULL;
    t->receiveBlock = obj->receiveBlock ? Block_copy(obj->receiveBlock) : NULL;
    t->connRefCon = NULL;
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
                arr[idx].readProc = o->readProc;
                arr[idx].readRefCon = o->readRefCon;
                arr[idx].readBlock = o->readBlock ? Block_copy(o->readBlock) : NULL;
                arr[idx].receiveBlock = o->receiveBlock ? Block_copy(o->receiveBlock) : NULL;
                arr[idx].connRefCon = c->connRefCon;
                idx++;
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
ItemCount MIDIEntityGetNumberOfDestinations(MIDIEntityRef entity) { (void)entity; return 0; }
ItemCount MIDIEntityGetNumberOfSources(MIDIEntityRef entity) { (void)entity; return 0; }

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
 * MIDIReceived copy the list and return. Who receives is decided at delivery, so a port
 * or endpoint disposed in between is not called.
 */
typedef struct DarlingMIDIDelivery {
    MIDIEndpointRef endpoint;
    Boolean toDestination;
    Boolean isEventList;
    _Alignas(8) char list[1];
} DarlingMIDIDelivery;

static void deliverQueued(void *info)
{
    DarlingMIDIDelivery *delivery = (DarlingMIDIDelivery *)info;
    size_t count = 0;
    DeliveryTarget *targets;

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

static dispatch_queue_t gDeliveryQueue;

static void createDeliveryQueue(void *unused)
{
    (void)unused;
    gDeliveryQueue = dispatch_queue_create("com.apple.coremidi.delivery", NULL);
    dispatch_set_target_queue(gDeliveryQueue, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_HIGH, 0));
}

static OSStatus queueDelivery(MIDIEndpointRef endpoint, Boolean toDestination, Boolean isEventList,
    const void *list, size_t bytes)
{
    static dispatch_once_t once;
    DarlingMIDIDelivery *delivery;

    pthread_mutex_lock(&gMIDILock);
    DarlingMIDIObject *obj = findObjectLocked(endpoint);
    Boolean known = obj && obj->kind == (toDestination ? DARLING_MIDI_DESTINATION : DARLING_MIDI_SOURCE);
    pthread_mutex_unlock(&gMIDILock);
    if (!known)
        return kMIDIUnknownEndpoint;

    delivery = (DarlingMIDIDelivery *)malloc(offsetof(DarlingMIDIDelivery, list) + bytes);
    if (!delivery)
        return kMIDIMessageSendErr;
    delivery->endpoint = endpoint;
    delivery->toDestination = toDestination;
    delivery->isEventList = isEventList;
    memcpy(delivery->list, list, bytes);
    dispatch_once_f(&once, NULL, createDeliveryQueue);
    dispatch_async_f(gDeliveryQueue, delivery, deliverQueued);
    return 0;
}

static size_t packetListBytes(const MIDIPacketList *pktlist)
{
    const MIDIPacket *pkt = &pktlist->packet[0];

    for (UInt32 i = 1; i < pktlist->numPackets; i++)
        pkt = MIDIPacketNext(pkt);
    if (pktlist->numPackets == 0)
        return offsetof(MIDIPacketList, packet);
    return (size_t)((const char *)&pkt->data[pkt->length] - (const char *)pktlist);
}

static size_t eventListBytes(const MIDIEventList *evtlist)
{
    const MIDIEventPacket *pkt = &evtlist->packet[0];

    for (UInt32 i = 1; i < evtlist->numPackets; i++)
        pkt = MIDIEventPacketNext(pkt);
    if (evtlist->numPackets == 0)
        return offsetof(MIDIEventList, packet);
    return (size_t)((const char *)&pkt->words[pkt->wordCount] - (const char *)evtlist);
}

OSStatus MIDISend(MIDIPortRef port, MIDIEndpointRef dest, const MIDIPacketList *pktlist)
{
    (void)port;
    if (!pktlist)
        return -50;
    return queueDelivery(dest, true, false, pktlist, packetListBytes(pktlist));
}

OSStatus MIDIReceived(MIDIEndpointRef src, const MIDIPacketList *pktlist)
{
    if (!pktlist)
        return -50;
    return queueDelivery(src, false, false, pktlist, packetListBytes(pktlist));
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
    return queueDelivery(dest, true, true, evtlist, eventListBytes(evtlist));
}

int32_t MIDIReceivedEventList(MIDIEndpointRef src, const MIDIEventList *evtlist)
{
    if (!evtlist)
        return -50;
    return queueDelivery(src, false, true, evtlist, eventListBytes(evtlist));
}

/* ==================== Remaining Legacy / Driver Stubs ==================== */

void* MIDIConfigCheckVirginState(void) { return NULL; }
void* MIDIConfigDelete(void) { return NULL; }
void* MIDIConfigDuplicate(void) { return NULL; }
void* MIDIConfigExists(void) { return NULL; }
void* MIDIConfigGetCurrent(void) { return NULL; }
void* MIDIConfigGetList(void) { return NULL; }
void* MIDIConfigInstall(void) { return NULL; }
void* MIDIConfigNew(void) { return NULL; }
void* MIDIConfigRename(void) { return NULL; }
void* MIDIDeviceAddEntity(void) { return NULL; }
void* MIDIDeviceCreate(void) { return NULL; }
void* MIDIDeviceDBGetManufModelProperties(void) { return NULL; }
void* MIDIDeviceDBGetManufacturers(void) { return NULL; }
void* MIDIDeviceDBGetModels(void) { return NULL; }
void* MIDIDeviceDispose(void) { return NULL; }
void* MIDIDeviceGetEntity(void) { return NULL; }
void* MIDIDeviceGetNumberOfEntities(void) { return NULL; }
void* MIDIDeviceListAddDevice(void) { return NULL; }
void* MIDIDeviceListDispose(void) { return NULL; }
void* MIDIDeviceListGetDevice(void) { return NULL; }
void* MIDIDeviceListGetNumberOfDevices(void) { return NULL; }
void* MIDIDeviceRemoveEntity(void) { return NULL; }
void* MIDIDriverEnableMonitoring(void) { return NULL; }
void* MIDIEndpointGetEntity(void) { return NULL; }
void* MIDIEndpointGetRefCons(void) { return NULL; }
void* MIDIEndpointSetRefCons(void) { return NULL; }
void* MIDIEntityAddOrRemoveEndpoints(void) { return NULL; }
void* MIDIEntityGetDestination(void) { return NULL; }
void* MIDIEntityGetDevice(void) { return NULL; }
void* MIDIEntityGetSource(void) { return NULL; }
void* MIDIExternalDeviceCreate(void) { return NULL; }
void* MIDIFlushOutput(void) { return NULL; }
void* MIDIGet32BitOnlyDrivers(void) { return NULL; }
void* MIDIGetDriverDeviceList(void) { return NULL; }
void* MIDIGetDriverIORunLoop(void) { return NULL; }
void* MIDIGetSerialPortDrivers(void) { return NULL; }
void* MIDIGetSerialPortOwner(void) { return NULL; }
void* MIDIRestart(void) { return NULL; }
void* MIDISendSysex(void) { return NULL; }
void* MIDIServerIs32Bit(void) { return NULL; }
void* MIDIServerRun(void) { return NULL; }
void* MIDISetNotificationRunLoop(void) { return NULL; }
void* MIDISetSerialPortOwner(void) { return NULL; }
void* MIDISetupAddDevice(void) { return NULL; }
void* MIDISetupAddExternalDevice(void) { return NULL; }
void* MIDISetupCreate(void) { return NULL; }
void* MIDISetupDispose(void) { return NULL; }
void* MIDISetupFromData(void) { return NULL; }
void* MIDISetupGetCurrent(void) { return NULL; }
void* MIDISetupInstall(void) { return NULL; }
void* MIDISetupRemoveDevice(void) { return NULL; }
void* MIDISetupRemoveExternalDevice(void) { return NULL; }
void* MIDISetupToData(void) { return NULL; }
void* MIDIThruConnectionCreate(void) { return NULL; }
void* MIDIThruConnectionDispose(void) { return NULL; }
void* MIDIThruConnectionFind(void) { return NULL; }
void* MIDIThruConnectionGetParams(void) { return NULL; }
void* MIDIThruConnectionParamsInitialize(void) { return NULL; }
void* MIDIThruConnectionSetParams(void) { return NULL; }
void* MIDITimerTaskCreate(void) { return NULL; }
void* MIDITimerTaskDispose(void) { return NULL; }
void* MIDITimerTaskSetNextWakeTime(void) { return NULL; }
