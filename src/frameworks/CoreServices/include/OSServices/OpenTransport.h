/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// Open Transport: the networking API of Carbon programs, as documented in the
// Open Transport Reference. It is 32-bit only (i386, ppc) and is implemented
// by OSServices on top of BSD sockets.

#ifndef _OSSERVICES_OPENTRANSPORT_H
#define _OSSERVICES_OPENTRANSPORT_H

#include <CoreServices/MacTypes.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__LP64__)

/* the structures use the 68K (2-byte) alignment of the Mac OS X headers */
#pragma options align=mac68k

/* ---- Basic types ---- */

typedef unsigned int OTByteCount;
typedef unsigned int OTItemCount;
typedef UInt8 OTUInt8Param;
typedef int OTInt32;
typedef unsigned int OTUInt32;
typedef SInt32 OTResult;
typedef SInt32 OTSequence;
typedef SInt32 OTNameID;
typedef SInt32 OTReason;
typedef UInt32 OTQLen;
typedef UInt32 OTFlags;
typedef UInt32 OTOpenFlags;
typedef UInt32 OTTimeout;
typedef UInt32 OTEventCode;
typedef UInt32 OTPortRef;
typedef UInt16 OTAddressType;
typedef UInt32 OTXTILevel;
typedef UInt32 OTXTIName;
typedef SInt32 OTCommand;
typedef UnsignedWide OTTimeStamp;

typedef void* OTClient;
typedef void* ProviderRef;
typedef void* EndpointRef;
typedef void* MapperRef;
typedef struct OTConfiguration* OTConfigurationRef;
struct OpaqueOTClientContextPtr;
typedef struct OpaqueOTClientContextPtr* OTClientContextPtr;
typedef UInt32 OTInitializationFlags;
typedef SInt32 OTDataSize;
typedef UInt32 OTServiceType;
typedef UInt16 OTDeviceType;
typedef UInt8 OTBusType;
typedef UInt16 OTSlotNumber;
typedef UInt8* OTClientName;
typedef UInt32 OTStructType;
typedef long OTDeferredTaskRef;
typedef long OTTimerTask;
typedef UInt8 OTLock;

#define kOTInvalidProviderRef ((ProviderRef)0)
#define kOTInvalidEndpointRef ((EndpointRef)0)
#define kOTInvalidMapperRef ((MapperRef)0)
#define kOTInvalidConfigurationPtr ((OTConfigurationRef)-1L)
#define kOTNoMemoryConfigurationPtr ((OTConfigurationRef)0)
/* the reference library gives -3 for both default paths: the function called tells them apart */
#define kDefaultInternetServicesPath ((OTConfigurationRef)-3L)
#define kDefaultAppleTalkServicesPath ((OTConfigurationRef)-3L)

/* ---- Initialisation ---- */

enum {
	kInitOTForApplicationMask = 1,
	kInitOTForExtensionMask = 2
};

extern OSStatus InitOpenTransportInContext(OTInitializationFlags flags, OTClientContextPtr* outContext);
extern void CloseOpenTransportInContext(OTClientContextPtr cookie);

#define InitOpenTransport() InitOpenTransportInContext(kInitOTForApplicationMask, NULL)
#define CloseOpenTransport() CloseOpenTransportInContext(NULL)

/* ---- Errors (see also CarbonCore/MacErrors.h, which has the values) ---- */

