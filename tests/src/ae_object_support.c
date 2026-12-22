// Copyright (C) 2026 Lubos Dolezel
//
// AE: the Object Support Library on a small object model of documents that contain named paragraphs. Contract: Apple
// Event Manager Reference (AEResolve, AEInstallObjectAccessor, AESetObjectCallbacks, AEDisposeToken), Inside
// Macintosh: Interapplication Communication ch. 6.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define cDoc 'docu'
#define cPara 'cpar'
#define cProperty 'prop'
#define pName 'pnam'
#define typeDocToken 'tdoc'
#define typeParaToken 'tpar'

typedef struct { SInt32 doc, para; } ParaToken;

static const char* const g_docNames[] = { "A", "B" };
static const char* const g_paraNames[2][4] = { { "w", "x", "y", "x" }, { "z" } };
static const long g_paraCounts[2] = { 4, 1 };

static long g_disposed;

static long elementCount(DescType desiredClass, const AEDesc* container)
{
	SInt32 doc;
	if (desiredClass == cDoc)
		return 2;
	if (AEGetDescData(container, &doc, sizeof(doc)) != noErr)
		return 0;
	return g_paraCounts[doc];
}

static OSErr makeToken(DescType desiredClass, SInt32 doc, SInt32 para, AEDesc* token)
{
	if (desiredClass == cDoc)
		return AECreateDesc(typeDocToken, &doc, sizeof(doc), token);
	ParaToken value = { doc, para };
	return AECreateDesc(typeParaToken, &value, sizeof(value), token);
}

// Serves the documents of the application and the paragraphs of a document
static OSErr elementAccessor(DescType desiredClass, const AEDesc* container, DescType containerClass, DescType form,
	const AEDesc* keyData, AEDesc* value, SRefCon refcon)
{
	SInt32 doc = 0;
	if (desiredClass == cPara)
		CHECK(containerClass == cDoc && AEGetDescData(container, &doc, sizeof(doc)) == noErr);
	else
		CHECK(containerClass == typeNull && container->descriptorType == typeNull);
	long count = elementCount(desiredClass, container);
	long position = 0;

	if (form == formAbsolutePosition && keyData->descriptorType == typeAbsoluteOrdinal) {
		DescType ordinal = 0;
		AEGetDescData(keyData, &ordinal, sizeof(ordinal));
		if (ordinal == kAEAll) {
			OSErr err = AECreateList(NULL, 0, false, value);
			for (long i = 0; err == noErr && i < count; i++) {
				AEDesc token;
				err = makeToken(desiredClass, desiredClass == cDoc ? i : doc, i, &token);
				if (err == noErr)
					err = AEPutDesc(value, 0, &token);
				AEDisposeDesc(&token);
			}
			return err;
		}
		position = ordinal == kAEFirst ? 1 : ordinal == kAELast ? count : 0;
	} else if (form == formAbsolutePosition) {
		SInt32 index = 0;
		AEGetDescData(keyData, &index, sizeof(index));
		position = index < 0 ? count + 1 + index : index;
	} else if (form == formName) {
		char name[8] = "";
		AEGetDescData(keyData, name, sizeof(name) - 1);
		for (long i = 0; i < count; i++)
			if (strcmp(name, desiredClass == cDoc ? g_docNames[i] : g_paraNames[doc][i]) == 0) {
				position = i + 1;
				break;
			}
	} else {
		return errAEBadKeyForm;
	}

	if (position < 1 || position > count)
		return errAENoSuchObject;
	return makeToken(desiredClass, desiredClass == cDoc ? position - 1 : doc, position - 1, value);
}

// The name property of a paragraph: the token is the text itself
static OSErr nameAccessor(DescType desiredClass, const AEDesc* container, DescType containerClass, DescType form,
	const AEDesc* keyData, AEDesc* value, SRefCon refcon)
{
	ParaToken para;
	CHECK(form == formPropertyID && containerClass == cPara);
	if (AEGetDescData(container, &para, sizeof(para)) != noErr)
		return errAENoSuchObject;
	const char* name = g_paraNames[para.doc][para.para];
	return AECreateDesc(typeChar, name, strlen(name), value);
}

