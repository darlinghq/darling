// Copyright (C) 2026 Lubos Dolezel
//
// The Object Support Library: object accessor dispatch tables, object callbacks and AEResolve, built on the
// Descriptor Manager (AEDescriptors.c). Contract: Apple Event Manager Reference, Inside Macintosh:
// Interapplication Communication ch. 6.
//
// An object specifier is resolved from its outermost container inwards, one accessor call per specifier. The
// accessors interpret the key forms and key data, including absolute ordinals, ranges and relative positions.
// AEResolve performs the tests of formTest and formWhose itself unless the application passes kAEIDoWhose.

#include <CarbonCore/MixedModeCallable.h>
#include <AE/AE.h>
#include <pthread.h>
#include <stdlib.h>

typedef struct AEAccessorEntry {
	DescType desiredClass;
	DescType containerType;
	OSLAccessorUPP accessor;
	SRefCon refcon;
	Boolean system;
} AEAccessorEntry;

typedef struct AEObjectCallbacks {
	OSLCompareUPP compare;
	OSLCountUPP count;
	OSLDisposeTokenUPP disposeToken;
	OSLGetMarkTokenUPP getMarkToken;
	OSLMarkUPP mark;
	OSLAdjustMarksUPP adjustMarks;
	OSLGetErrDescUPP getErrDesc;
} AEObjectCallbacks;

static pthread_mutex_t g_objectLock = PTHREAD_MUTEX_INITIALIZER;
static AEAccessorEntry* g_accessors;
static size_t g_accessorCount, g_accessorCapacity;
static AEObjectCallbacks g_callbacks;

// What typeObjectBeingExamined and typeCurrentContainer stand for in the specifiers that the current thread
// resolves. The tokens are borrowed.
typedef struct AEResolveContext {
	const AEDesc* examined;
	DescType examinedClass;
	const AEDesc* container;
	DescType containerClass;
} AEResolveContext;

static pthread_key_t g_contextKey;
static pthread_once_t g_contextOnce = PTHREAD_ONCE_INIT;

static void createContextKey(void)
{
	pthread_key_create(&g_contextKey, NULL);
}

static AEResolveContext currentContext(void)
{
	pthread_once(&g_contextOnce, createContextKey);
	const AEResolveContext* context = pthread_getspecific(g_contextKey);
	AEResolveContext empty = { NULL, typeNull, NULL, typeNull };
	return context ? *context : empty;
}

// Sets the context and returns the previous one, which the caller restores with restoreContext()
static void* enterContext(AEResolveContext* context)
{
	pthread_once(&g_contextOnce, createContextKey);
	void* previous = pthread_getspecific(g_contextKey);
	pthread_setspecific(g_contextKey, context);
	return previous;
}

static void restoreContext(void* previous)
{
	pthread_setspecific(g_contextKey, previous);
}

// --- Object accessor dispatch tables ---

static AEAccessorEntry* findExactAccessor(DescType desiredClass, DescType containerType, Boolean system)
{
	for (size_t i = 0; i < g_accessorCount; i++) {
		AEAccessorEntry* entry = &g_accessors[i];
		if (entry->desiredClass == desiredClass && entry->containerType == containerType && !entry->system == !system)
			return entry;
	}
	return NULL;
}

// The entry of one table that serves the pair: the exact one, then those with typeWildCard for the container type,
// for the class and for both
static Boolean matchAccessor(DescType desiredClass, DescType containerType, Boolean system, AEAccessorEntry* out)
{
	const DescType order[4][2] = {
		{ desiredClass, containerType },
		{ desiredClass, typeWildCard },
		{ typeWildCard, containerType },
		{ typeWildCard, typeWildCard },
	};
	Boolean found = false;

	pthread_mutex_lock(&g_objectLock);
	for (int i = 0; i < 4 && !found; i++) {
		AEAccessorEntry* entry = findExactAccessor(order[i][0], order[i][1], system);
		if (entry != NULL) {
			*out = *entry;
			found = true;
		}
	}
	pthread_mutex_unlock(&g_objectLock);
	return found;
}

