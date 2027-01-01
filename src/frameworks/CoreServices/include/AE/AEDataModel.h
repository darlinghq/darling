#ifndef __AE_DATAMODEL_H__
#define __AE_DATAMODEL_H__

#ifndef __CARBONCORE__
#include <CarbonCore/CarbonCore.h>
#endif

#include <Availability.h>

typedef SInt32 AESendMode;

enum {
	kAENoReply = 0x00000001,
	kAEQueueReply = 0x00000002,
	kAEWaitReply = 0x00000003,
	kAEDontReconnect = 0x00000080,
	kAEWantReceipt = 0x00000200,
	kAENeverInteract = 0x00000010,
	kAECanInteract = 0x00000020,
	kAEAlwaysInteract = 0x00000030,
	kAECanSwitchLayer = 0x00000040,
	kAEDontRecord = 0x00001000,
	kAEDontExecute = 0x00002000,
	kAEProcessNonReplyEvents = 0x00008000,
};

enum {
	kAEDefaultTimeout = -1,
	kNoTimeOut = -2,
};

typedef ResType DescType;
typedef FourCharCode                    AEKeyword;

#if OPAQUE_TOOLBOX_STRUCTS
typedef struct OpaqueAEDataStorageType* AEDataStorageType;
#else
typedef Ptr AEDataStorageType;
#endif

typedef AEDataStorageType* AEDataStorage;

#if !__LP64__
#pragma pack(push, 2)
#endif
struct AEDesc {
	DescType            descriptorType;
	AEDataStorage       dataHandle;
};

typedef struct AEDesc                   AEDesc;
typedef AEDesc *                        AEDescPtr;

struct AEKeyDesc {
	AEKeyword           descKey;
	AEDesc              descContent;
};
typedef struct AEKeyDesc                AEKeyDesc;
#if !__LP64__
#pragma pack(pop)
#endif

typedef AEDesc                          AEDescList;
typedef AEDescList                      AERecord;
typedef AEDesc                          AEAddressDesc;
typedef AERecord                        AppleEvent;
typedef AppleEvent *                    AppleEventPtr;
typedef SInt16                          AEReturnID;
typedef SInt32                          AETransactionID;
typedef FourCharCode                    AEEventClass;
typedef FourCharCode                    AEEventID;
typedef SInt8                           AEArrayType;

enum : DescType {
	typeBoolean = 'bool',
	typeChar = 'TEXT',
	typeSInt16 = 'shor',
	typeSInt32 = 'long',
	typeUInt32 = 'magn',
	typeSInt64 = 'comp',
	typeUInt16 = 'ushr',
	typeUInt64 = 'ucom',
	typeIEEE32BitFloatingPoint = 'sing',
	typeIEEE64BitFloatingPoint = 'doub',
	typeUTF8Text = 'utf8',
	typeUnicodeText = 'utxt',
	typeType = 'type',
	typeEnumerated = 'enum',
	typeKeyword = 'keyw',
	typeFSS = 'fss ',
	typeAlias = 'alis',
	typeApplSignature = 'sign',
	typeFSRef = 'fsrf',
	typeFileURL = 'furl',
	typeBookmarkData = 'bmrk',
	typeApplicationBundleID = 'bund',
	typeKernelProcessID = 'kpid',
	typeAuditToken = 'tokn',
	typeProcessSerialNumber = 'psn ',
	typeAEList = 'list',
	typeAERecord = 'reco',
	typeAppleEvent = 'aevt',
	typeTrue = 'true',
	typeFalse = 'fals',
	typeNull = 'null',
	typeWildCard = '****',
};

enum : AEKeyword {
	keyTransactionIDAttr = 'tran',
	keyReturnIDAttr = 'rtid',
	keyEventClassAttr = 'evcl',
	keyEventIDAttr = 'evid',
	keyAddressAttr = 'addr',
	keyOptionalKeywordAttr = 'optk',
	keyTimeoutAttr = 'timo',
	keyInteractLevelAttr = 'inte',
	keyEventSourceAttr = 'esrc',
	keyMissedKeywordAttr = 'miss',
	keyOriginalAddressAttr = 'from',
	keySenderPIDAttr = 'spid',
	keySenderAuditTokenAttr = 'tokn',
	keyDirectObject = '----',
	keyErrorNumber = 'errn',
	keyErrorString = 'errs',
	keyProcessSerialNumber = 'psn ',
	keyPreDispatch = 'phac',
	keySelectProc = 'selh',
	keyAERecorderCount = 'recr',
	keyAEVersion = 'vers',
};