/* XTI event codes returned by OTLook and delivered to notifiers */
enum {
	T_LISTEN = 0x0001,
	T_CONNECT = 0x0002,
	T_DATA = 0x0004,
	T_EXDATA = 0x0008,
	T_DISCONNECT = 0x0010,
	T_ERROR = 0x0020,
	T_UDERR = 0x0040,
	T_ORDREL = 0x0080,
	T_GODATA = 0x0100,
	T_GOEXDATA = 0x0200,
	T_REQUEST = 0x0400,
	T_REPLY = 0x0800,
	T_PASSCON = 0x1000,
	T_RESET = 0x2000,
	kPRIVATEEVENT = 0x10000000,
	kCOMPLETEEVENT = 0x20000000,
	kSTREAMEVENT = 0x21000000,
	kSIGNALEVENT = 0x22000000,
	kPROTOCOLEVENT = 0x23000000,
	T_BINDCOMPLETE = 0x20000001,
	T_UNBINDCOMPLETE = 0x20000002,
	T_ACCEPTCOMPLETE = 0x20000003,
	T_REPLYCOMPLETE = 0x20000004,
	T_DISCONNECTCOMPLETE = 0x20000005,
	T_OPTMGMTCOMPLETE = 0x20000006,
	T_OPENCOMPLETE = 0x20000007,
	T_GETPROTADDRCOMPLETE = 0x20000008,
	T_RESOLVEADDRCOMPLETE = 0x20000009,
	T_GETINFOCOMPLETE = 0x2000000A,
	T_SYNCCOMPLETE = 0x2000000B,
	T_MEMORYRELEASED = 0x2000000C,
	T_REGNAMECOMPLETE = 0x2000000D,
	T_DELNAMECOMPLETE = 0x2000000E,
	T_LKUPNAMECOMPLETE = 0x2000000F,
	T_LKUPNAMERESULT = 0x20000010,
	kOTSyncIdleEvent = 0x20000011,
	kOTProviderIsDisconnected = 0x23000001,
	kOTProviderIsReconnected = 0x23000002,
	kOTProviderWillClose = 0x24000001,
	kOTProviderIsClosed = 0x24000002,
	kOTPortDisabled = 0x25000001,
	kOTPortEnabled = 0x25000002,
	kOTPortOffline = 0x25000003,
	kOTPortOnline = 0x25000004,
	kOTClosePortRequest = 0x25000005,
	kOTYieldPortRequest = 0x25000005,
	kOTNewPortRegistered = 0x25000006,
	kOTPortNetworkChange = 0x25000007,
	kOTConfigurationChanged = 0x26000001,
	kOTSystemSleep = 0x26000002,
	kOTSystemShutdown = 0x26000003,
	kOTSystemAwaken = 0x26000004,
	kOTSystemIdle = 0x26000005,
	kOTSystemSleepPrep = 0x26000006,
	kOTSystemShutdownPrep = 0x26000007,
	kOTSystemAwakenPrep = 0x26000008,
	kOTStackIsLoading = 0x27000001,
	kOTStackWasLoaded = 0x27000002,
	kOTStackIsUnloading = 0x27000003
};

/* XTI endpoint states, as returned by OTGetEndpointState */
enum {
	T_UNINIT = 0,
	T_UNBND = 1,
	T_IDLE = 2,
	T_OUTCON = 3,
	T_INCON = 4,
	T_DATAXFER = 5,
	T_OUTREL = 6,
	T_INREL = 7
};

/* flags for send and receive */
enum {
	T_MORE = 0x0001,
	T_EXPEDITED = 0x0002,
	T_ACKNOWLEDGED = 0x0004,
	T_PARTIALDATA = 0x0008,
	T_NORECEIPT = 0x0010,
	T_TIMEDOUT = 0x0020
};

/* option management flags and status values */
enum {
	T_NEGOTIATE = 0x0004,
	T_CHECK = 0x0008,
	T_DEFAULT = 0x0010,
	T_SUCCESS = 0x0020,
	T_FAILURE = 0x0040,
	T_CURRENT = 0x0080,
	T_PARTSUCCESS = 0x0100,
	T_READONLY = 0x0200,
	T_NOTSUPPORT = 0x0400
};

/* endpoint service types and info flags */
enum {
	T_COTS = 1,
	T_COTS_ORD = 2,
	T_CLTS = 3,
	T_TRANS = 5,
	T_TRANS_ORD = 6,
	T_TRANS_CLTS = 7
};

enum {
	T_SENDZERO = 0x0001,
	T_XPG4_1 = 0x0002,
	T_CAN_SUPPORT_MDATA = 0x10000000,
	T_CAN_RESOLVE_ADDR = 0x40000000,
	T_CAN_SUPPLY_MIB = 0x20000000
};

