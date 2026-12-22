#ifndef __MIDIServices_h__
#define __MIDIServices_h__

#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Identification */
extern const CFStringRef kMIDIPropertyName                        API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyModel                       API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyManufacturer                API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyUniqueID                    API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyDeviceID                    API_AVAILABLE(macos(10.0));

/* Capabilities */
extern const CFStringRef kMIDIPropertySupportsMMC                 API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertySupportsGeneralMIDI         API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertySupportsShowControl         API_AVAILABLE(macos(10.4));

/* Configuration */
extern const CFStringRef kMIDIPropertyNameConfigurationDictionary API_AVAILABLE(macos(10.15));
extern const CFStringRef kMIDIPropertyMaxSysExSpeed               API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyDriverDeviceEditorApp       API_AVAILABLE(macos(10.3));
extern const CFStringRef kMIDIPropertyNameConfiguration           API_AVAILABLE(macos(10.2)); // @deprecated at macos >= 10.15 && ios >= 13.0

/* Presentation */
extern const CFStringRef kMIDIPropertyImage                       API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyDisplayName                 API_AVAILABLE(macos(10.4));

/* Audio */
extern const CFStringRef kMIDIPropertyPanDisruptsStereo           API_AVAILABLE(macos(10.2));

/* Protocols */
extern const CFStringRef kMIDIPropertyProtocolID                  API_AVAILABLE(macos(11.0));

/* Universal MIDI Packet */
extern const CFStringRef kMIDIPropertyUMPActiveGroupBitmap        API_AVAILABLE(macos(14.0));
extern const CFStringRef kMIDIPropertyUMPCanTransmitGroupless     API_AVAILABLE(macos(14.0));

/* Timing */
extern const CFStringRef kMIDIPropertyTransmitsMTC                API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyReceivesMTC                 API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyTransmitsClock              API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyReceivesClock               API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyAdvanceScheduleTimeMuSec    API_AVAILABLE(macos(10.0));

/* Roles */
extern const CFStringRef kMIDIPropertyIsMixer                     API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyIsSampler                   API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyIsEffectUnit                API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyIsDrumMachine               API_AVAILABLE(macos(10.2));

/* Status */
extern const CFStringRef kMIDIPropertyOffline                     API_AVAILABLE(macos(10.1));
extern const CFStringRef kMIDIPropertyPrivate                     API_AVAILABLE(macos(10.2));

/* Drivers */
extern const CFStringRef kMIDIPropertyDriverOwner                 API_AVAILABLE(macos(10.1));
extern const CFStringRef kMIDIPropertyDriverVersion               API_AVAILABLE(macos(10.2));

/* Connections */
extern const CFStringRef kMIDIPropertyCanRoute                    API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyIsBroadcast                 API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyConnectionUniqueID          API_AVAILABLE(macos(10.1));
extern const CFStringRef kMIDIPropertyIsEmbeddedEntity            API_AVAILABLE(macos(10.1));
extern const CFStringRef kMIDIPropertySingleRealtimeEntity        API_AVAILABLE(macos(10.2));

/* Channels */
extern const CFStringRef kMIDIPropertyReceiveChannels             API_AVAILABLE(macos(10.0));
extern const CFStringRef kMIDIPropertyTransmitChannels            API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyMaxReceiveChannels          API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyMaxTransmitChannels         API_AVAILABLE(macos(10.2));

/* Banks */
extern const CFStringRef kMIDIPropertyReceivesBankSelectLSB       API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyReceivesBankSelectMSB       API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyTransmitsBankSelectLSB      API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyTransmitsBankSelectMSB      API_AVAILABLE(macos(10.2));

/* Notes */
extern const CFStringRef kMIDIPropertyReceivesNotes               API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyTransmitsNotes              API_AVAILABLE(macos(10.2));

/* Program Changes */
extern const CFStringRef kMIDIPropertyReceivesProgramChanges      API_AVAILABLE(macos(10.2));
extern const CFStringRef kMIDIPropertyTransmitsProgramChanges     API_AVAILABLE(macos(10.2));

/* MIDI 2.0 event lists (macOS 11.0). Layout as documented by Apple's CoreMIDI reference. */

typedef uint32_t MIDIObjectRef;
typedef MIDIObjectRef MIDIClientRef;
typedef MIDIObjectRef MIDIPortRef;
typedef MIDIObjectRef MIDIEndpointRef;
typedef MIDIObjectRef MIDIDeviceRef;
typedef MIDIObjectRef MIDIEntityRef;
typedef uint64_t MIDITimeStamp;

/* MIDI 1.0 packet lists. */

#pragma pack(push, 4)
struct MIDIPacket
{
    MIDITimeStamp timeStamp;
    UInt16 length;
    Byte data[256];
};
typedef struct MIDIPacket MIDIPacket;

struct MIDIPacketList
{
    UInt32 numPackets;
    MIDIPacket packet[1];
};
typedef struct MIDIPacketList MIDIPacketList;
#pragma pack(pop)