static OSErr countProc(DescType desiredType, DescType containerClass, const AEDesc* container, long* result)
{
	*result = elementCount(desiredType, container);
	return noErr;
}

static OSErr compareProc(DescType oper, const AEDesc* obj1, const AEDesc* obj2, Boolean* result)
{
	char first[8] = "", second[8] = "";
	if (oper != kAEEquals)
		return errAEEventNotHandled;
	AEGetDescData(obj1, first, sizeof(first) - 1);
	AEGetDescData(obj2, second, sizeof(second) - 1);
	*result = strcmp(first, second) == 0;
	return noErr;
}

static OSErr disposeProc(AEDesc* token)
{
	g_disposed++;
	return AEDisposeDesc(token);
}

// --- Specifiers ---

// Takes over container and keyData
static AEDesc specifier(DescType desiredClass, AEDesc container, DescType form, AEDesc keyData)
{
	AEDesc result;
	CHECK(CreateObjSpecifier(desiredClass, &container, form, &keyData, true, &result) == noErr);
	return result;
}

static AEDesc desc(DescType type, const void* data, Size size)
{
	AEDesc result;
	CHECK(AECreateDesc(type, data, size, &result) == noErr);
	return result;
}

static AEDesc root(void)
{
	return desc(typeNull, NULL, 0);
}

static AEDesc number(SInt32 value)
{
	return desc(typeSInt32, &value, sizeof(value));
}

static AEDesc ordinal(DescType value)
{
	return desc(typeAbsoluteOrdinal, &value, sizeof(value));
}

static AEDesc text(const char* value)
{
	return desc(typeChar, value, strlen(value));
}

static AEDesc docNamed(const char* name)
{
	return specifier(cDoc, root(), formName, text(name));
}

// name of the object being examined = value
static AEDesc nameEquals(const char* value)
{
	DescType property = pName, equals = kAEEquals;
	AEDesc test;
	AEDesc operand = specifier(cProperty, desc(typeObjectBeingExamined, NULL, 0), formPropertyID,
		desc(typeType, &property, sizeof(property)));
	AEDesc literal = text(value);
	CHECK(AECreateList(NULL, 0, true, &test) == noErr);
	CHECK(AEPutParamPtr(&test, keyAECompOperator, typeType, &equals, sizeof(equals)) == noErr);
	CHECK(AEPutParamDesc(&test, keyAEObject1, &operand) == noErr);
	CHECK(AEPutParamDesc(&test, keyAEObject2, &literal) == noErr);
	test.descriptorType = typeCompDescriptor;
	AEDisposeDesc(&operand);
	AEDisposeDesc(&literal);
	return test;
}

// Takes over first
static AEDesc logical(DescType oper, AEDesc first, const AEDesc* second)
{
	AEDesc result, terms;
	CHECK(AECreateList(NULL, 0, false, &terms) == noErr);
	CHECK(AEPutDesc(&terms, 0, &first) == noErr);
	if (second != NULL)
		CHECK(AEPutDesc(&terms, 0, second) == noErr);
	CHECK(AECreateList(NULL, 0, true, &result) == noErr);
	CHECK(AEPutParamPtr(&result, keyAELogicalOperator, typeEnumerated, &oper, sizeof(oper)) == noErr);
	CHECK(AEPutParamDesc(&result, keyAELogicalTerms, &terms) == noErr);
	result.descriptorType = typeLogicalDescriptor;
	AEDisposeDesc(&terms);
	AEDisposeDesc(&first);
	return result;
}

// --- Checks ---

static int isPara(const AEDesc* token, SInt32 doc, SInt32 para)
{
	ParaToken value;
	return token->descriptorType == typeParaToken && AEGetDescData(token, &value, sizeof(value)) == noErr
		&& value.doc == doc && value.para == para;
}

