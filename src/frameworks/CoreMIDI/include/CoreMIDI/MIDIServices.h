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

extern const CFStringRef kMIDIPropertyFactoryPatchNameFile        API_AVAILABLE(macos(10.1)); // replaced by kMIDIPropertyNameConfiguration
extern const CFStringRef kMIDIPropertyUserPatchNameFile           API_AVAILABLE(macos(10.1)); // replaced by kMIDIPropertyNameConfiguration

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
typedef SInt32 MIDIUniqueID;

typedef CF_ENUM(SInt32, MIDIObjectType) {
    kMIDIObjectType_Other = -1,
    kMIDIObjectType_Device = 0,
    kMIDIObjectType_Entity = 1,
    kMIDIObjectType_Source = 2,
    kMIDIObjectType_Destination = 3,
    kMIDIObjectType_ExternalDevice = 0x10,
    kMIDIObjectType_ExternalEntity = 0x11,
    kMIDIObjectType_ExternalSource = 0x12,
    kMIDIObjectType_ExternalDestination = 0x13
};

CF_ENUM(OSStatus) {
    kMIDIInvalidClient = -10830,
    kMIDIInvalidPort = -10831,
    kMIDIWrongEndpointType = -10832,
    kMIDINoConnection = -10833,
    kMIDIUnknownEndpoint = -10834,
    kMIDIUnknownProperty = -10835,
    kMIDIWrongPropertyType = -10836,
    kMIDINoCurrentSetup = -10837,
    kMIDIMessageSendErr = -10838,
    kMIDIServerStartErr = -10839,
    kMIDISetupFormatErr = -10840,
    kMIDIWrongThread = -10841,
    kMIDIObjectNotFound = -10842,
    kMIDIIDNotUnique = -10843,
    kMIDINotPermitted = -10844,
    kMIDIUnknownError = -10845
};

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
static inline MIDIPacket * _Nonnull MIDIPacketNext(const MIDIPacket * _Nonnull pkt)
{
    return (MIDIPacket *)(((uintptr_t)(&(pkt)->data[(pkt)->length]) + 3) & ~3);
}
#else
static inline MIDIPacket * _Nonnull MIDIPacketNext(const MIDIPacket * _Nonnull pkt)
{
    return (MIDIPacket *)&(pkt)->data[(pkt)->length];
}
#endif

/* Clients */

typedef CF_ENUM(SInt32, MIDINotificationMessageID) {
    kMIDIMsgSetupChanged = 1,
    kMIDIMsgObjectAdded = 2,
    kMIDIMsgObjectRemoved = 3,
    kMIDIMsgPropertyChanged = 4,
    kMIDIMsgThruConnectionsChanged = 5,
    kMIDIMsgSerialPortOwnerChanged = 6,
    kMIDIMsgIOError = 7,
};

typedef struct MIDINotification
{
    MIDINotificationMessageID messageID;
    UInt32 messageSize;
} MIDINotification;

typedef struct MIDIObjectAddRemoveNotification
{
    MIDINotificationMessageID messageID;
    UInt32 messageSize;
    MIDIObjectRef parent;
    MIDIObjectType parentType;
    MIDIObjectRef child;
    MIDIObjectType childType;
} MIDIObjectAddRemoveNotification;

typedef struct MIDIObjectPropertyChangeNotification
{
    MIDINotificationMessageID messageID;
    UInt32 messageSize;
    MIDIObjectRef object;
    MIDIObjectType objectType;
    CFStringRef propertyName;
} MIDIObjectPropertyChangeNotification;

typedef void (*MIDINotifyProc)(const MIDINotification * _Nonnull message, void * _Nullable refCon);
#if __BLOCKS__
typedef void (^MIDINotifyBlock)(const MIDINotification * _Nonnull message);
#endif

extern OSStatus MIDIClientCreate(CFStringRef name, MIDINotifyProc notifyProc, void *notifyRefCon,
    MIDIClientRef *outClient);
#if __BLOCKS__
extern OSStatus MIDIClientCreateWithBlock(CFStringRef name, MIDIClientRef *outClient,
    MIDINotifyBlock notifyBlock);
#endif
extern OSStatus MIDIClientDispose(MIDIClientRef client);

/* Devices and entities: there are none yet. */

extern ItemCount MIDIGetNumberOfDevices(void);
extern MIDIDeviceRef MIDIGetDevice(ItemCount deviceIndex0);
extern ItemCount MIDIGetNumberOfExternalDevices(void);
extern MIDIDeviceRef MIDIGetExternalDevice(ItemCount deviceIndex0);
extern ItemCount MIDIGetNumberOfSources(void);
extern MIDIEndpointRef MIDIGetSource(ItemCount sourceIndex0);
extern ItemCount MIDIGetNumberOfDestinations(void);
extern MIDIEndpointRef MIDIGetDestination(ItemCount destIndex0);
extern ItemCount MIDIDeviceGetNumberOfEntities(MIDIDeviceRef device);
extern MIDIEntityRef MIDIDeviceGetEntity(MIDIDeviceRef device, ItemCount entityIndex0);
extern MIDIEndpointRef MIDIEntityGetSource(MIDIEntityRef entity, ItemCount sourceIndex0);
extern MIDIEndpointRef MIDIEntityGetDestination(MIDIEntityRef entity, ItemCount destIndex0);
extern OSStatus MIDIEntityGetDevice(MIDIEntityRef inEntity, MIDIDeviceRef *outDevice);
extern OSStatus MIDIEndpointGetEntity(MIDIEndpointRef inEndpoint, MIDIEntityRef *outEntity);
extern ItemCount MIDIEntityGetNumberOfSources(MIDIEntityRef entity);
extern ItemCount MIDIEntityGetNumberOfDestinations(MIDIEntityRef entity);