#if defined(__arm__) || defined(__aarch64__)
#define MIDIPacketNext(pkt) ((MIDIPacket *)(((uintptr_t)(&(pkt)->data[(pkt)->length]) + 3) & ~3))
#else
#define MIDIPacketNext(pkt) ((MIDIPacket *)&(pkt)->data[(pkt)->length])
#endif

/* Clients */

typedef SInt32 MIDINotificationMessageID;

typedef struct MIDINotification
{
    MIDINotificationMessageID messageID;
    UInt32 messageSize;
} MIDINotification;

typedef void (*MIDINotifyProc)(const MIDINotification *message, void *refCon);
#if __BLOCKS__
typedef void (^MIDINotifyBlock)(const MIDINotification *message);
#endif

extern OSStatus MIDIClientCreate(CFStringRef name, MIDINotifyProc notifyProc, void *notifyRefCon,
    MIDIClientRef *outClient);
#if __BLOCKS__
extern OSStatus MIDIClientCreateWithBlock(CFStringRef name, MIDIClientRef *outClient,
    MIDINotifyBlock notifyBlock);
#endif
extern OSStatus MIDIClientDispose(MIDIClientRef client);

/* Devices, entities and endpoints: there are none yet. */

extern ItemCount MIDIGetNumberOfDevices(void);
extern MIDIDeviceRef MIDIGetDevice(ItemCount deviceIndex0);
extern ItemCount MIDIGetNumberOfExternalDevices(void);
extern MIDIDeviceRef MIDIGetExternalDevice(ItemCount deviceIndex0);
extern ItemCount MIDIGetNumberOfSources(void);
extern MIDIEndpointRef MIDIGetSource(ItemCount sourceIndex0);
extern ItemCount MIDIGetNumberOfDestinations(void);
extern MIDIEndpointRef MIDIGetDestination(ItemCount destIndex0);
extern ItemCount MIDIEntityGetNumberOfSources(MIDIEntityRef entity);
extern ItemCount MIDIEntityGetNumberOfDestinations(MIDIEntityRef entity);

/* Sending: there is nowhere to send to yet. */

extern OSStatus MIDIOutputPortCreate(MIDIClientRef client, CFStringRef portName, MIDIPortRef *outPort);
extern OSStatus MIDISend(MIDIPortRef port, MIDIEndpointRef dest, const MIDIPacketList *pktlist);

extern MIDIPacket *MIDIPacketListInit(MIDIPacketList *pktlist);
extern MIDIPacket *MIDIPacketListAdd(MIDIPacketList *pktlist, ByteCount listSize,
    MIDIPacket *curPacket, MIDITimeStamp time, ByteCount nData, const Byte *data);

typedef enum MIDIProtocolID {
    kMIDIProtocol_1_0 = 1,
    kMIDIProtocol_2_0 = 2
} MIDIProtocolID;

#pragma pack(push, 4)
typedef struct MIDIEventPacket {
    MIDITimeStamp timeStamp;
    uint32_t wordCount;
    uint32_t words[64];
} MIDIEventPacket;

typedef struct MIDIEventList {
    MIDIProtocolID protocol;
    uint32_t numPackets;
    MIDIEventPacket packet[1];
} MIDIEventList;
#pragma pack(pop)

#if __BLOCKS__
typedef void (^MIDIReceiveBlock)(const MIDIEventList *evtlist, void *srcConnRefCon);
#endif

/* The packet after pkt in an event list. */
static inline MIDIEventPacket *MIDIEventPacketNext(const MIDIEventPacket *pkt)
{
    return (MIDIEventPacket *)&pkt->words[pkt->wordCount];
}

extern MIDIEventPacket *MIDIEventListInit(MIDIEventList *evtlist, MIDIProtocolID protocol)
    API_AVAILABLE(macos(11.0));
extern MIDIEventPacket *MIDIEventListAdd(MIDIEventList *evtlist, unsigned long listSize,
    MIDIEventPacket *curPacket, MIDITimeStamp time, unsigned long wordCount, const uint32_t *words)
    API_AVAILABLE(macos(11.0));
extern int32_t MIDISendEventList(MIDIPortRef port, MIDIEndpointRef dest, const MIDIEventList *evtlist)
    API_AVAILABLE(macos(11.0));
extern int32_t MIDIReceivedEventList(MIDIEndpointRef src, const MIDIEventList *evtlist)
    API_AVAILABLE(macos(11.0));
#if __BLOCKS__
extern int32_t MIDIInputPortCreateWithProtocol(MIDIClientRef client, CFStringRef portName,
    MIDIProtocolID protocol, MIDIPortRef *outPort, MIDIReceiveBlock receiveBlock)
    API_AVAILABLE(macos(11.0));
extern int32_t MIDIDestinationCreateWithProtocol(MIDIClientRef client, CFStringRef name,
    MIDIProtocolID protocol, MIDIEndpointRef *outDest, MIDIReceiveBlock readBlock)
    API_AVAILABLE(macos(11.0));
#endif
extern int32_t MIDISourceCreateWithProtocol(MIDIClientRef client, CFStringRef name,
    MIDIProtocolID protocol, MIDIEndpointRef *outSrc)
    API_AVAILABLE(macos(11.0));

#ifdef __cplusplus
}
#endif

#endif // __MIDIServices_h__
