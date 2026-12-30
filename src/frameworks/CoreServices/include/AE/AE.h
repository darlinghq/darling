#ifndef __AE_H__
#define __AE_H__

#include <AE/AEDataModel.h>
#include <AE/AEMach.h>
#include <AE/AEObjects.h>
#include <AE/AppleEvents.h>
#include <AE/AERegistry.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

void AEInitializeDesc(AEDesc *desc);
OSErr AECreateDesc(DescType typeCode, const void *dataPtr, Size dataSize, AEDesc *result);
OSErr AEDisposeDesc(AEDesc *theAEDesc);
OSErr AEDuplicateDesc(const AEDesc *theAEDesc, AEDesc *result);
Size AEGetDescDataSize(const AEDesc *theAEDesc);
OSErr AEGetDescData(const AEDesc *theAEDesc, void *dataPtr, Size maximumSize);
OSErr AEReplaceDescData(DescType typeCode, const void *dataPtr, Size dataSize, AEDesc *theAEDesc);
OSErr AECoercePtr(DescType typeCode, const void *dataPtr, Size dataSize, DescType toType, AEDesc *result);
OSErr AECoerceDesc(const AEDesc *theAEDesc, DescType toType, AEDesc *result);
Boolean AECheckIsRecord(const AEDesc *theDesc);
OSErr AECompareDesc(const AEDesc *desc1, const AEDesc *desc2, Boolean *resultP);

OSErr AECreateList(const void *factoringPtr, Size factoredSize, Boolean isRecord, AEDescList *resultList);
OSErr AECountItems(const AEDescList *theAEDescList, long *theCount);
OSErr AEPutDesc(AEDescList *theAEDescList, long index, const AEDesc *theAEDesc);
OSErr AEPutPtr(AEDescList *theAEDescList, long index, DescType typeCode, const void *dataPtr, Size dataSize);
OSErr AEGetNthDesc(const AEDescList *theAEDescList, long index, DescType desiredType, AEKeyword *theAEKeyword, AEDesc *result);
OSErr AEGetNthPtr(const AEDescList *theAEDescList, long index, DescType desiredType, AEKeyword *theAEKeyword,
	DescType *typeCode, void *dataPtr, Size maximumSize, Size *actualSize);
OSErr AEDeleteItem(AEDescList *theAEDescList, long index);
OSErr AESizeOfNthItem(const AEDescList *theAEDescList, long index, DescType *typeCode, Size *dataSize);

OSErr AEPutParamDesc(AERecord *theAERecord, AEKeyword theAEKeyword, const AEDesc *theAEDesc);
OSErr AEPutParamPtr(AERecord *theAERecord, AEKeyword theAEKeyword, DescType typeCode, const void *dataPtr, Size dataSize);
OSErr AEGetParamDesc(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType desiredType, AEDesc *result);
OSErr AEGetParamPtr(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType desiredType, DescType *typeCode,
	void *dataPtr, Size maximumSize, Size *actualSize);
OSErr AESizeOfParam(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType *typeCode, Size *dataSize);
OSErr AEDeleteParam(AERecord *theAERecord, AEKeyword theAEKeyword);
/* the same operations on an AE record, as the classic interfaces name them */
OSErr AEPutKeyDesc(AERecord *theAERecord, AEKeyword theAEKeyword, const AEDesc *theAEDesc);
OSErr AEPutKeyPtr(AERecord *theAERecord, AEKeyword theAEKeyword, DescType typeCode, const void *dataPtr, Size dataSize);
OSErr AEGetKeyDesc(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType desiredType, AEDesc *result);
OSErr AEGetKeyPtr(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType desiredType, DescType *typeCode,
	void *dataPtr, Size maximumSize, Size *actualSize);
OSErr AESizeOfKeyDesc(const AERecord *theAERecord, AEKeyword theAEKeyword, DescType *typeCode, Size *dataSize);
OSErr AEDeleteKeyDesc(AERecord *theAERecord, AEKeyword theAEKeyword);

OSErr AECreateAppleEvent(AEEventClass theAEEventClass, AEEventID theAEEventID, const AEAddressDesc *target,
	AEReturnID returnID, AETransactionID transactionID, AppleEvent *result);
OSErr AEPutAttributeDesc(AppleEvent *theAppleEvent, AEKeyword theAEKeyword, const AEDesc *theAEDesc);
OSErr AEPutAttributePtr(AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType typeCode, const void *dataPtr, Size dataSize);
OSErr AEGetAttributeDesc(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType, AEDesc *result);
OSErr AEGetAttributePtr(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType desiredType, DescType *typeCode,
	void *dataPtr, Size maximumSize, Size *actualSize);
OSErr AESizeOfAttribute(const AppleEvent *theAppleEvent, AEKeyword theAEKeyword, DescType *typeCode, Size *dataSize);
OSStatus AESendMessage(const AppleEvent *event, AppleEvent *reply, AESendMode sendMode, long timeOutInTicks);
OSErr AESend(const AppleEvent *theAppleEvent, AppleEvent *reply, AESendMode sendMode, AESendPriority sendPriority,
	SInt32 timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc);

