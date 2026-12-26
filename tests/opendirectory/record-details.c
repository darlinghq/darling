// Clean-room guest test for ODRecordCopyDetails attribute-set sentinels
// (kODAttributeTypeAllAttributes, kODAttributeTypeStandardOnly,
// kODAttributeTypeNativeOnly) on /Local/Default user and group records.
#include <CFOpenDirectory/CFOpenDirectory.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); fflush(stdout); failures++; } } while (0)

static bool hasSingleString(CFDictionaryRef dict, CFStringRef key, CFStringRef expected)
{
	if (dict == NULL)
		return false;
	CFTypeRef values = CFDictionaryGetValue(dict, key);
	if (values == NULL || CFGetTypeID(values) != CFArrayGetTypeID())
		return false;
	if (CFArrayGetCount(values) != 1)
		return false;
	CFTypeRef first = CFArrayGetValueAtIndex(values, 0);
	return first != NULL && CFGetTypeID(first) == CFStringGetTypeID() && CFEqual(first, expected);
}

struct prefixCheckContext
{
	CFStringRef prefix;
	bool allMatch;
};

static void checkKeyHasPrefix(const void* key, const void* value, void* rawContext)
{
	(void) value;
	struct prefixCheckContext* ctx = rawContext;
	if (key == NULL || CFGetTypeID(key) != CFStringGetTypeID()
		|| !CFStringHasPrefix((CFStringRef) key, ctx->prefix))
	{
		ctx->allMatch = false;
	}
}

static bool allKeysHavePrefix(CFDictionaryRef dict, CFStringRef prefix)
{
	if (dict == NULL)
		return false;
	struct prefixCheckContext ctx = { prefix, true };
	CFDictionaryApplyFunction(dict, checkKeyHasPrefix, &ctx);
	return ctx.allMatch;
}

struct stdCountContext
{
	CFIndex count;
	CFDictionaryRef other;
	bool allPresentAndEqual;
};

static void checkStdKeyPresent(const void* key, const void* value, void* rawContext)
{
	struct stdCountContext* ctx = rawContext;
	if (key == NULL || CFGetTypeID(key) != CFStringGetTypeID())
		return;
	if (!CFStringHasPrefix((CFStringRef) key, CFSTR("dsAttrTypeStandard:")))
		return;
	ctx->count++;
	CFTypeRef otherVal = CFDictionaryGetValue(ctx->other, key);
	if (otherVal == NULL || !CFEqual(otherVal, value))
		ctx->allPresentAndEqual = false;
}

static CFArrayRef makeArray1(CFTypeRef a)
{
	const void* items[] = { a };
	return CFArrayCreate(kCFAllocatorDefault, items, 1, &kCFTypeArrayCallBacks);
}

static CFArrayRef makeArray2(CFTypeRef a, CFTypeRef b)
{
	const void* items[] = { a, b };
	return CFArrayCreate(kCFAllocatorDefault, items, 2, &kCFTypeArrayCallBacks);
}

static void clearErr(CFErrorRef* err)
{
	if (*err != NULL)
	{
		CFRelease(*err);
		*err = NULL;
	}
}