enum {
	T_INFINITE = -1,
	T_INVALID = -2,
	T_UNSPEC = -3,
	T_ALLOPT = 0,
	T_UNUSED = (int) 0xFFFFFFFF,
	T_ABSREQ = 0x8000,
	T_ADDR = 0x01,
	T_OPT = 0x02,
	T_UDATA = 0x04,
	T_ALL = 0xFFFF
};

/* the open flags are not supported: pass 0 and use OTSetBlocking, OTSetSynchronous, ... */
enum {
	kO_ASYNC = 0x01,
	kO_NDELAY = 0x04,
	kO_NONBLOCK = 0x04
};

/* ---- Structures ---- */

typedef struct TNetbuf {
	OTByteCount maxlen;
	OTByteCount len;
	UInt8* buf;
} TNetbuf;

typedef struct TEndpointInfo {
	OTDataSize addr;
	OTDataSize options;
	OTDataSize tsdu;
	OTDataSize etsdu;
	OTDataSize connect;
	OTDataSize discon;
	OTServiceType servtype;
	UInt32 flags;
} TEndpointInfo;

typedef struct TBind {
	TNetbuf addr;
	OTQLen qlen;
} TBind;

typedef struct TCall {
	TNetbuf addr;
	TNetbuf opt;
	TNetbuf udata;
	OTSequence sequence;
} TCall;

typedef struct TDiscon {
	TNetbuf udata;
	OTReason reason;
	OTSequence sequence;
} TDiscon;

typedef struct TUnitData {
	TNetbuf addr;
	TNetbuf opt;
	TNetbuf udata;
} TUnitData;

typedef struct TUDErr {
	TNetbuf addr;
	TNetbuf opt;
	SInt32 error;
} TUDErr;

typedef struct TOptMgmt {
	TNetbuf opt;
	OTFlags flags;
} TOptMgmt;

typedef struct TRequest {
	TNetbuf data;
	TNetbuf opt;
	OTSequence sequence;
} TRequest;

typedef struct TReply {
	TNetbuf data;
	TNetbuf opt;
	OTSequence sequence;
} TReply;

typedef struct TUnitRequest {
	TNetbuf addr;
	TNetbuf opt;
	TNetbuf udata;
	OTSequence sequence;
} TUnitRequest;

typedef struct TUnitReply {
	TNetbuf opt;
	TNetbuf udata;
	OTSequence sequence;
} TUnitReply;

enum {
	T_BIND = 1,
	T_OPTMGMT = 2,
	T_CALL = 3,
	T_DIS = 4,
	T_UNITDATA = 5,
	T_UDERROR = 6,
	T_INFO = 7,
	T_REPLYDATA = 8,
	T_REQUESTDATA = 9,
	T_UNITREQUEST = 10,
	T_UNITREPLY = 11,
};

typedef struct OTAddress {
	OTAddressType fAddressType;
	UInt8 fAddress[1];
} OTAddress;

typedef struct TOptionHeader {
	OTByteCount len;
	OTXTILevel level;
	OTXTIName name;
	UInt32 status;
} TOptionHeader;

typedef struct TOption {
	OTByteCount len;
	OTXTILevel level;
	OTXTIName name;
	UInt32 status;
	UInt32 value[1];
} TOption;

#define kOTOptionHeaderSize (sizeof(TOptionHeader))

/* well-known option levels and names that apply to every provider */
enum {
	XTI_GENERIC = 0xFFFF,
	XTI_DEBUG = 0x0001,
	XTI_LINGER = 0x0080,
	XTI_RCVBUF = 0x1002,
	XTI_RCVLOWAT = 0x1004,
	XTI_SNDBUF = 0x1001,
	XTI_SNDLOWAT = 0x1003,
	XTI_PROTOTYPE = 0x1005,
	OPT_CHECKSUM = 0x0600,
	OPT_RETRYCNT = 0x0601,
	OPT_INTERVAL = 0x0602,
	OPT_ENABLEEOM = 0x0603,
	OPT_SELFSEND = 0x0604,
	OPT_SERVERSTATUS = 0x0605,
	OPT_ALERTENABLE = 0x0606,
	OPT_KEEPALIVE = 0x0008
};