/* Sending & receiving */

typedef void (*MIDIReadProc)(const MIDIPacketList * _Nonnull pktlist, void * _Nullable readProcRefCon, void * _Nullable srcConnRefCon);
#if __BLOCKS__
typedef void (^MIDIReadBlock)(const MIDIPacketList * _Nonnull pktlist, void * _Nullable srcConnRefCon);
#endif

extern OSStatus MIDIInputPortCreate(MIDIClientRef client, CFStringRef portName, MIDIReadProc readProc, void *refCon, MIDIPortRef *outPort);
#if __BLOCKS__
extern OSStatus MIDIInputPortCreateWithBlock(MIDIClientRef client, CFStringRef portName, MIDIPortRef *outPort, MIDIReadBlock readBlock);
#endif
extern OSStatus MIDIOutputPortCreate(MIDIClientRef client, CFStringRef portName, MIDIPortRef *outPort);
extern OSStatus MIDIPortDispose(MIDIPortRef port);
extern OSStatus MIDIPortConnectSource(MIDIPortRef port, MIDIEndpointRef source, void *connRefCon);
extern OSStatus MIDIPortDisconnectSource(MIDIPortRef port, MIDIEndpointRef source);
extern OSStatus MIDISourceCreate(MIDIClientRef client, CFStringRef name, MIDIEndpointRef *outSrc);
extern OSStatus MIDIDestinationCreate(MIDIClientRef client, CFStringRef name, MIDIReadProc readProc, void *refCon, MIDIEndpointRef *outDest);
#if __BLOCKS__
extern OSStatus MIDIDestinationCreateWithBlock(MIDIClientRef client, CFStringRef name, MIDIEndpointRef *outDest, MIDIReadBlock readBlock);
#endif
extern OSStatus MIDIEndpointDispose(MIDIEndpointRef endpt);
extern OSStatus MIDISend(MIDIPortRef port, MIDIEndpointRef dest, const MIDIPacketList *pktlist);
extern OSStatus MIDIReceived(MIDIEndpointRef src, const MIDIPacketList *pktlist);
extern OSStatus MIDIFlushOutput(MIDIEndpointRef dest);
extern OSStatus MIDIRestart(void);

typedef struct MIDISysexSendRequest MIDISysexSendRequest;
typedef void (*MIDICompletionProc)(MIDISysexSendRequest * _Nonnull request);

/* data and bytesToSend advance while the message is sent; the sender may set complete to abort. */
struct MIDISysexSendRequest
{
    MIDIEndpointRef destination;
    const Byte * _Nonnull data;
    UInt32 bytesToSend;
    Boolean complete;
    Byte reserved[3];
    MIDICompletionProc _Nullable completionProc;
    void * _Nullable completionRefCon;
};

extern OSStatus MIDISendSysex(MIDISysexSendRequest *request);

extern OSStatus MIDIObjectGetIntegerProperty(MIDIObjectRef obj, CFStringRef propertyID, SInt32 *outValue);
extern OSStatus MIDIObjectSetIntegerProperty(MIDIObjectRef obj, CFStringRef propertyID, SInt32 value);
extern OSStatus MIDIObjectGetStringProperty(MIDIObjectRef obj, CFStringRef propertyID, CFStringRef *str);
extern OSStatus MIDIObjectSetStringProperty(MIDIObjectRef obj, CFStringRef propertyID, CFStringRef str);
extern OSStatus MIDIObjectGetDataProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDataRef *outData);
extern OSStatus MIDIObjectSetDataProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDataRef data);
extern OSStatus MIDIObjectGetDictionaryProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDictionaryRef *outDict);
extern OSStatus MIDIObjectSetDictionaryProperty(MIDIObjectRef obj, CFStringRef propertyID, CFDictionaryRef dict);
extern OSStatus MIDIObjectGetProperties(MIDIObjectRef obj, CFPropertyListRef *outProperties, Boolean deep);
extern OSStatus MIDIObjectRemoveProperty(MIDIObjectRef obj, CFStringRef propertyID);
extern OSStatus MIDIObjectFindByUniqueID(MIDIUniqueID inUniqueID, MIDIObjectRef *outObject, MIDIObjectType *outObjectType);

extern MIDIPacket *MIDIPacketListInit(MIDIPacketList *pktlist);
extern MIDIPacket *MIDIPacketListAdd(MIDIPacketList *pktlist, ByteCount listSize,
    MIDIPacket *curPacket, MIDITimeStamp time, ByteCount nData, const Byte *data);

typedef CF_ENUM(SInt32, MIDIProtocolID) {
    kMIDIProtocol_1_0 = 1,
    kMIDIProtocol_2_0 = 2
};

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