OSErr AEObjectInit(void)
{
	return noErr;
}

OSErr AEInstallObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP theAccessor,
	SRefCon accessorRefcon, Boolean isSysHandler)
{
	if (theAccessor == NULL)
		return paramErr;

	OSErr err = noErr;
	pthread_mutex_lock(&g_objectLock);
	AEAccessorEntry* entry = findExactAccessor(desiredClass, containerType, isSysHandler);
	if (entry == NULL) {
		if (g_accessorCount == g_accessorCapacity) {
			size_t capacity = g_accessorCapacity ? g_accessorCapacity * 2 : 8;
			AEAccessorEntry* grown = realloc(g_accessors, capacity * sizeof(*grown));
			if (grown == NULL) {
				err = memFullErr;
			} else {
				g_accessors = grown;
				g_accessorCapacity = capacity;
			}
		}
		if (err == noErr)
			entry = &g_accessors[g_accessorCount++];
	}
	if (entry != NULL) {
		entry->desiredClass = desiredClass;
		entry->containerType = containerType;
		entry->accessor = theAccessor;
		entry->refcon = accessorRefcon;
		entry->system = isSysHandler;
	}
	pthread_mutex_unlock(&g_objectLock);
	return err;
}

OSErr AERemoveObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP theAccessor,
	Boolean isSysHandler)
{
	OSErr err = errAEAccessorNotFound;
	pthread_mutex_lock(&g_objectLock);
	AEAccessorEntry* entry = findExactAccessor(desiredClass, containerType, isSysHandler);
	if (entry != NULL && (theAccessor == NULL || entry->accessor == theAccessor)) {
		*entry = g_accessors[--g_accessorCount];
		err = noErr;
	}
	pthread_mutex_unlock(&g_objectLock);
	return err;
}

OSErr AEGetObjectAccessor(DescType desiredClass, DescType containerType, OSLAccessorUPP* accessor,
	SRefCon* accessorRefcon, Boolean isSysHandler)
{
	if (accessor == NULL || accessorRefcon == NULL)
		return paramErr;

	OSErr err = errAEAccessorNotFound;
	pthread_mutex_lock(&g_objectLock);
	AEAccessorEntry* entry = findExactAccessor(desiredClass, containerType, isSysHandler);
	if (entry != NULL) {
		*accessor = entry->accessor;
		*accessorRefcon = entry->refcon;
		err = noErr;
	}
	pthread_mutex_unlock(&g_objectLock);
	return err;
}

OSErr AECallObjectAccessor(DescType desiredClass, const AEDesc* containerToken, DescType containerClass,
	DescType keyForm, const AEDesc* keyData, AEDesc* token)
{
	if (containerToken == NULL || keyData == NULL || token == NULL)
		return paramErr;
	AEInitializeDesc(token);

	OSErr err = errAEAccessorNotFound;
	for (int system = 0; system <= 1; system++) {
		AEAccessorEntry entry;
		if (!matchAccessor(desiredClass, containerToken->descriptorType, system, &entry))
			continue;
		err = _MixedModeCallableProc(entry.accessor)(desiredClass, containerToken, containerClass, keyForm, keyData, token, entry.refcon);
		if (err != errAEEventNotHandled)
			break;
	}
	return err;
}

// --- Object callbacks ---

OSErr AESetObjectCallbacks(OSLCompareUPP myCompareProc, OSLCountUPP myCountProc, OSLDisposeTokenUPP myDisposeTokenProc,
	OSLGetMarkTokenUPP myGetMarkTokenProc, OSLMarkUPP myMarkProc, OSLAdjustMarksUPP myAdjustMarksProc,
	OSLGetErrDescUPP myGetErrDescProc)
{
	pthread_mutex_lock(&g_objectLock);
	g_callbacks = (AEObjectCallbacks) {
		myCompareProc, myCountProc, myDisposeTokenProc, myGetMarkTokenProc, myMarkProc, myAdjustMarksProc,
		myGetErrDescProc
	};
	pthread_mutex_unlock(&g_objectLock);
	return noErr;
}