/* values of on/off options (X/Open XTI) */
enum {
	T_NO = 0,
	T_YES = 1,
	T_GARBAGE = 2
};

typedef struct t_linger {
	SInt32 l_onoff;
	SInt32 l_linger;
} t_linger;

typedef struct t_kpalive {
	SInt32 kp_onoff;
	SInt32 kp_timeout;
} t_kpalive;


/* ---- Notifiers ---- */

typedef void (*OTNotifyProcPtr)(void* contextPtr, OTEventCode code, OTResult result, void* cookie);
typedef OTNotifyProcPtr OTNotifyUPP;

extern OTNotifyUPP NewOTNotifyUPP(OTNotifyProcPtr userRoutine);
extern void DisposeOTNotifyUPP(OTNotifyUPP userUPP);
extern void InvokeOTNotifyUPP(void* contextPtr, OTEventCode code, OTResult result, void* cookie, OTNotifyUPP userUPP);

typedef void (*OTProcessProcPtr)(void* arg);
typedef OTProcessProcPtr OTProcessUPP;

extern OTProcessUPP NewOTProcessUPP(OTProcessProcPtr userRoutine);
extern void DisposeOTProcessUPP(OTProcessUPP userUPP);
extern void InvokeOTProcessUPP(void* arg, OTProcessUPP userUPP);

/* ---- Providers ---- */

extern OTConfigurationRef OTCreateConfiguration(const char* path);
extern OTConfigurationRef OTCloneConfiguration(OTConfigurationRef config);
extern void OTDestroyConfiguration(OTConfigurationRef config);

extern OSStatus OTCloseProvider(ProviderRef ref);

extern OSStatus OTSetAsynchronous(ProviderRef ref);
extern OSStatus OTSetSynchronous(ProviderRef ref);
extern Boolean OTIsSynchronous(ProviderRef ref);
extern OSStatus OTSetBlocking(ProviderRef ref);
extern OSStatus OTSetNonBlocking(ProviderRef ref);
extern Boolean OTIsBlocking(ProviderRef ref);

#define OTIsNonBlocking(ref) (!OTIsBlocking(ref))
#define OTIsAsynchronous(ref) (!OTIsSynchronous(ref))
extern OSStatus OTUseSyncIdleEvents(ProviderRef ref, Boolean onOff);
extern OSStatus OTCancelSynchronousCalls(ProviderRef ref, OSStatus err);

extern OSStatus OTInstallNotifier(ProviderRef ref, OTNotifyUPP proc, void* contextPtr);
extern void OTRemoveNotifier(ProviderRef ref);
extern void OTLeaveNotifier(ProviderRef ref);
extern Boolean OTEnterNotifier(ProviderRef ref);
extern OSStatus OTAckSends(ProviderRef ref);
extern OSStatus OTDontAckSends(ProviderRef ref);
extern Boolean OTIsAckingSends(ProviderRef ref);
extern SInt32 OTIoctl(ProviderRef ref, UInt32 cmd, void* data);

/* ---- Endpoints ---- */

