// Copyright (C) 2026 Lubos Dolezel
//
// The Object Support Library of the Apple Event Manager: object accessors, object callbacks and the resolution of
// object specifiers. Contract: Apple Event Manager Reference, Inside Macintosh: Interapplication Communication ch. 6.

#ifndef __AE_AEOBJECTS_H__
#define __AE_AEOBJECTS_H__

#include <AE/AEDataModel.h>

#ifdef __cplusplus
extern "C" {
#endif

// Flags of AEResolve: what the application's accessors and callbacks take on themselves
enum {
	kAEIDoMinimum = 0x0000,
	kAEIDoWhose = 0x0001,
	kAEIDoMarking = 0x0004,
};

// Logical operators and absolute and relative positions
enum {
	kAEAND = 'AND ',
	kAEOR = 'OR  ',
	kAENOT = 'NOT ',
	kAEFirst = 'firs',
	kAELast = 'last',
	kAEMiddle = 'midd',
	kAEAny = 'any ',
	kAEAll = 'all ',
	kAENext = 'next',
	kAEPrevious = 'prev',
};

// Keywords of comparison, logical, range and whose descriptors
enum : AEKeyword {
	keyAECompOperator = 'relo',
	keyAELogicalTerms = 'term',
	keyAELogicalOperator = 'logc',
	keyAEObject1 = 'obj1',
	keyAEObject2 = 'obj2',
	keyAERangeStart = 'star',
	keyAERangeStop = 'stop',
	keyAEIndex = 'kidx',
	keyAETest = 'ktst',
};

// Key forms and descriptor types (formAbsolutePosition, formName, formPropertyID, formUniqueID and
// typeObjectSpecifier are in AEDataModel.h)
enum : DescType {
	formRelativePosition = 'rele',
	formTest = 'test',
	formRange = 'rang',
	formWhose = 'whos',

	typeAbsoluteOrdinal = 'abso',
	typeCompDescriptor = 'cmpd',
	typeCurrentContainer = 'ccnt',
	typeLogicalDescriptor = 'logi',
	typeObjectBeingExamined = 'exmn',
	typeRangeDescriptor = 'rang',
	typeToken = 'toke',
	typeWhoseDescriptor = 'whos',
};

typedef OSErr (*OSLAccessorProcPtr)(DescType desiredClass, const AEDesc *container, DescType containerClass,
	DescType form, const AEDesc *selectionData, AEDesc *value, SRefCon accessorRefcon);
typedef OSErr (*OSLCompareProcPtr)(DescType oper, const AEDesc *obj1, const AEDesc *obj2, Boolean *result);
typedef OSErr (*OSLCountProcPtr)(DescType desiredType, DescType containerClass, const AEDesc *container, long *result);
typedef OSErr (*OSLDisposeTokenProcPtr)(AEDesc *unneededToken);
typedef OSErr (*OSLGetMarkTokenProcPtr)(const AEDesc *dContainerToken, DescType containerClass, AEDesc *result);
typedef OSErr (*OSLMarkProcPtr)(const AEDesc *dToken, const AEDesc *markToken, long index);
typedef OSErr (*OSLAdjustMarksProcPtr)(long newStart, long newStop, const AEDesc *markToken);
typedef OSErr (*OSLGetErrDescProcPtr)(AEDesc **appDescPtr);

typedef OSLAccessorProcPtr OSLAccessorUPP;
typedef OSLCompareProcPtr OSLCompareUPP;
typedef OSLCountProcPtr OSLCountUPP;
typedef OSLDisposeTokenProcPtr OSLDisposeTokenUPP;
typedef OSLGetMarkTokenProcPtr OSLGetMarkTokenUPP;
typedef OSLMarkProcPtr OSLMarkUPP;
typedef OSLAdjustMarksProcPtr OSLAdjustMarksUPP;
typedef OSLGetErrDescProcPtr OSLGetErrDescUPP;

OSErr AEObjectInit(void);
OSErr AESetObjectCallbacks(OSLCompareUPP myCompareProc, OSLCountUPP myCountProc, OSLDisposeTokenUPP myDisposeTokenProc,
	OSLGetMarkTokenUPP myGetMarkTokenProc, OSLMarkUPP myMarkProc, OSLAdjustMarksUPP myAdjustMarksProc,
	OSLGetErrDescUPP myGetErrDescProc);
OSErr AEResolve(const AEDesc *objectSpecifier, short callbackFlags, AEDesc *theToken);

OSErr AEInstallObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP theAccessor,
	SRefCon accessorRefcon, Boolean isSysHandler);