static AEObjectCallbacks callbacks(void)
{
	pthread_mutex_lock(&g_objectLock);
	AEObjectCallbacks copy = g_callbacks;
	pthread_mutex_unlock(&g_objectLock);
	return copy;
}

OSErr AEDisposeToken(AEDesc* theToken)
{
	if (theToken == NULL)
		return paramErr;

	OSLDisposeTokenUPP dispose = callbacks().disposeToken;
	if (dispose != NULL) {
		OSErr err = _MixedModeCallableProc(dispose)(theToken);
		if (err != errAEEventNotHandled)
			return err;
	}
	return AEDisposeDesc(theToken);
}

// --- Creating the parts of object specifiers ---

// Ends a factory. The result may be one of the inputs, so it is written after they were read and disposed of; a
// failure leaves a kept input alone.
static OSErr finishParts(OSErr err, AEDesc* record, DescType type, AEDesc* first, AEDesc* second, Boolean disposeInputs,
	AEDesc* result)
{
	if (err == noErr)
		record->descriptorType = type;
	else
		AEDisposeDesc(record);
	if (disposeInputs) {
		if (first != NULL)
			AEDisposeDesc(first);
		if (second != NULL)
			AEDisposeDesc(second);
	}
	if (result != NULL && (err == noErr || (result != first && result != second)))
		*result = *record;
	return err;
}

OSErr CreateOffsetDescriptor(long theOffset, AEDesc* theDescriptor)
{
	if (theDescriptor == NULL)
		return paramErr;
	AEInitializeDesc(theDescriptor);
	// QUIRK: an offset that 32 bits cannot hold is cut to 32 bits without an error (black-box test on macOS
	// 10.14.4 and 26.7.3, tier 2). Test: tests/src/ae_create_descriptors.c
	SInt32 offset = (SInt32) theOffset;
	return AECreateDesc(typeSInt32, &offset, sizeof(offset), theDescriptor);
}

// A record that holds two descriptors, as comparison and range descriptors do
// QUIRK: a NULL operand is not refused; the record is made without its key. The comparison operator and the
// logical operator are enumerations, and logical terms need not be a list. Black-box test on macOS 10.14.4 and
// 26.7.3 (tier 2). Test: tests/src/ae_create_descriptors.c
static OSErr createPair(AEKeyword firstKey, AEDesc* first, AEKeyword secondKey, AEDesc* second,
	const DescType* comparisonOperator, DescType type, Boolean disposeInputs, AEDesc* result)
{
	OSErr err = paramErr;
	AEDesc record;
	AEInitializeDesc(&record);
	if (result != NULL) {
		err = AECreateList(NULL, 0, true, &record);
		if (err == noErr && comparisonOperator != NULL)
			err = AEPutParamPtr(&record, keyAECompOperator, typeEnumerated, comparisonOperator, sizeof(*comparisonOperator));
		if (err == noErr && first != NULL)
			err = AEPutParamDesc(&record, firstKey, first);
		if (err == noErr && second != NULL)
			err = AEPutParamDesc(&record, secondKey, second);
	}
	return finishParts(err, &record, type, first, second, disposeInputs, result);
}

OSErr CreateCompDescriptor(DescType comparisonOperator, AEDesc* operand1, AEDesc* operand2, Boolean disposeInputs,
	AEDesc* theDescriptor)
{
	return createPair(keyAEObject1, operand1, keyAEObject2, operand2, &comparisonOperator, typeCompDescriptor,
		disposeInputs, theDescriptor);
}

OSErr CreateRangeDescriptor(AEDesc* rangeStart, AEDesc* rangeStop, Boolean disposeInputs, AEDesc* theDescriptor)
{
	return createPair(keyAERangeStart, rangeStart, keyAERangeStop, rangeStop, NULL, typeRangeDescriptor,
		disposeInputs, theDescriptor);
}