enum {
	kAutoGenerateReturnID = -1,
	kAnyTransactionID = 0,
};

typedef OSErr (*AEEventHandlerProcPtr)(
	const AppleEvent* theAppleEvent,
	AppleEvent* reply,
	SRefCon handlerRefcon
);
typedef AEEventHandlerProcPtr           AEEventHandlerUPP;

typedef void (*AEDisposeExternalProcPtr)(const void *dataPtr, Size dataLength, long refcon);
typedef AEDisposeExternalProcPtr AEDisposeExternalUPP;

#ifdef __cplusplus
extern "C" {
#endif

OSStatus AECreateDescFromExternalPtr(OSType descriptorType, const void *dataPtr, Size dataLength,
	AEDisposeExternalUPP disposeCallback, long disposeRefcon, AEDesc *theDesc)
	__OSX_AVAILABLE_STARTING(__MAC_10_2, __IPHONE_NA);
OSStatus AEGetDescDataRange(const AEDesc *dataDesc, void *buffer, Size offset, Size length)
	__OSX_AVAILABLE_STARTING(__MAC_10_2, __IPHONE_NA);
AEDisposeExternalUPP NewAEDisposeExternalUPP(AEDisposeExternalProcPtr userRoutine)
	__OSX_AVAILABLE_STARTING(__MAC_10_2, __IPHONE_NA);
void DisposeAEDisposeExternalUPP(AEDisposeExternalUPP userUPP)
	__OSX_AVAILABLE_STARTING(__MAC_10_2, __IPHONE_NA);
void InvokeAEDisposeExternalUPP(const void *dataPtr, Size dataLength, long refcon, AEDisposeExternalUPP userUPP)
	__OSX_AVAILABLE_STARTING(__MAC_10_2, __IPHONE_NA);

#ifdef __cplusplus
}
#endif

// Coercion handlers: one that takes the data as a descriptor, one that takes it as a pointer and a size.
typedef OSErr (*AECoerceDescProcPtr)(const AEDesc* fromDesc, DescType toType, SRefCon handlerRefcon, AEDesc* toDesc);
typedef OSErr (*AECoercePtrProcPtr)(DescType typeCode, const void* dataPtr, Size dataSize, DescType toType,
	SRefCon handlerRefcon, AEDesc* result);
typedef AECoerceDescProcPtr             AECoerceDescUPP;
typedef AECoercePtrProcPtr              AECoercePtrUPP;
typedef AECoerceDescUPP                 AECoercionHandlerUPP;

// Arrays (AEPutArray, AEGetArray)
enum {
	kAEDataArray = 0,
	kAEPackedArray = 1,
	kAEHandleArray = 2,
	kAEDescArray = 3,
	kAEKeyDescArray = 4,
};

#if !__LP64__
#pragma pack(push, 2)
#endif
union AEArrayData {
	short AEDataArray[1];
	char AEPackedArray[1];
	Handle AEHandleArray[1];
	AEDesc AEDescArray[1];
	AEKeyDesc AEKeyDescArray[1];
};
typedef union AEArrayData               AEArrayData;
#if !__LP64__
#pragma pack(pop)
#endif
typedef AEArrayData *                   AEArrayDataPointer;

// User interaction (AEInteraction.h)
typedef SInt8 AEInteractAllowed;
enum {
	kAEInteractWithSelf = 0,
	kAEInteractWithLocal = 1,
	kAEInteractWithAll = 2,
};

// Object specifiers (AEObjects.h)
enum : DescType {
	typeObjectSpecifier = 'obj ',
	formAbsolutePosition = 'indx',
	formName = 'name',
	formPropertyID = 'prop',
	formUniqueID = 'ID  ',
};

enum : AEKeyword {
	keyAEDesiredClass = 'want',
	keyAEContainer = 'from',
	keyAEKeyForm = 'form',
	keyAEKeyData = 'seld',
};

// AESend (AEInteraction.h)
typedef SInt16 AESendPriority;
enum {
	kAENormalPriority = 0x00000000,
	kAEHighPriority = 0x00000001,
};

// EventRecord and RgnHandle belong to HIToolbox/QuickDraw, which CoreServices can't include.
struct EventRecord;
typedef Boolean (*AEIdleProcPtr)(struct EventRecord* theEvent, SInt32* sleepTime, void* mouseRgn);
typedef Boolean (*AEFilterProcPtr)(struct EventRecord* theEvent, SInt32 returnID, AETransactionID transactionID, const AEAddressDesc* sender);
typedef AEIdleProcPtr                   AEIdleUPP;
typedef AEFilterProcPtr                 AEFilterUPP;

#endif