OSErr AERemoveObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP theAccessor,
	Boolean isSysHandler);
OSErr AEGetObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP *accessor,
	SRefCon *accessorRefcon, Boolean isSysHandler);
OSErr AECallObjectAccessor(DescType desiredClass, const AEDesc *containerToken, DescType containerClass,
	DescType keyForm, const AEDesc *keyData, AEDesc *token);
OSErr AEDisposeToken(AEDesc *theToken);

// The parts of object specifiers. disposeInputs disposes of the descriptors passed in; the documentation does not say
// what happens on failure, and they are disposed of then too. The result may be one of the inputs.
OSErr CreateOffsetDescriptor(long theOffset, AEDesc *theDescriptor);
OSErr CreateCompDescriptor(DescType comparisonOperator, AEDesc *operand1, AEDesc *operand2, Boolean disposeInputs,
	AEDesc *theDescriptor);
OSErr CreateLogicalDescriptor(AEDescList *theLogicalTerms, DescType theLogicOperator, Boolean disposeInputs,
	AEDesc *theDescriptor);
OSErr CreateRangeDescriptor(AEDesc *rangeStart, AEDesc *rangeStop, Boolean disposeInputs, AEDesc *theDescriptor);

// Universal procedure pointers: the procedure pointer itself.
OSLAccessorUPP NewOSLAccessorUPP(OSLAccessorProcPtr userRoutine);
OSLCompareUPP NewOSLCompareUPP(OSLCompareProcPtr userRoutine);
OSLCountUPP NewOSLCountUPP(OSLCountProcPtr userRoutine);
OSLDisposeTokenUPP NewOSLDisposeTokenUPP(OSLDisposeTokenProcPtr userRoutine);
OSLGetMarkTokenUPP NewOSLGetMarkTokenUPP(OSLGetMarkTokenProcPtr userRoutine);
OSLMarkUPP NewOSLMarkUPP(OSLMarkProcPtr userRoutine);
OSLAdjustMarksUPP NewOSLAdjustMarksUPP(OSLAdjustMarksProcPtr userRoutine);
OSLGetErrDescUPP NewOSLGetErrDescUPP(OSLGetErrDescProcPtr userRoutine);
void DisposeOSLAccessorUPP(OSLAccessorUPP userUPP);
void DisposeOSLCompareUPP(OSLCompareUPP userUPP);
void DisposeOSLCountUPP(OSLCountUPP userUPP);
void DisposeOSLDisposeTokenUPP(OSLDisposeTokenUPP userUPP);
void DisposeOSLGetMarkTokenUPP(OSLGetMarkTokenUPP userUPP);
void DisposeOSLMarkUPP(OSLMarkUPP userUPP);
void DisposeOSLAdjustMarksUPP(OSLAdjustMarksUPP userUPP);
void DisposeOSLGetErrDescUPP(OSLGetErrDescUPP userUPP);
OSErr InvokeOSLAccessorUPP(DescType desiredClass, const AEDesc *container, DescType containerClass, DescType form,
	const AEDesc *selectionData, AEDesc *value, SRefCon accessorRefcon, OSLAccessorUPP userUPP);
OSErr InvokeOSLCompareUPP(DescType oper, const AEDesc *obj1, const AEDesc *obj2, Boolean *result, OSLCompareUPP userUPP);
OSErr InvokeOSLCountUPP(DescType desiredType, DescType containerClass, const AEDesc *container, long *result,
	OSLCountUPP userUPP);
OSErr InvokeOSLDisposeTokenUPP(AEDesc *unneededToken, OSLDisposeTokenUPP userUPP);
OSErr InvokeOSLGetMarkTokenUPP(const AEDesc *dContainerToken, DescType containerClass, AEDesc *result,
	OSLGetMarkTokenUPP userUPP);
OSErr InvokeOSLMarkUPP(const AEDesc *dToken, const AEDesc *markToken, long index, OSLMarkUPP userUPP);
OSErr InvokeOSLAdjustMarksUPP(long newStart, long newStop, const AEDesc *markToken, OSLAdjustMarksUPP userUPP);
OSErr InvokeOSLGetErrDescUPP(AEDesc **appDescPtr, OSLGetErrDescUPP userUPP);

#ifdef __cplusplus
}
#endif

#endif