OSErr CreateLogicalDescriptor(AEDescList* theLogicalTerms, DescType theLogicOperator, Boolean disposeInputs,
	AEDesc* theDescriptor)
{
	OSErr err = paramErr;
	AEDesc record;
	AEInitializeDesc(&record);
	if (theDescriptor != NULL) {
		err = AECreateList(NULL, 0, true, &record);
		if (err == noErr)
			err = AEPutParamPtr(&record, keyAELogicalOperator, typeEnumerated, &theLogicOperator, sizeof(theLogicOperator));
		if (err == noErr && theLogicalTerms != NULL)
			err = AEPutParamDesc(&record, keyAELogicalTerms, theLogicalTerms);
	}
	return finishParts(err, &record, typeLogicalDescriptor, theLogicalTerms, NULL, disposeInputs, theDescriptor);
}

// --- Resolution ---

// A specifier's four parts
typedef struct AESpecifier {
	DescType desiredClass;
	DescType keyForm;
	AEDesc container;
	AEDesc keyData;
} AESpecifier;

// A token and whether the resolution made it (and so disposes of it) or borrowed it from the context
typedef struct AEResolved {
	AEDesc token;
	DescType objectClass;
	Boolean owned;
} AEResolved;

static OSErr resolve(const AEDesc* desc, short flags, AEResolved* out);
static OSErr evaluateTest(const AEDesc* test, short flags, Boolean* result);

static void releaseResolved(AEResolved* resolved)
{
	if (resolved->owned)
		AEDisposeToken(&resolved->token);
}

static OSErr getCode(const AEDesc* record, AEKeyword keyword, DescType type, DescType* code)
{
	DescType actualType;
	Size actualSize;
	OSErr err = AEGetParamPtr(record, keyword, type, &actualType, code, sizeof(*code), &actualSize);
	if (err == noErr && actualSize != sizeof(*code))
		err = errAECoercionFail;
	return err;
}

static void disposeSpecifier(AESpecifier* specifier)
{
	AEDisposeDesc(&specifier->container);
	AEDisposeDesc(&specifier->keyData);
}

static OSErr readSpecifier(const AEDesc* desc, AESpecifier* specifier)
{
	AEInitializeDesc(&specifier->container);
	AEInitializeDesc(&specifier->keyData);
	if (desc->descriptorType != typeObjectSpecifier && !AECheckIsRecord(desc))
		return errAENotAnObjSpec;

	OSErr err = getCode(desc, keyAEDesiredClass, typeType, &specifier->desiredClass);
	if (err == noErr)
		err = getCode(desc, keyAEKeyForm, typeEnumerated, &specifier->keyForm);
	if (err == noErr)
		err = AEGetParamDesc(desc, keyAEContainer, typeWildCard, &specifier->container);
	if (err == noErr)
		err = AEGetParamDesc(desc, keyAEKeyData, typeWildCard, &specifier->keyData);
	if (err != noErr) {
		disposeSpecifier(specifier);
		return err == memFullErr ? err : errAENotAnObjSpec;
	}
	return noErr;
}

// Gives the error callback's descriptor the innermost specifier that failed
static void reportFailure(const AEDesc* specifier)
{
	OSLGetErrDescUPP getErrDesc = callbacks().getErrDesc;
	AEDesc* target = NULL;
	if (getErrDesc != NULL && _MixedModeCallableProc(getErrDesc)(&target) == noErr && target != NULL && target->descriptorType == typeNull)
		AEDuplicateDesc(specifier, target);
}

// Calls the accessor of the specifier's class for a resolved container
static OSErr accessInContainer(const AEResolved* container, DescType desiredClass, DescType keyForm, const AEDesc* keyData,
	AEDesc* token)
{
	// The specifiers inside a range name their container with typeCurrentContainer
	AEResolveContext context = currentContext();
	context.container = &container->token;
	context.containerClass = container->objectClass;
	void* previous = enterContext(&context);
	OSErr err = AECallObjectAccessor(desiredClass, &container->token, container->objectClass, keyForm, keyData, token);
	restoreContext(previous);
	return err;
}

// --- Tests ---