extern EndpointRef OTOpenEndpointInContext(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenEndpointInContext(OTConfigurationRef config, OTOpenFlags oflag, TEndpointInfo* info, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenEndpoint(config, oflag, info, err) OTOpenEndpointInContext(config, oflag, info, err, NULL)
#define OTAsyncOpenEndpoint(config, oflag, info, upp, contextPtr) OTAsyncOpenEndpointInContext(config, oflag, info, upp, contextPtr, NULL)

extern OSStatus OTGetEndpointInfo(EndpointRef ref, TEndpointInfo* info);
extern OTResult OTGetEndpointState(EndpointRef ref);
extern OTResult OTLook(EndpointRef ref);
extern OTResult OTCountDataBytes(EndpointRef ref, OTByteCount* countPtr);
extern OSStatus OTGetProtAddress(EndpointRef ref, TBind* boundAddr, TBind* peerAddr);
extern OSStatus OTResolveAddress(EndpointRef ref, TBind* reqAddr, TBind* retAddr, OTTimeout timeout);

extern OSStatus OTBind(EndpointRef ref, TBind* reqAddr, TBind* retAddr);
extern OSStatus OTUnbind(EndpointRef ref);

extern OSStatus OTConnect(EndpointRef ref, TCall* sndCall, TCall* rcvCall);
extern OSStatus OTRcvConnect(EndpointRef ref, TCall* call);
extern OSStatus OTListen(EndpointRef ref, TCall* call);
extern OSStatus OTAccept(EndpointRef listener, EndpointRef worker, TCall* call);
extern OSStatus OTSndDisconnect(EndpointRef ref, TCall* call);
extern OSStatus OTSndOrderlyDisconnect(EndpointRef ref);
extern OSStatus OTRcvDisconnect(EndpointRef ref, TDiscon* discon);
extern OSStatus OTRcvOrderlyDisconnect(EndpointRef ref);

extern OTResult OTSnd(EndpointRef ref, void* buf, OTByteCount nbytes, OTFlags flags);
extern OTResult OTRcv(EndpointRef ref, void* buf, OTByteCount nbytes, OTFlags* flags);
extern OSStatus OTSndUData(EndpointRef ref, TUnitData* udata);
extern OSStatus OTRcvUData(EndpointRef ref, TUnitData* udata, OTFlags* flags);
extern OSStatus OTRcvUDErr(EndpointRef ref, TUDErr* uderr);

extern OSStatus OTOptionManagement(EndpointRef ref, TOptMgmt* req, TOptMgmt* ret);

extern OSStatus OTNextOption(UInt8* buffer, UInt32 buflen, TOption** prevOptPtr);
extern TOption* OTFindOption(UInt8* buffer, UInt32 buflen, OTXTILevel level, OTXTIName name);

/* ---- Mappers (name registration and lookup) ---- */

typedef struct TRegisterRequest {
	TNetbuf name;
	TNetbuf addr;
	OTFlags flags;
} TRegisterRequest;

typedef struct TRegisterReply {
	TNetbuf addr;
	OTNameID nameid;
} TRegisterReply;

typedef struct TLookupRequest {
	TNetbuf name;
	TNetbuf addr;
	UInt32 maxcnt;
	OTTimeout timeout;
	OTFlags flags;
} TLookupRequest;

typedef struct TLookupReply {
	TNetbuf names;
	UInt32 rspcount;
} TLookupReply;

typedef struct TLookupBuffer {
	UInt16 fAddressLength;
	UInt16 fNameLength;
	UInt8 fAddressBuffer[1];
} TLookupBuffer;

extern MapperRef OTOpenMapperInContext(OTConfigurationRef config, OTOpenFlags oflag, OSStatus* err, OTClientContextPtr clientContext);
extern OSStatus OTAsyncOpenMapperInContext(OTConfigurationRef config, OTOpenFlags oflag, OTNotifyUPP upp, void* contextPtr, OTClientContextPtr clientContext);

#define OTOpenMapper(config, oflag, err) OTOpenMapperInContext(config, oflag, err, NULL)
#define OTAsyncOpenMapper(config, oflag, upp, contextPtr) OTAsyncOpenMapperInContext(config, oflag, upp, contextPtr, NULL)

extern OSStatus OTRegisterName(MapperRef ref, TRegisterRequest* req, TRegisterReply* reply);
extern OSStatus OTDeleteName(MapperRef ref, TNetbuf* name);
extern OSStatus OTDeleteNameByID(MapperRef ref, OTNameID nameID);
extern OSStatus OTLookupName(MapperRef ref, TLookupRequest* req, TLookupReply* reply);

/* ---- Memory, time stamps and strings ---- */

extern void* OTAllocMemInContext(OTByteCount size, OTClientContextPtr clientContext);
extern void OTFreeMem(void* mem);

#define OTAllocMem(size) OTAllocMemInContext(size, NULL)

extern void OTMemcpy(void* dest, const void* src, OTByteCount nBytes);
extern void OTMemmove(void* dest, const void* src, OTByteCount nBytes);
extern void OTMemzero(void* dest, OTByteCount nBytes);
extern void OTMemset(void* dest, OTUInt8Param toSet, OTByteCount nBytes);
extern Boolean OTMemcmp(const void* mem1, const void* mem2, OTByteCount nBytes);

extern void OTIdle(void);
extern void OTDelay(UInt32 seconds);
extern Boolean OTCanMakeSyncCall(void);

extern OTByteCount OTStrLength(const char* str);
extern void OTStrCopy(char* dest, const char* src);
extern void OTStrCat(char* dest, const char* src);
extern Boolean OTStrEqual(const char* src1, const char* src2);

extern void OTGetTimeStamp(OTTimeStamp* currentTime);
extern OTTimeStamp* OTSubtractTimeStamps(OTTimeStamp* result, OTTimeStamp* startTime, OTTimeStamp* endEnd);
extern UInt32 OTTimeStampInMilliseconds(OTTimeStamp* delta);
extern UInt32 OTTimeStampInMicroseconds(OTTimeStamp* delta);
extern UInt32 OTElapsedMilliseconds(OTTimeStamp* startTime);
extern UInt32 OTElapsedMicroseconds(OTTimeStamp* startTime);
extern UInt32 OTGetClockTimeInSecs(void);

/* ---- Atomic operations ---- */

extern Boolean OTAtomicSetBit(UInt8* bytePtr, OTByteCount bitToSet);
extern Boolean OTAtomicClearBit(UInt8* bytePtr, OTByteCount bitToClear);
extern Boolean OTAtomicTestBit(UInt8* bytePtr, OTByteCount bitToTest);
#define OTClearLock(lockPtr) (*(lockPtr) = 0)
#define OTAcquireLock(lockPtr) (OTAtomicSetBit(lockPtr, 0) == 0)
extern Boolean OTCompareAndSwapPtr(void* oldValue, void* newValue, void** dest);
extern Boolean OTCompareAndSwap32(UInt32 oldValue, UInt32 newValue, UInt32* dest);
extern Boolean OTCompareAndSwap16(UInt32 oldValue, UInt32 newValue, UInt16* dest);
extern Boolean OTCompareAndSwap8(UInt32 oldValue, UInt32 newValue, UInt8* dest);
extern SInt32 OTAtomicAdd32(SInt32 toAdd, SInt32* dest);
extern SInt16 OTAtomicAdd16(SInt32 toAdd, SInt16* dest);
extern SInt8 OTAtomicAdd8(SInt32 toAdd, SInt8* dest);

/* ---- Lists ---- */

typedef struct OTLink {
	struct OTLink* fNext;
} OTLink;

typedef struct OTLIFO {
	OTLink* fHead;
} OTLIFO;

typedef struct OTList {
	OTLink* fHead;
} OTList;

typedef Boolean (*OTListSearchProcPtr)(const void* ref, OTLink* linkToCheck);
typedef OTListSearchProcPtr OTListSearchUPP;

extern OTListSearchUPP NewOTListSearchUPP(OTListSearchProcPtr userRoutine);
extern void DisposeOTListSearchUPP(OTListSearchUPP userUPP);
extern Boolean InvokeOTListSearchUPP(const void* ref, OTLink* linkToCheck, OTListSearchUPP userUPP);

extern void OTLIFOEnqueue(OTLIFO* list, OTLink* link);
extern OTLink* OTLIFODequeue(OTLIFO* list);
extern OTLink* OTLIFOStealList(OTLIFO* list);
extern OTLink* OTReverseList(OTLink* theList);
extern void OTEnqueue(void** listHead, void* object, OTByteCount linkOffset);
extern void* OTDequeue(void** listHead, OTByteCount linkOffset);
extern Boolean OTIsInList(OTList* list, OTLink* link);
extern OTLink* OTFindLink(OTList* list, OTListSearchUPP proc, const void* refPtr);
extern OTLink* OTFindAndRemoveLink(OTList* list, OTListSearchUPP proc, const void* refPtr);
extern OTLink* OTGetIndexedLink(OTList* list, OTItemCount index);
extern Boolean OTRemoveLink(OTList* list, OTLink* link);
extern OTLink* OTRemoveFirst(OTList* list);
extern OTLink* OTRemoveLast(OTList* list);
extern OTLink* OTGetFirst(OTList* list);
extern OTLink* OTGetLast(OTList* list);
extern void OTAddFirst(OTList* list, OTLink* link);
extern void OTAddLast(OTList* list, OTLink* link);

#define OTInitLink(link) ((link)->fNext = NULL)
#define OTIsEmpty(list) ((list)->fHead == NULL)
#define OTGetLinkObject(link, struc, field) ((struc*) ((char*) (link) - offsetof(struc, field)))

/* ---- Tasks ---- */

extern long OTCreateDeferredTaskInContext(OTProcessUPP upp, void* arg, OTClientContextPtr clientContext);
extern Boolean OTScheduleDeferredTask(OTDeferredTaskRef dtCookie);
extern OSStatus OTDestroyDeferredTask(OTDeferredTaskRef dtCookie);

extern long OTCreateTimerTaskInContext(OTProcessUPP upp, void* arg, OTClientContextPtr clientContext);
extern Boolean OTScheduleTimerTask(OTTimerTask timerTask, OTTimeout milliSeconds);
extern Boolean OTCancelTimerTask(OTTimerTask timerTask);
extern void OTDestroyTimerTask(OTTimerTask timerTask);

#define OTCreateDeferredTask(upp, arg) OTCreateDeferredTaskInContext(upp, arg, NULL)
#define OTCreateTimerTask(upp, arg) OTCreateTimerTaskInContext(upp, arg, NULL)

/* ---- Ports: this implementation has none ---- */

typedef struct OTPortRecord {
	OTPortRef fRef;
	UInt32 fPortFlags;
	UInt32 fInfoFlags;
	UInt32 fCapabilities;
	OTItemCount fNumChildPorts;
	OTPortRef* fChildPorts;
	char fPortName[36];
	char fModuleName[32];
	char fSlotID[8];
	char fResourceInfo[32];
	char fReserved[164];
} OTPortRecord;

enum {
	kOTInvalidPortRef = 0,
	kOTNoDeviceType = 0,
	kOTEthernetDevice = 10
};

enum {
	kOTUnknownBusPort = 0,
	kOTMotherboardBus = 1,
	kOTNuBus = 2,
	kOTPCIBus = 3,
	kOTGeoPort = 4,
	kOTPCCardBus = 5,
	kOTFireWireBus = 6,
	kOTLastBusIndex = 15,
	kOTPseudoDevice = 1023,
	kOTLastDeviceIndex = 1022,
	kOTLastSlotNumber = 255,
	kOTLastOtherNumber = 255,
};

extern OTPortRef OTCreatePortRef(OTBusType busType, OTDeviceType devType, OTSlotNumber slot, UInt16 other);
extern UInt16 OTGetBusTypeFromPortRef(OTPortRef ref);
extern OTSlotNumber OTGetSlotFromPortRef(OTPortRef ref, UInt16* other);
extern OTPortRef OTSetDeviceTypeInPortRef(OTPortRef ref, OTDeviceType devType);
extern OTPortRef OTSetBusTypeInPortRef(OTPortRef ref, OTBusType busType);
extern Boolean OTFindPort(OTPortRecord* portRecord, const char* portName);
extern Boolean OTFindPortByRef(OTPortRecord* portRecord, OTPortRef ref);
extern OSStatus OTRegisterAsClientInContext(OTClientName name, OTNotifyUPP proc, OTClientContextPtr clientContext);
extern OSStatus OTUnregisterAsClientInContext(OTClientContextPtr clientContext);
extern void* OTAllocInContext(EndpointRef ref, OTStructType structType, UInt32 fields, OSStatus* err,
	OTClientContextPtr clientContext);
extern OTResult OTFree(void* ptr, OTStructType structType);

extern Boolean OTGetIndexedPort(OTPortRecord* record, OTItemCount index);
extern OTDeviceType OTGetDeviceTypeFromPortRef(OTPortRef ref);

#pragma options align=reset

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