int main(void)
{
	CFErrorRef err = NULL;
	ODSessionRef session = ODSessionCreate(kCFAllocatorDefault, NULL, &err);
	CHECK(session != NULL && err == NULL);
	clearErr(&err);
	if (session == NULL)
		return 1;

	ODNodeRef node = ODNodeCreateWithName(kCFAllocatorDefault, session, CFSTR("/Local/Default"), &err);
	CHECK(node != NULL && err == NULL);
	clearErr(&err);
	if (node == NULL)
	{
		CFRelease(session);
		return 1;
	}

	ODRecordRef root = ODNodeCopyRecord(node, kODRecordTypeUsers, CFSTR("root"), NULL, &err);
	CHECK(root != NULL && err == NULL);
	clearErr(&err);
	ODRecordRef wheel = ODNodeCopyRecord(node, kODRecordTypeGroups, CFSTR("wheel"), NULL, &err);
	CHECK(wheel != NULL && err == NULL);
	clearErr(&err);
	if (root == NULL || wheel == NULL)
	{
		if (root != NULL) CFRelease(root);
		if (wheel != NULL) CFRelease(wheel);
		CFRelease(node);
		CFRelease(session);
		return 1;
	}

	// 1. attributes == NULL on root
	CFDictionaryRef nullDict = ODRecordCopyDetails(root, NULL, &err);
	CHECK(nullDict != NULL && err == NULL);
	CHECK(nullDict != NULL && CFDictionaryGetCount(nullDict) >= 5);
	CHECK(hasSingleString(nullDict, kODAttributeTypeRecordName, CFSTR("root")));
	CHECK(hasSingleString(nullDict, kODAttributeTypeUniqueID, CFSTR("0")));
	CHECK(hasSingleString(nullDict, kODAttributeTypePrimaryGroupID, CFSTR("0")));
	CHECK(hasSingleString(nullDict, kODAttributeTypeRecordType, kODRecordTypeUsers));
	CHECK(hasSingleString(nullDict, kODAttributeTypeMetaNodeLocation, CFSTR("/Local/Default")));
	clearErr(&err);

	// 2. [kODAttributeTypeAllAttributes] on root equals NULL dict
	CFArrayRef allAttrs = makeArray1(kODAttributeTypeAllAttributes);
	CFDictionaryRef allDict = ODRecordCopyDetails(root, allAttrs, &err);
	CHECK(allDict != NULL && err == NULL);
	CHECK(nullDict != NULL && allDict != NULL && CFEqual(allDict, nullDict));
	CFRelease(allAttrs);
	if (allDict != NULL) CFRelease(allDict);
	clearErr(&err);

	// 3. [kODAttributeTypeStandardOnly] on root returns every dsAttrTypeStandard:* key
	CFArrayRef stdAttrs = makeArray1(kODAttributeTypeStandardOnly);
	CFDictionaryRef stdDict = ODRecordCopyDetails(root, stdAttrs, &err);
	CHECK(stdDict != NULL && err == NULL);
	CHECK(allKeysHavePrefix(stdDict, CFSTR("dsAttrTypeStandard:")));
	CHECK(hasSingleString(stdDict, kODAttributeTypeRecordName, CFSTR("root")));
	CHECK(hasSingleString(stdDict, kODAttributeTypeUniqueID, CFSTR("0")));
	if (nullDict != NULL && stdDict != NULL)
	{
		struct stdCountContext sctx = { 0, stdDict, true };
		CFDictionaryApplyFunction(nullDict, checkStdKeyPresent, &sctx);
		CHECK(sctx.allPresentAndEqual && CFDictionaryGetCount(stdDict) == sctx.count);
	}
	CFRelease(stdAttrs);
	clearErr(&err);

	// 4. [kODAttributeTypeNativeOnly] on root returns only dsAttrTypeNative:* keys.
	// Passwd/group records on master carry only dsAttrTypeStandard:* keys, so this
	// checks non-leakage; dsAttrTypeNative:* matching uses the symmetric prefix path.
	CFArrayRef natAttrs = makeArray1(kODAttributeTypeNativeOnly);
	CFDictionaryRef natDict = ODRecordCopyDetails(root, natAttrs, &err);
	CHECK(natDict != NULL && err == NULL);
	CHECK(natDict != NULL && CFDictionaryGetCount(natDict) == 0);
	CHECK(natDict != NULL && !CFDictionaryContainsKey(natDict, kODAttributeTypeRecordName));
	CHECK(natDict != NULL && !CFDictionaryContainsKey(natDict, kODAttributeTypeUniqueID));
	CFRelease(natAttrs);
	if (natDict != NULL) CFRelease(natDict);
	clearErr(&err);

	// 5. [kODAttributeTypeNativeOnly, kODAttributeTypeUniqueID] returns only UniqueID
	CFArrayRef natPlusUid = makeArray2(kODAttributeTypeNativeOnly, kODAttributeTypeUniqueID);
	CFDictionaryRef natPlusUidDict = ODRecordCopyDetails(root, natPlusUid, &err);
	CHECK(natPlusUidDict != NULL && err == NULL);
	CHECK(natPlusUidDict != NULL && CFDictionaryGetCount(natPlusUidDict) == 1);
	CHECK(hasSingleString(natPlusUidDict, kODAttributeTypeUniqueID, CFSTR("0")));
	CHECK(natPlusUidDict != NULL && !CFDictionaryContainsKey(natPlusUidDict, kODAttributeTypeRecordName));
	CHECK(natPlusUidDict != NULL && !CFDictionaryContainsKey(natPlusUidDict, kODAttributeTypeNativeOnly));
	CFRelease(natPlusUid);
	if (natPlusUidDict != NULL) CFRelease(natPlusUidDict);
	clearErr(&err);

	// 6. [kODAttributeTypeStandardOnly, kODAttributeTypeNativeOnly] equals stdDict on root
	CFArrayRef stdAndNat = makeArray2(kODAttributeTypeStandardOnly, kODAttributeTypeNativeOnly);
	CFDictionaryRef stdAndNatDict = ODRecordCopyDetails(root, stdAndNat, &err);
	CHECK(stdAndNatDict != NULL && err == NULL);
	CHECK(stdDict != NULL && stdAndNatDict != NULL && CFEqual(stdAndNatDict, stdDict));
	CFRelease(stdAndNat);
	if (stdAndNatDict != NULL) CFRelease(stdAndNatDict);
	clearErr(&err);

	// 7. [kODAttributeTypeAllAttributes, kODAttributeTypeRecordName] equals NULL dict
	CFArrayRef allAndName = makeArray2(kODAttributeTypeAllAttributes, kODAttributeTypeRecordName);
	CFDictionaryRef allAndNameDict = ODRecordCopyDetails(root, allAndName, &err);
	CHECK(allAndNameDict != NULL && err == NULL);
	CHECK(nullDict != NULL && allAndNameDict != NULL && CFEqual(allAndNameDict, nullDict));
	CFRelease(allAndName);
	if (allAndNameDict != NULL) CFRelease(allAndNameDict);
	clearErr(&err);

	// 8. Empty array [] returns count 0
	CFArrayRef emptyAttrs = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
	CFDictionaryRef emptyDict = ODRecordCopyDetails(root, emptyAttrs, &err);
	CHECK(emptyDict != NULL && err == NULL);
	CHECK(emptyDict != NULL && CFDictionaryGetCount(emptyDict) == 0);
	CFRelease(emptyAttrs);
	if (emptyDict != NULL) CFRelease(emptyDict);
	clearErr(&err);

	// 9. Explicit single key [kODAttributeTypeRecordName]
	CFArrayRef nameAttrs = makeArray1(kODAttributeTypeRecordName);
	CFDictionaryRef nameDict = ODRecordCopyDetails(root, nameAttrs, &err);
	CHECK(nameDict != NULL && err == NULL);
	CHECK(nameDict != NULL && CFDictionaryGetCount(nameDict) == 1);
	CHECK(hasSingleString(nameDict, kODAttributeTypeRecordName, CFSTR("root")));
	CFRelease(nameAttrs);
	if (nameDict != NULL) CFRelease(nameDict);
	clearErr(&err);

	// 10. Mixed non-string [CFNumber(42), kODAttributeTypeUniqueID]
	int fortyTwo = 42;
	CFNumberRef num = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &fortyTwo);
	CFArrayRef mixedAttrs = makeArray2(num, kODAttributeTypeUniqueID);
	CFDictionaryRef mixedDict = ODRecordCopyDetails(root, mixedAttrs, &err);
	CHECK(mixedDict != NULL && err == NULL);
	CHECK(mixedDict != NULL && CFDictionaryGetCount(mixedDict) == 1);
	CHECK(hasSingleString(mixedDict, kODAttributeTypeUniqueID, CFSTR("0")));
	CFRelease(mixedAttrs);
	CFRelease(num);
	if (mixedDict != NULL) CFRelease(mixedDict);
	clearErr(&err);

	// 11. Group record wheel: [kODAttributeTypeAllAttributes] equals NULL dict
	CFDictionaryRef wheelNull = ODRecordCopyDetails(wheel, NULL, &err);
	CHECK(wheelNull != NULL && err == NULL);
	clearErr(&err);
	CFArrayRef wheelAllAttrs = makeArray1(kODAttributeTypeAllAttributes);
	CFDictionaryRef wheelAll = ODRecordCopyDetails(wheel, wheelAllAttrs, &err);
	CHECK(wheelAll != NULL && err == NULL);
	CHECK(wheelNull != NULL && wheelAll != NULL && CFEqual(wheelAll, wheelNull));
	CHECK(hasSingleString(wheelAll, kODAttributeTypeRecordName, CFSTR("wheel")));
	CHECK(hasSingleString(wheelAll, kODAttributeTypePrimaryGroupID, CFSTR("0")));
	CFRelease(wheelAllAttrs);
	if (wheelAll != NULL) CFRelease(wheelAll);
	clearErr(&err);

	// 12. Group record wheel: [kODAttributeTypeStandardOnly]
	CFArrayRef wheelStdAttrs = makeArray1(kODAttributeTypeStandardOnly);
	CFDictionaryRef wheelStd = ODRecordCopyDetails(wheel, wheelStdAttrs, &err);
	CHECK(wheelStd != NULL && err == NULL);
	CHECK(allKeysHavePrefix(wheelStd, CFSTR("dsAttrTypeStandard:")));
	CHECK(hasSingleString(wheelStd, kODAttributeTypeRecordName, CFSTR("wheel")));
	CHECK(hasSingleString(wheelStd, kODAttributeTypePrimaryGroupID, CFSTR("0")));
	if (wheelNull != NULL && wheelStd != NULL)
	{
		struct stdCountContext wctx = { 0, wheelStd, true };
		CFDictionaryApplyFunction(wheelNull, checkStdKeyPresent, &wctx);
		CHECK(wctx.allPresentAndEqual && CFDictionaryGetCount(wheelStd) == wctx.count);
	}
	CFRelease(wheelStdAttrs);
	if (wheelStd != NULL) CFRelease(wheelStd);
	if (wheelNull != NULL) CFRelease(wheelNull);
	clearErr(&err);

	// 13. Additional sentinel combos: duplicate, reversed, mixed with AllAttributes
	CFArrayRef dupStd = makeArray2(kODAttributeTypeStandardOnly, kODAttributeTypeStandardOnly);
	CFDictionaryRef dupStdDict = ODRecordCopyDetails(root, dupStd, &err);
	CHECK(dupStdDict != NULL && err == NULL && stdDict != NULL && CFEqual(dupStdDict, stdDict));
	CFRelease(dupStd);
	if (dupStdDict != NULL) CFRelease(dupStdDict);
	clearErr(&err);

	CFArrayRef revStdNat = makeArray2(kODAttributeTypeNativeOnly, kODAttributeTypeStandardOnly);
	CFDictionaryRef revStdNatDict = ODRecordCopyDetails(root, revStdNat, &err);
	CHECK(revStdNatDict != NULL && err == NULL && stdDict != NULL && CFEqual(revStdNatDict, stdDict));
	CFRelease(revStdNat);
	if (revStdNatDict != NULL) CFRelease(revStdNatDict);
	clearErr(&err);

	CFArrayRef stdAndAll = makeArray2(kODAttributeTypeStandardOnly, kODAttributeTypeAllAttributes);
	CFDictionaryRef stdAndAllDict = ODRecordCopyDetails(root, stdAndAll, &err);
	CHECK(stdAndAllDict != NULL && err == NULL && nullDict != NULL && CFEqual(stdAndAllDict, nullDict));
	CFRelease(stdAndAll);
	if (stdAndAllDict != NULL) CFRelease(stdAndAllDict);
	clearErr(&err);

	// 14. NULL record sets parameter error + domain; subsequent valid call clears err
	CFDictionaryRef badRec = ODRecordCopyDetails(NULL, NULL, &err);
	CHECK(badRec == NULL && err != NULL
		&& CFErrorGetCode(err) == kODErrorRecordParameterError
		&& CFEqual(CFErrorGetDomain(err), kODErrorDomainFramework));
	if (badRec != NULL) CFRelease(badRec);
	CFErrorRef savedErr = err;
	CFDictionaryRef clearedDict = ODRecordCopyDetails(root, NULL, &err);
	CHECK(clearedDict != NULL && err == NULL);
	if (savedErr != NULL) CFRelease(savedErr);
	if (clearedDict != NULL) CFRelease(clearedDict);
	clearErr(&err);

	// 15. Invalid attributes argument (non-CFArray). Kept last because unpatched
	// origin/master lacks the CFArray type check and may crash here.
	CFDictionaryRef badAttrs = ODRecordCopyDetails(root, (CFArrayRef) CFSTR("not-an-array"), &err);
	CHECK(badAttrs == NULL && err != NULL
		&& CFErrorGetCode(err) == kODErrorRecordParameterError
		&& CFEqual(CFErrorGetDomain(err), kODErrorDomainFramework));
	if (badAttrs != NULL) CFRelease(badAttrs);
	clearErr(&err);

	if (stdDict != NULL) CFRelease(stdDict);
	if (nullDict != NULL) CFRelease(nullDict);
	CFRelease(wheel);
	CFRelease(root);
	CFRelease(node);
	CFRelease(session);

	if (failures == 0)
	{
		puts("PASS");
		return 0;
	}
	printf("FAILURES: %d\n", failures);
	return 1;
}