// An operand of a comparison: an object to resolve, or a value that is compared as it is
static OSErr resolveOperand(const AEDesc* comparison, AEKeyword keyword, short flags, AEResolved* operand)
{
	AEDesc desc;
	OSErr err = AEGetParamDesc(comparison, keyword, typeWildCard, &desc);
	if (err != noErr)
		return errAEBadTestKey;

	if (desc.descriptorType == typeObjectSpecifier || desc.descriptorType == typeObjectBeingExamined
		|| desc.descriptorType == typeCurrentContainer) {
		err = resolve(&desc, flags, operand);
		AEDisposeDesc(&desc);
		return err;
	}

	// A literal value is disposed of as a descriptor, not as a token
	operand->token = desc;
	operand->objectClass = desc.descriptorType;
	operand->owned = false;
	return noErr;
}

static void releaseOperand(const AEDesc* comparison, AEKeyword keyword, AEResolved* operand)
{
	AEDesc desc;
	if (AEGetParamDesc(comparison, keyword, typeWildCard, &desc) != noErr)
		return;
	if (desc.descriptorType == typeObjectSpecifier || desc.descriptorType == typeObjectBeingExamined
		|| desc.descriptorType == typeCurrentContainer)
		releaseResolved(operand);
	else
		AEDisposeDesc(&operand->token);
	AEDisposeDesc(&desc);
}

static OSErr evaluateComparison(const AEDesc* comparison, short flags, Boolean* result)
{
	OSLCompareUPP compare = callbacks().compare;
	if (compare == NULL)
		return errAEHandlerNotFound;

	DescType oper;
	if (getCode(comparison, keyAECompOperator, typeType, &oper) != noErr
		&& getCode(comparison, keyAECompOperator, typeEnumerated, &oper) != noErr)
		return errAEBadTestKey;

	AEResolved first, second;
	OSErr err = resolveOperand(comparison, keyAEObject1, flags, &first);
	if (err != noErr)
		return err;
	err = resolveOperand(comparison, keyAEObject2, flags, &second);
	if (err == noErr) {
		*result = false;
		err = _MixedModeCallableProc(compare)(oper, &first.token, &second.token, result);
		releaseOperand(comparison, keyAEObject2, &second);
	}
	releaseOperand(comparison, keyAEObject1, &first);
	return err;
}

static OSErr evaluateLogical(const AEDesc* logical, short flags, Boolean* result)
{
	DescType oper;
	if (getCode(logical, keyAELogicalOperator, typeEnumerated, &oper) != noErr)
		return errAENoSuchLogical;
	if (oper != kAEAND && oper != kAEOR && oper != kAENOT)
		return errAENoSuchLogical;

	AEDescList terms;
	if (AEGetParamDesc(logical, keyAELogicalTerms, typeAEList, &terms) != noErr)
		return errAEBadTestKey;

	long count = 0;
	OSErr err = AECountItems(&terms, &count);
	if (err == noErr && (count == 0 || (oper == kAENOT && count != 1)))
		err = errAEWrongNumberArgs;

	// AND and OR stop at the first term that decides them
	Boolean value = oper == kAEAND;
	for (long i = 1; err == noErr && i <= count; i++) {
		AEDesc term;
		AEKeyword keyword;
		err = AEGetNthDesc(&terms, i, typeWildCard, &keyword, &term);
		if (err != noErr)
			break;
		Boolean termValue = false;
		err = evaluateTest(&term, flags, &termValue);
		AEDisposeDesc(&term);
		if (err != noErr)
			break;
		if (oper == kAENOT) {
			value = !termValue;
		} else {
			value = termValue;
			if (termValue == (oper == kAEOR))
				break;
		}
	}
	AEDisposeDesc(&terms);
	*result = value;
	return err;
}

static OSErr evaluateTest(const AEDesc* test, short flags, Boolean* result)
{
	switch (test->descriptorType) {
		case typeCompDescriptor:
			return evaluateComparison(test, flags, result);
		case typeLogicalDescriptor:
			return evaluateLogical(test, flags, result);
		default:
			return errAEBadTestKey;
	}
}