// Resolves and disposes of the specifier; the token must be the list of these paragraphs of document 0
static void checkList(AEDesc spec, long expected, const SInt32* paragraphs)
{
	AEDesc token;
	long count = -1;
	CHECK(AEResolve(&spec, kAEIDoMinimum, &token) == noErr);
	CHECK(token.descriptorType == typeAEList && AECountItems(&token, &count) == noErr && count == expected);
	for (long i = 0; i < count && i < expected; i++) {
		AEDesc item;
		AEKeyword keyword;
		CHECK(AEGetNthDesc(&token, i + 1, typeWildCard, &keyword, &item) == noErr && isPara(&item, 0, paragraphs[i]));
		AEDisposeDesc(&item);
	}
	AEDisposeToken(&token);
	AEDisposeDesc(&spec);
}

static void checkPara(AEDesc spec, SInt32 doc, SInt32 para)
{
	AEDesc token;
	CHECK(AEResolve(&spec, kAEIDoMinimum, &token) == noErr && isPara(&token, doc, para));
	AEDisposeToken(&token);
	AEDisposeDesc(&spec);
}

static void checkError(AEDesc spec, OSErr expected)
{
	AEDesc token;
	CHECK(AEResolve(&spec, kAEIDoMinimum, &token) == expected && token.descriptorType == typeNull);
	AEDisposeDesc(&spec);
}

// A range of paragraphs: the accessor resolves both ends, whose container is the current one
static OSErr rangeAccessor(DescType desiredClass, const AEDesc* container, DescType containerClass, DescType form,
	const AEDesc* keyData, AEDesc* value, SRefCon refcon)
{
	if (form != formRange)
		return elementAccessor(desiredClass, container, containerClass, form, keyData, value, refcon);

	ParaToken ends[2] = { { 0, 0 }, { 0, -1 } };
	const AEKeyword keys[2] = { keyAERangeStart, keyAERangeStop };
	for (int i = 0; i < 2; i++) {
		AEDesc end, token;
		OSErr err = AEGetParamDesc(keyData, keys[i], typeWildCard, &end);
		if (err != noErr)
			return err;
		err = AEResolve(&end, kAEIDoMinimum, &token);
		AEDisposeDesc(&end);
		if (err != noErr)
			return err;
		AEGetDescData(&token, &ends[i], sizeof(ends[i]));
		AEDisposeToken(&token);
	}
	OSErr err = AECreateList(NULL, 0, false, value);
	for (SInt32 i = ends[0].para; err == noErr && i <= ends[1].para; i++) {
		AEDesc token;
		err = makeToken(cPara, ends[0].doc, i, &token);
		if (err == noErr)
			err = AEPutDesc(value, 0, &token);
		AEDisposeDesc(&token);
	}
	return err;
}

static AEDesc paragraphRange(SInt32 first, SInt32 last)
{
	AEDesc range;
	AEDesc start = specifier(cPara, desc(typeCurrentContainer, NULL, 0), formAbsolutePosition, number(first));
	AEDesc stop = specifier(cPara, desc(typeCurrentContainer, NULL, 0), formAbsolutePosition, number(last));
	CHECK(AECreateList(NULL, 0, true, &range) == noErr);
	CHECK(AEPutParamDesc(&range, keyAERangeStart, &start) == noErr);
	CHECK(AEPutParamDesc(&range, keyAERangeStop, &stop) == noErr);
	range.descriptorType = typeRangeDescriptor;
	AEDisposeDesc(&start);
	AEDisposeDesc(&stop);
	return range;
}