OSErr CreateObjSpecifier(DescType desiredClass, AEDesc *theContainer, DescType keyForm, AEDesc *keyData,
	Boolean disposeInputs, AEDesc *objSpecifier);

OSStatus AEFlattenDesc(const AEDesc *theAEDesc, Ptr buffer, Size bufferSize, Size *actualSize);
OSStatus AEUnflattenDesc(const void *buffer, AEDesc *result);
Size AESizeOfFlattenedDesc(const AEDesc *theAEDesc);

OSErr AEInstallCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP handler, SRefCon handlerRefcon,
	Boolean fromTypeIsDesc, Boolean isSysHandler);
OSErr AEGetCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP *handler, SRefCon *handlerRefcon,
	Boolean *fromTypeIsDesc, Boolean isSysHandler);
OSErr AERemoveCoercionHandler(DescType fromType, DescType toType, AECoercionHandlerUPP handler, Boolean isSysHandler);

AECoerceDescUPP NewAECoerceDescUPP(AECoerceDescProcPtr userRoutine);
void DisposeAECoerceDescUPP(AECoerceDescUPP userUPP);
OSErr InvokeAECoerceDescUPP(const AEDesc *fromDesc, DescType toType, SRefCon handlerRefcon, AEDesc *toDesc, AECoerceDescUPP userUPP);
AECoercePtrUPP NewAECoercePtrUPP(AECoercePtrProcPtr userRoutine);
void DisposeAECoercePtrUPP(AECoercePtrUPP userUPP);
OSErr InvokeAECoercePtrUPP(DescType typeCode, const void *dataPtr, Size dataSize, DescType toType, SRefCon handlerRefcon,
	AEDesc *result, AECoercePtrUPP userUPP);

OSErr AEPutArray(AEDescList *theAEDescList, AEArrayType arrayType, const AEArrayData *arrayPtr, DescType itemType,
	Size itemSize, long itemCount);
OSErr AEGetArray(const AEDescList *theAEDescList, AEArrayType arrayType, AEArrayDataPointer arrayPtr, Size maximumSize,
	DescType *itemType, Size *itemSize, long *itemCount);

OSErr AEGetTheCurrentEvent(AppleEvent *theAppleEvent);
OSErr AESetTheCurrentEvent(const AppleEvent *theAppleEvent);
OSErr AESuspendTheCurrentEvent(const AppleEvent *theAppleEvent);
OSErr AEResumeTheCurrentEvent(const AppleEvent *theAppleEvent, const AppleEvent *reply, AEEventHandlerUPP dispatcher,
	SRefCon handlerRefcon);

// nmReqPtr is a Notification Manager record (HIToolbox).
struct NMRec;
OSErr AEInteractWithUser(SInt32 timeOutInTicks, struct NMRec *nmReqPtr, AEIdleUPP idleProc);
OSErr AEGetInteractionAllowed(AEInteractAllowed *level);
OSErr AESetInteractionAllowed(AEInteractAllowed level);

OSErr AEResetTimer(const AppleEvent *reply);
OSErr AEManagerInfo(AEKeyword keyword, long *result);

OSErr AEInstallSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP handler, Boolean isSysHandler);
OSErr AERemoveSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP handler, Boolean isSysHandler);
OSErr AEGetSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP *handler, Boolean isSysHandler);

// Universal procedure pointers: the procedure pointer itself.
AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerProcPtr userRoutine);
void DisposeAEEventHandlerUPP(AEEventHandlerUPP userUPP);
OSErr InvokeAEEventHandlerUPP(const AppleEvent *theAppleEvent, AppleEvent *reply, SRefCon handlerRefcon, AEEventHandlerUPP userUPP);
// The idle and filter procedures take an EventRecord, which the Event Manager defines: these two and
// AEProcessAppleEvent() belong to HIToolbox.
AEIdleUPP NewAEIdleUPP(AEIdleProcPtr userRoutine);
void DisposeAEIdleUPP(AEIdleUPP userUPP);
Boolean InvokeAEIdleUPP(struct EventRecord *theEvent, SInt32 *sleepTime, void *mouseRgn, AEIdleUPP userUPP);
AEFilterUPP NewAEFilterUPP(AEFilterProcPtr userRoutine);
void DisposeAEFilterUPP(AEFilterUPP userUPP);
Boolean InvokeAEFilterUPP(struct EventRecord *theEvent, SInt32 returnID, AETransactionID transactionID, const AEAddressDesc *sender, AEFilterUPP userUPP);

// Calls the handler for the Apple event of a high-level event record that WaitNextEvent returned.
OSErr AEProcessAppleEvent(const struct EventRecord *theEventRecord);

OSStatus AEPrintDescToHandle(const AEDesc *desc, Handle *result);