// The position, from 1, that an index or ordinal other than kAEAll names among count objects
static OSErr positionForIndex(const AEDesc* index, long count, long* position)
{
	long wanted;
	if (index->descriptorType == typeAbsoluteOrdinal) {
		DescType ordinal;
		if (AEGetDescData(index, &ordinal, sizeof(ordinal)) != noErr)
			return errAENoSuchObject;
		switch (ordinal) {
			case kAEFirst: wanted = 1; break;
			case kAELast: wanted = count; break;
			case kAEMiddle: wanted = (count + 1) / 2; break;
			case kAEAny: wanted = count > 0 ? 1 + arc4random_uniform(count) : 0; break;
			default: return errAENoSuchObject;
		}
	} else {
		AEDesc number;
		SInt32 value;
		if (AECoerceDesc(index, typeSInt32, &number) != noErr)
			return errAECoercionFail;
		OSErr err = AEGetDescData(&number, &value, sizeof(value));
		AEDisposeDesc(&number);
		if (err != noErr)
			return err;
		wanted = value < 0 ? count + 1 + value : value;
	}
	if (wanted < 1 || wanted > count)
		return errAENoSuchObject;
	*position = wanted;
	return noErr;
}

static Boolean isAllOrdinal(const AEDesc* index)
{
	DescType ordinal;
	return index->descriptorType == typeAbsoluteOrdinal && AEGetDescData(index, &ordinal, sizeof(ordinal)) == noErr
		&& ordinal == kAEAll;
}

// The elements of the container that pass the test, narrowed to the index. The elements are collected in the
// application's mark token when it marks, and in a list of their tokens otherwise.
static OSErr filterElements(const AEResolved* container, DescType desiredClass, const AEDesc* test,
	const AEDesc* index, short flags, AEDesc* token)
{
	AEObjectCallbacks procs = callbacks();
	if (procs.count == NULL)
		return errAEHandlerNotFound;
	Boolean marking = (flags & kAEIDoMarking) != 0;
	if (marking && (procs.getMarkToken == NULL || procs.mark == NULL || procs.adjustMarks == NULL))
		return errAEHandlerNotFound;

	long count = 0;
	OSErr err = _MixedModeCallableProc(procs.count)(desiredClass, container->objectClass, &container->token, &count);
	if (err != noErr)
		return err;
	if (count < 0)
		return errAENegativeCount;

	AEDesc matches;
	AEInitializeDesc(&matches);
	if (marking)
		err = _MixedModeCallableProc(procs.getMarkToken)(&container->token, container->objectClass, &matches);
	else
		err = AECreateList(NULL, 0, false, &matches);
	if (err != noErr)
		return err;

	long matched = 0;
	for (long i = 1; err == noErr && i <= count; i++) {
		SInt32 position = (SInt32) i;
		AEDesc keyData, element;
		err = AECreateDesc(typeSInt32, &position, sizeof(position), &keyData);
		if (err != noErr)
			break;
		err = accessInContainer(container, desiredClass, formAbsolutePosition, &keyData, &element);
		AEDisposeDesc(&keyData);
		if (err != noErr)
			break;

		AEResolveContext context = currentContext();
		context.examined = &element;
		context.examinedClass = desiredClass;
		void* previous = enterContext(&context);
		Boolean passed = false;
		err = evaluateTest(test, flags, &passed);
		restoreContext(previous);

		Boolean kept = false;
		if (err == noErr && passed) {
			matched++;
			if (marking) {
				err = _MixedModeCallableProc(procs.mark)(&element, &matches, matched);
			} else {
				// The list takes over the element
				err = AEPutDesc(&matches, 0, &element);
				kept = err == noErr;
			}
		}
		if (kept)
			AEDisposeDesc(&element);
		else
			AEDisposeToken(&element);
	}

	if (err == noErr && !isAllOrdinal(index)) {
		long position = 0;
		err = positionForIndex(index, matched, &position);
		if (err == noErr && marking) {
			err = _MixedModeCallableProc(procs.adjustMarks)(position, position, &matches);
		} else if (err == noErr) {
			AEDesc chosen;
			AEKeyword keyword;
			err = AEGetNthDesc(&matches, position, typeWildCard, &keyword, &chosen);
			if (err == noErr) {
				for (long i = matched; i >= 1; i--) {
					AEDesc other;
					if (i != position && AEGetNthDesc(&matches, i, typeWildCard, &keyword, &other) == noErr)
						AEDisposeToken(&other);
				}
				AEDisposeDesc(&matches);
				matches = chosen;
			}
		}
	}

	if (err != noErr)
		AEDisposeToken(&matches);
	else
		*token = matches;
	return err;
}

