// CFLAGS: -framework CoreServices
// AE: CreateOffsetDescriptor, CreateCompDescriptor, CreateLogicalDescriptor and CreateRangeDescriptor. Contract:
// Inside Macintosh: Interapplication Communication ch. 6 (descriptor types and keywords, disposeInputs).
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AEDesc number(SInt32 value)
{
	AEDesc result;
	CHECK(AECreateDesc(typeSInt32, &value, sizeof(value), &result) == noErr);
	return result;
}

// The parameter has exactly this type and this four byte value
static int paramIs(const AEDesc* record, AEKeyword keyword, DescType type, SInt32 expected)
{
	AEDesc desc;
	SInt32 value = 0;
	if (AEGetParamDesc(record, keyword, typeWildCard, &desc) != noErr)
		return 0;
	int ok = desc.descriptorType == type && AEGetDescDataSize(&desc) == sizeof(value)
		&& AEGetDescData(&desc, &value, sizeof(value)) == noErr && value == expected;
	AEDisposeDesc(&desc);
	return ok;
}

static long items(const AEDesc* desc)
{
	long count = -1;
	CHECK(AECountItems(desc, &count) == noErr);
	return count;
}

int main(void)
{
	AEDesc offset, comparison, range, logical;

	CHECK(CreateOffsetDescriptor(-2, &offset) == noErr);
	CHECK(offset.descriptorType == typeSInt32);
	SInt32 value = 0;
	CHECK(AEGetDescData(&offset, &value, sizeof(value)) == noErr && value == -2);
	AEDisposeDesc(&offset);

	// inputs that are kept stay usable, and the result does not share them
	AEDesc first = number(1), second = number(2);
	CHECK(CreateCompDescriptor(kAEEquals, &first, &second, false, &comparison) == noErr);
	CHECK(first.descriptorType == typeSInt32 && second.descriptorType == typeSInt32);
	AEDisposeDesc(&first);
	AEDisposeDesc(&second);
	CHECK(comparison.descriptorType == typeCompDescriptor && items(&comparison) == 3);
	CHECK(paramIs(&comparison, keyAECompOperator, typeType, kAEEquals));
	CHECK(paramIs(&comparison, keyAEObject1, typeSInt32, 1));
	CHECK(paramIs(&comparison, keyAEObject2, typeSInt32, 2));

	first = number(3);
	second = number(4);
	CHECK(CreateRangeDescriptor(&first, &second, true, &range) == noErr);
	CHECK(first.descriptorType == typeNull && second.descriptorType == typeNull);
	CHECK(range.descriptorType == typeRangeDescriptor && items(&range) == 2);
	CHECK(paramIs(&range, keyAERangeStart, typeSInt32, 3));
	CHECK(paramIs(&range, keyAERangeStop, typeSInt32, 4));
	AEDisposeDesc(&range);

	AEDesc terms;
	CHECK(AECreateList(NULL, 0, false, &terms) == noErr);
	CHECK(AEPutDesc(&terms, 0, &comparison) == noErr);
	CHECK(CreateLogicalDescriptor(&terms, kAENOT, false, &logical) == noErr);
	CHECK(items(&terms) == 1);
	CHECK(logical.descriptorType == typeLogicalDescriptor && items(&logical) == 2);
	CHECK(paramIs(&logical, keyAELogicalOperator, typeEnumerated, kAENOT));
	AEDesc held;
	CHECK(AEGetParamDesc(&logical, keyAELogicalTerms, typeWildCard, &held) == noErr);
	CHECK(held.descriptorType == typeAEList && items(&held) == 1);
	AEDisposeDesc(&held);
	AEDisposeDesc(&logical);
	CHECK(CreateLogicalDescriptor(&terms, kAEAND, true, &logical) == noErr);
	CHECK(terms.descriptorType == typeNull);
	AEDisposeDesc(&logical);
	AEDisposeDesc(&comparison);

	// a missing operand is refused, and disposeInputs still takes the other one
	first = number(5);
	CHECK(CreateRangeDescriptor(&first, NULL, true, &range) == paramErr);
	CHECK(first.descriptorType == typeNull && range.descriptorType == typeNull);

	// missing arguments
	first = number(6);
	second = number(7);
	CHECK(CreateOffsetDescriptor(1, NULL) == paramErr);
	CHECK(CreateCompDescriptor(kAEEquals, NULL, &second, false, &comparison) == paramErr);
	CHECK(CreateCompDescriptor(kAEEquals, &first, NULL, false, &comparison) == paramErr);
	CHECK(CreateCompDescriptor(kAEEquals, &first, &second, false, NULL) == paramErr);
	CHECK(CreateRangeDescriptor(&first, &second, false, NULL) == paramErr);
	CHECK(CreateLogicalDescriptor(NULL, kAEAND, false, &logical) == paramErr && logical.descriptorType == typeNull);
	CHECK(first.descriptorType == typeSInt32 && second.descriptorType == typeSInt32);
	CHECK(CreateCompDescriptor(kAEEquals, &first, &second, true, NULL) == paramErr);
	CHECK(first.descriptorType == typeNull && second.descriptorType == typeNull);

	// the result may be one of the inputs
	first = number(8);
	second = number(9);
	CHECK(CreateRangeDescriptor(&first, &second, true, &first) == noErr);
	CHECK(first.descriptorType == typeRangeDescriptor && second.descriptorType == typeNull);
	CHECK(paramIs(&first, keyAERangeStart, typeSInt32, 8) && paramIs(&first, keyAERangeStop, typeSInt32, 9));
	AEDisposeDesc(&first);
	CHECK(AECreateList(NULL, 0, false, &terms) == noErr);
	CHECK(CreateLogicalDescriptor(&terms, kAEOR, true, &terms) == noErr);
	CHECK(terms.descriptorType == typeLogicalDescriptor && items(&terms) == 2);
	AEDisposeDesc(&terms);

	// logical terms that are not a list
	first = number(10);
	CHECK(CreateLogicalDescriptor(&first, kAEAND, false, &logical) == errAEWrongDataType);
	CHECK(logical.descriptorType == typeNull && first.descriptorType == typeSInt32);
	CHECK(CreateLogicalDescriptor(&first, kAEAND, false, &first) == errAEWrongDataType);
	CHECK(first.descriptorType == typeSInt32);
	AEDisposeDesc(&first);

#if __LP64__
	// an offset that 32 bits cannot hold
	CHECK(CreateOffsetDescriptor(0x80000000L, &offset) == paramErr && offset.descriptorType == typeNull);
#endif

	printf("%s\n", g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