int main(void)
{
	OSLAccessorUPP accessor = NULL;
	SRefCon refcon = 0;
	AEDesc token;

	CHECK(AEObjectInit() == noErr);
	CHECK(AESetObjectCallbacks(compareProc, countProc, disposeProc, NULL, NULL, NULL, NULL) == noErr);
	CHECK(AEInstallObjectAccessor(cDoc, typeNull, elementAccessor, (SRefCon) 1, false) == noErr);
	CHECK(AEInstallObjectAccessor(cPara, typeWildCard, rangeAccessor, (SRefCon) 2, false) == noErr);
	CHECK(AEInstallObjectAccessor(cProperty, typeParaToken, nameAccessor, (SRefCon) 3, false) == noErr);
	CHECK(AEGetObjectAccessor(cPara, typeWildCard, &accessor, &refcon, false) == noErr
		&& accessor == rangeAccessor && refcon == (SRefCon) 2);
	CHECK(AEGetObjectAccessor(cPara, typeDocToken, &accessor, &refcon, false) == errAEAccessorNotFound);

	// paragraph 2 of document "A"; the tokens of the document and of the paragraph are disposed of
	g_disposed = 0;
	checkPara(specifier(cPara, docNamed("A"), formAbsolutePosition, number(2)), 0, 1);
	CHECK(g_disposed == 2);
	// paragraph -1 of document "A", paragraph "z" of document 2
	checkPara(specifier(cPara, docNamed("A"), formAbsolutePosition, number(-1)), 0, 3);
	checkPara(specifier(cPara, specifier(cDoc, root(), formAbsolutePosition, number(2)), formName, text("z")), 1, 0);
	// every paragraph of document 1
	const SInt32 all[] = { 0, 1, 2, 3 };
	checkList(specifier(cPara, specifier(cDoc, root(), formAbsolutePosition, number(1)), formAbsolutePosition,
		ordinal(kAEAll)), 4, all);
	// paragraphs 2 thru 3 of document "A"
	checkList(specifier(cPara, docNamed("A"), formRange, paragraphRange(2, 3)), 2, all + 1);

	// every paragraph of document "A" whose name = "x"
	const SInt32 named[] = { 1, 3 };
	checkList(specifier(cPara, docNamed("A"), formTest, nameEquals("x")), 2, named);
	// the last and the third such paragraph
	checkPara(specifier(cPara, specifier(cPara, docNamed("A"), formTest, nameEquals("x")), formAbsolutePosition,
		ordinal(kAELast)), 0, 3);
	checkError(specifier(cPara, specifier(cPara, docNamed("A"), formTest, nameEquals("x")), formAbsolutePosition,
		number(3)), errAENoSuchObject);
	// name = "w" or name = "y"; not name = "x"; name = "w" and name = "x"
	const SInt32 either[] = { 0, 2 };
	AEDesc y = nameEquals("y");
	checkList(specifier(cPara, docNamed("A"), formTest, logical(kAEOR, nameEquals("w"), &y)), 2, either);
	AEDisposeDesc(&y);
	checkList(specifier(cPara, docNamed("A"), formTest, logical(kAENOT, nameEquals("x"), NULL)), 2, either);
	AEDesc x = nameEquals("x");
	checkList(specifier(cPara, docNamed("A"), formTest, logical(kAEAND, nameEquals("w"), &x)), 0, NULL);
	AEDisposeDesc(&x);

	// errors
	checkError(specifier(cDoc, root(), formName, text("C")), errAENoSuchObject);
	checkError(specifier(cPara, docNamed("A"), formAbsolutePosition, number(5)), errAENoSuchObject);
	checkError(specifier('nope', root(), formAbsolutePosition, number(1)), errAEAccessorNotFound);
	checkError(number(1), errAENotAnObjSpec);

	// the system table serves what the application's does not have
	AEDesc null = root(), one = number(1);
	CHECK(AEInstallObjectAccessor(cDoc, typeNull, elementAccessor, (SRefCon) 4, true) == noErr);
	CHECK(AERemoveObjectAccessor(cDoc, typeNull, elementAccessor, false) == noErr);
	CHECK(AECallObjectAccessor(cDoc, &null, typeNull, formAbsolutePosition, &one, &token) == noErr
		&& token.descriptorType == typeDocToken);
	AEDisposeToken(&token);
	CHECK(AERemoveObjectAccessor(cDoc, typeNull, elementAccessor, true) == noErr);
	CHECK(AECallObjectAccessor(cDoc, &null, typeNull, formAbsolutePosition, &one, &token) == errAEAccessorNotFound);
	AEDisposeDesc(&null);
	AEDisposeDesc(&one);

	printf("%s\n", g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