// --- Whose clauses ---

static OSErr makeWhoseDescriptor(const AEDesc* index, const AEDesc* test, AEDesc* whose)
{
	OSErr err = AECreateList(NULL, 0, true, whose);
	if (err == noErr)
		err = AEPutParamDesc(whose, keyAEIndex, index);
	if (err == noErr)
		err = AEPutParamDesc(whose, keyAETest, test);
	if (err == noErr)
		whose->descriptorType = typeWhoseDescriptor;
	else
		AEDisposeDesc(whose);
	return err;
}

static OSErr resolveSpecifier(const AEDesc* desc, short flags, AEResolved* out)
{
	AESpecifier specifier;
	OSErr err = readSpecifier(desc, &specifier);
	if (err != noErr)
		return err;

	AEDesc index, test;
	AEInitializeDesc(&index);
	AEInitializeDesc(&test);
	Boolean filtered = false;

	if (specifier.keyForm == formTest) {
		DescType all = kAEAll;
		filtered = true;
		err = AECreateDesc(typeAbsoluteOrdinal, &all, sizeof(all), &index);
		if (err == noErr)
			err = AEDuplicateDesc(&specifier.keyData, &test);
	} else if (specifier.keyForm == formWhose) {
		filtered = true;
		err = AEGetParamDesc(&specifier.keyData, keyAEIndex, typeWildCard, &index);
		if (err == noErr)
			err = AEGetParamDesc(&specifier.keyData, keyAETest, typeWildCard, &test);
		if (err != noErr)
			err = errAEBadKeyForm;
	} else if (specifier.keyForm == formAbsolutePosition && specifier.container.descriptorType == typeObjectSpecifier) {
		// A position among the objects that pass a test ("the first word whose ...") is one whose clause
		AESpecifier inner;
		if (readSpecifier(&specifier.container, &inner) == noErr) {
			if (inner.keyForm == formTest && inner.desiredClass == specifier.desiredClass) {
				filtered = true;
				err = AEDuplicateDesc(&specifier.keyData, &index);
				if (err == noErr)
					err = AEDuplicateDesc(&inner.keyData, &test);
				AEDisposeDesc(&specifier.container);
				specifier.container = inner.container;
				AEInitializeDesc(&inner.container);
			}
			disposeSpecifier(&inner);
		}
	}

	AEResolved container;
	container.owned = false;
	if (err == noErr)
		err = resolve(&specifier.container, flags, &container);

	if (err == noErr) {
		AEInitializeDesc(&out->token);
		if (!filtered) {
			err = accessInContainer(&container, specifier.desiredClass, specifier.keyForm, &specifier.keyData, &out->token);
		} else if (flags & kAEIDoWhose) {
			// The application's accessor performs the test
			AEDesc whose;
			err = makeWhoseDescriptor(&index, &test, &whose);
			if (err == noErr) {
				err = accessInContainer(&container, specifier.desiredClass, formWhose, &whose, &out->token);
				AEDisposeDesc(&whose);
			}
		} else {
			err = filterElements(&container, specifier.desiredClass, &test, &index, flags, &out->token);
		}
		out->objectClass = specifier.desiredClass;
		out->owned = err == noErr;
		if (err != noErr)
			reportFailure(desc);
		releaseResolved(&container);
	}

	AEDisposeDesc(&index);
	AEDisposeDesc(&test);
	disposeSpecifier(&specifier);
	return err;
}