// The resumeDispatchProc of AEResumeTheCurrentEvent: the event needs no further
// dispatching, or goes to the handler the dispatch table names.
enum {
	kAENoDispatch = 0,
	kAEUseStandardDispatch = 0xFFFFFFFF,
};

// Why parsing a format string failed.
enum {
	aeBuildSyntaxNoErr = 0,
	aeBuildSyntaxBadToken = 1,           // unexpected character
	aeBuildSyntaxBadEOF = 2,             // the string ended too early
	aeBuildSyntaxNoEOF = 3,              // extra text after the end of the description
	aeBuildSyntaxBadNegative = 4,        // "-" not followed by digits
	aeBuildSyntaxMissingQuote = 5,       // unterminated quoted four-character code
	aeBuildSyntaxBadHex = 6,             // non-hex character between $ signs
	aeBuildSyntaxOddHex = 7,             // odd number of hex digits
	aeBuildSyntaxNoCloseHex = 8,         // missing closing $
	aeBuildSyntaxUncoercedHex = 9,       // hex string without a type
	aeBuildSyntaxNoCloseString = 10,     // missing closing quote of a string
	aeBuildSyntaxBadDesc = 11,           // not a descriptor
	aeBuildSyntaxBadData = 12,           // bad data inside parentheses
	aeBuildSyntaxNoCloseParen = 13,      // missing ")"
	aeBuildSyntaxNoCloseBracket = 14,    // expected "," or "]"
	aeBuildSyntaxNoCloseBrace = 15,      // expected "," or "}"
	aeBuildSyntaxNoKey = 16,             // missing key in a record
	aeBuildSyntaxNoColon = 17,           // missing ":" after a key
	aeBuildSyntaxCoercedList = 18,       // a list cannot be given a type
	aeBuildSyntaxUncoercedDoubleAt = 19, // "@@" without a type
};
typedef UInt32 AEBuildErrorCode;

#if !__LP64__
#pragma pack(push, 2)
#endif
typedef struct AEBuildError {
	AEBuildErrorCode fError;
	UInt32 fErrorPos;
} AEBuildError;
#if !__LP64__
#pragma pack(pop)
#endif

OSStatus AEBuildDesc(AEDesc *dst, AEBuildError *error, const char *src, ...);
OSStatus vAEBuildDesc(AEDesc *dst, AEBuildError *error, const char *src, va_list args);
OSStatus AEBuildParameters(AppleEvent *event, AEBuildError *error, const char *format, ...);
OSStatus vAEBuildParameters(AppleEvent *event, AEBuildError *error, const char *format, va_list args);
OSStatus AEBuildAppleEvent(AEEventClass theClass, AEEventID theID, DescType addressType, const void *addressData,
	long addressLength, SInt16 returnID, SInt32 transactionID, AppleEvent *result, AEBuildError *error,
	const char *paramsFmt, ...);
OSStatus vAEBuildAppleEvent(AEEventClass theClass, AEEventID theID, DescType addressType, const void *addressData,
	long addressLength, SInt16 returnID, SInt32 transactionID, AppleEvent *result, AEBuildError *error,
	const char *paramsFmt, va_list args);

// AEStream: build a descriptor, list, record or Apple Event by appending to a stream.
typedef struct OpaqueAEStreamRef* AEStreamRef;

AEStreamRef AEStreamOpen(void);
OSStatus AEStreamClose(AEStreamRef ref, AEDesc *desc);
OSStatus AEStreamOpenDesc(AEStreamRef ref, DescType newType);
OSStatus AEStreamWriteData(AEStreamRef ref, const void *data, Size length);
OSStatus AEStreamCloseDesc(AEStreamRef ref);
OSStatus AEStreamWriteDesc(AEStreamRef ref, DescType newType, const void *data, Size length);
OSStatus AEStreamWriteAEDesc(AEStreamRef ref, const AEDesc *desc);
OSStatus AEStreamOpenList(AEStreamRef ref);
OSStatus AEStreamCloseList(AEStreamRef ref);
OSStatus AEStreamOpenRecord(AEStreamRef ref, DescType newType);
OSStatus AEStreamSetRecordType(AEStreamRef ref, DescType newType);
OSStatus AEStreamCloseRecord(AEStreamRef ref);
OSStatus AEStreamWriteKeyDesc(AEStreamRef ref, AEKeyword key, DescType newType, const void *data, Size length);
OSStatus AEStreamOpenKeyDesc(AEStreamRef ref, AEKeyword key, DescType newType);
OSStatus AEStreamWriteKey(AEStreamRef ref, AEKeyword key);
AEStreamRef AEStreamCreateEvent(AEEventClass clazz, AEEventID id, DescType targetType, const void *targetData,
	Size targetLength, SInt16 returnID, SInt32 transactionID);
AEStreamRef AEStreamOpenEvent(AppleEvent *event);
OSStatus AEStreamOptionalParam(AEStreamRef ref, AEKeyword key);

#ifdef __cplusplus
}
#endif

#endif