// Resolves a specifier, or whatever else may stand for a container
static OSErr resolve(const AEDesc* desc, short flags, AEResolved* out)
{
	AEResolveContext context = currentContext();
	const AEDesc* borrowed = NULL;

	AEInitializeDesc(&out->token);
	out->owned = false;
	switch (desc->descriptorType) {
		case typeNull:
			// The application's own container
			out->objectClass = typeNull;
			return noErr;
		case typeObjectBeingExamined:
			borrowed = context.examined;
			out->objectClass = context.examinedClass;
			break;
		case typeCurrentContainer:
			borrowed = context.container;
			out->objectClass = context.containerClass;
			break;
		case typeObjectSpecifier:
			return resolveSpecifier(desc, flags, out);
		default:
			if (AECheckIsRecord(desc))
				return resolveSpecifier(desc, flags, out);
			// A token that the caller already holds
			out->token = *desc;
			out->objectClass = desc->descriptorType;
			return noErr;
	}
	if (borrowed == NULL)
		return errAENoSuchObject;
	out->token = *borrowed;
	return noErr;
}

OSErr AEResolve(const AEDesc* objectSpecifier, short callbackFlags, AEDesc* theToken)
{
	if (objectSpecifier == NULL || theToken == NULL)
		return paramErr;
	AEInitializeDesc(theToken);
	if (objectSpecifier->descriptorType != typeObjectSpecifier && objectSpecifier->descriptorType != typeObjectBeingExamined
		&& objectSpecifier->descriptorType != typeCurrentContainer && objectSpecifier->descriptorType != typeNull
		&& !AECheckIsRecord(objectSpecifier))
		return errAENotAnObjSpec;

	AEResolved resolved;
	OSErr err = resolve(objectSpecifier, callbackFlags, &resolved);
	if (err != noErr)
		return err;
	// The caller owns the token it gets, so a borrowed one is copied
	if (!resolved.owned)
		return AEDuplicateDesc(&resolved.token, theToken);
	*theToken = resolved.token;
	return noErr;
}

// --- Universal procedure pointers ---

#define OSL_UPP(Name) \
	OSL##Name##UPP NewOSL##Name##UPP(OSL##Name##ProcPtr userRoutine) { return userRoutine; } \
	void DisposeOSL##Name##UPP(OSL##Name##UPP userUPP) { }

OSL_UPP(Accessor)
OSL_UPP(Compare)
OSL_UPP(Count)
OSL_UPP(DisposeToken)
OSL_UPP(GetMarkToken)
OSL_UPP(Mark)
OSL_UPP(AdjustMarks)
OSL_UPP(GetErrDesc)

OSErr InvokeOSLAccessorUPP(DescType desiredClass, const AEDesc* container, DescType containerClass, DescType form,
	const AEDesc* selectionData, AEDesc* value, SRefCon accessorRefcon, OSLAccessorUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(desiredClass, container, containerClass, form, selectionData, value, accessorRefcon);
}

OSErr InvokeOSLCompareUPP(DescType oper, const AEDesc* obj1, const AEDesc* obj2, Boolean* result, OSLCompareUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(oper, obj1, obj2, result);
}

OSErr InvokeOSLCountUPP(DescType desiredType, DescType containerClass, const AEDesc* container, long* result,
	OSLCountUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(desiredType, containerClass, container, result);
}

OSErr InvokeOSLDisposeTokenUPP(AEDesc* unneededToken, OSLDisposeTokenUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(unneededToken);
}

OSErr InvokeOSLGetMarkTokenUPP(const AEDesc* dContainerToken, DescType containerClass, AEDesc* result,
	OSLGetMarkTokenUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dContainerToken, containerClass, result);
}

OSErr InvokeOSLMarkUPP(const AEDesc* dToken, const AEDesc* markToken, long index, OSLMarkUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(dToken, markToken, index);
}

OSErr InvokeOSLAdjustMarksUPP(long newStart, long newStop, const AEDesc* markToken, OSLAdjustMarksUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(newStart, newStop, markToken);
}

OSErr InvokeOSLGetErrDescUPP(AEDesc** appDescPtr, OSLGetErrDescUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(appDescPtr);
}
