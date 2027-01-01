// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static Boolean item_at(UInt32 index, void* data, void* refcon, CFStringRef* result, UCTypeSelectOptions* options)
{
	*result = ((CFStringRef*) data)[index];
	*options = 0;
	return true;
}

int main(void)
{
	TextEncoding utf8 = CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF8Format);
	CHECK(ResolveDefaultTextEncoding(utf8) == utf8);
	ByteCount length = 0;
	UInt8 name[256];
	CHECK(GetTextEncodingName(utf8, kTextEncodingFullName, 0, utf8, sizeof(name), &length, NULL, NULL, name) == noErr && length);
	CHECK(GetTextEncodingName(utf8, kTextEncodingFullName, 0, utf8, 1, &length, NULL, NULL, name) == noErr && length == 1);
	CHECK(GetTextEncodingName(utf8, kTextEncodingVariantName, 0, utf8, sizeof(name), &length, NULL, NULL, name) == noErr && !length);
	TextEncoding nearest, alternate;
	CHECK(NearestMacTextEncodings(kTextEncodingMacRoman, &nearest, &alternate) == noErr && GetTextEncodingBase(nearest) == kTextEncodingMacRoman);
	CHECK(GetTextEncodingVariant(nearest) == kMacRomanEuroSignVariant && alternate == kTextEncodingUnknown);
	CHECK(NearestMacTextEncodings(utf8, &nearest, &alternate) == paramErr && nearest == kTextEncodingUnknown);
	UniChar character = '5';
	UCCharPropertyValue value = 0;
	CHECK(UCGetCharProperty(&character, 1, kUCCharPropTypeDecimalDigitValue, &value) == noErr && value == 5);
	CHECK(UCGetCharProperty(&character, 0, kUCCharPropTypeDecimalDigitValue, &value) != noErr);

	CFStringRef label = NULL;
	SInt32 mib = -1;
	CHECK(TECCopyTextEncodingInternetNameAndMIB(utf8, kTECInternetNameStrictUsageMask, &label, &mib) == noErr && label && mib == 106);
	TextEncoding found = 0;
	CHECK(TECGetTextEncodingFromInternetNameOrMIB(&found, kTECInternetNameStrictUsageMask, label, mib) == noErr && found == utf8);
	CHECK(TECGetTextEncodingFromInternetNameOrMIB(&found, kTECInternetNameStrictUsageMask, NULL, kTEC_MIBEnumDontCare) != noErr);
	CFRelease(label);
	TECObjectRef converter;
	CHECK(TECCreateConverter(&converter, utf8, kTextEncodingUS_ASCII) == noErr);
	CHECK(TECSetBasicOptions(converter, kTECDisableFallbacksMask) == noErr);
	CHECK(TECDisposeConverter(converter) == noErr);

#if !__LP64__
	ItemCount count = 0;
	TECConversionInfo conversion;
	CHECK(TECCountDirectTextEncodingConversions(&count) == noErr && count > 0);
	CHECK(TECGetDirectTextEncodingConversions(&conversion, 1, &count) == noErr && count == 1);
	CHECK(TECCountSubTextEncodings(kTextEncodingISO_2022_JP, &count) == noErr && count >= 1);
	CHECK(TECGetSubTextEncodings(kTextEncodingISO_2022_JP, &found, 1, &count) == noErr && count == 1);
	const TextEncoding path[] = {utf8, kTextEncodingMacRoman, kTextEncodingISOLatin1};
	CHECK(TECCreateConverterFromPath(&converter, path, 3) == noErr);
	Handle encodings = NULL;
	CHECK(TECGetEncodingList(converter, &count, &encodings) == noErr && count == 3);
	DisposeHandle(encodings);
	const UInt8 text[] = {0xC3, 0xA9};
	UInt8 output[64];
	ByteCount read = 0, written = 0;
	CHECK(TECConvertText(converter, text, sizeof(text), &read, output, sizeof(output), &written) == noErr);
	CHECK(read == sizeof(text) && written == 1 && output[0] == 0xE9);
	CHECK(TECFlushText(converter, output, sizeof(output), &written) == noErr);
	// Without room nothing is written; the text is still there for the next call.
	CHECK(TECConvertText(converter, text, sizeof(text), &read, NULL, 0, &written) == kTECOutputBufferFullStatus);
	CHECK(read == 0 && written == 0);
	CHECK(TECDisposeConverter(converter) == noErr);

	const TextEncoding outputs[] = {kTextEncodingUS_ASCII, kTextEncodingMacRoman};
	CHECK(TECCreateOneToManyConverter(&converter, utf8, 2, outputs) == noErr);
	TextEncodingRun runs[4];
	// A character that the first encoding lacks starts a run in the second.
	const UInt8 mixed[] = {'a', 0xC3, 0xA9};
	CHECK(TECConvertTextToMultipleEncodings(converter, mixed, sizeof(mixed), &read, output, sizeof(output),
		&written, runs, 4, &count) == noErr && read == 3 && written == 2 && output[0] == 'a' && output[1] == 0x8E);
	CHECK(count == 2 && runs[0].offset == 0 && runs[1].offset == 1);
	CHECK(GetTextEncodingBase(runs[0].textEncoding) == kTextEncodingUS_ASCII);
	CHECK(GetTextEncodingBase(runs[1].textEncoding) == kTextEncodingMacRoman);
	CHECK(TECClearConverterContextInfo(converter) == noErr);
	CHECK(TECConvertTextToMultipleEncodings(converter, (const UInt8*) "abc", 3, &read, output, sizeof(output),
		&written, runs, 4, &count) == noErr && read == 3 && written == 3 && count >= 1);
	CHECK(TECFlushMultipleEncodings(converter, output, sizeof(output), &written, runs, 4, &count) == noErr);
	CHECK(TECDisposeConverter(converter) == noErr);

#endif
	// Malformed input is not stopped at by options that only govern the mapping.
	const UInt8 malformed[] = {'A', 0xFF, 'B'};
	UInt8 mapped[16];
	ByteCount used = 0, produced = 0;
	CHECK(TECCreateConverter(&converter, utf8, kTextEncodingUS_ASCII) == noErr);
	CHECK(TECSetBasicOptions(converter, 0) == noErr);
	CHECK(TECConvertText(converter, malformed, sizeof(malformed), &used, mapped, sizeof(mapped), &produced) == noErr);
	CHECK(used == 3 && produced == 3 && mapped[0] == 'A' && mapped[2] == 'B');
	CHECK(TECDisposeConverter(converter) == noErr);

	// A version of the standard is Unicode for names, normalization and sniffing too.
	TextEncoding version = CreateTextEncoding(kTextEncodingUnicodeV2_0, 0, kUnicodeUTF8Format);
	CHECK(TECCopyTextEncodingInternetNameAndMIB(version, kTECInternetNameStrictUsageMask, &label, &mib) == noErr && mib == 106);
	CFRelease(label);
	const UInt8 composed[] = {0xC3, 0xA9};
	ByteCount flushed = 0;
	CHECK(TECCreateConverter(&converter, utf8,
		CreateTextEncoding(kTextEncodingUnicodeV2_0, kUnicodeNormalizationFormD, kUnicodeUTF8Format)) == noErr);
	CHECK(TECConvertText(converter, composed, sizeof(composed), &used, mapped, sizeof(mapped), &produced) == noErr);
	CHECK(TECFlushText(converter, mapped + produced, sizeof(mapped) - produced, &flushed) == noErr);
	CHECK(produced + flushed == 3 && memcmp(mapped, "e\xCC\x81", 3) == 0);
	CHECK(TECDisposeConverter(converter) == noErr);
	TECSnifferObjectRef versionSniffer;
	CHECK(TECCreateSniffer(&versionSniffer, &version, 1) == noErr);
	CHECK(TECDisposeSniffer(versionSniffer) == noErr);

	UCTypeSelectRef selector;
	Boolean changed = false;
	CHECK(UCTypeSelectCreateSelector(0, 0, 0, &selector) == noErr);
	CHECK(UCTypeSelectAddKeyToSelector(selector, CFSTR("a"), 1.0, &changed) == noErr && changed);
	UCTypeSelectCompareResult comparison;
	CHECK(UCTypeSelectCompare(selector, CFSTR("a"), &comparison) == noErr && comparison == 0);
	// The typed text before the item: a prefix is not equal
	CHECK(UCTypeSelectCompare(selector, CFSTR("ab"), &comparison) == noErr && comparison == -1);
	CFStringRef items[] = {CFSTR("a"), CFSTR("ab")};
	IndexToUCStringUPP item = item_at;
	UInt32 closest = 0;
	CHECK(UCTypeSelectWalkList(selector, items[0], kUCTSDirectionNext, 2, items, NULL, item, &closest) == noErr && closest == 1);
	// Nothing after the last item and nothing before the first: the walk stays there
	CHECK(UCTypeSelectWalkList(selector, items[1], kUCTSDirectionNext, 2, items, NULL, item, &closest) == noErr && closest == 1);
	CHECK(UCTypeSelectWalkList(selector, items[0], kUCTSDirectionPrevious, 2, items, NULL, item, &closest) == noErr && closest == 0);
	CHECK(UCTypeSelectReleaseSelector(&selector) == noErr);

	TECSnifferObjectRef sniffer;
	CHECK(TECCreateSniffer(&sniffer, &utf8, 1) == noErr);
	const UInt8 text_bytes[] = {0xC3, 0xA9};
	ItemCount errors[1], features[1];
	found = utf8;
	CHECK(TECSniffTextEncoding(sniffer, text_bytes, sizeof(text_bytes), &found, 1, errors, 1, features, 1) == noErr);
	// Unicode has no sniffer
	CHECK(errors[0] == ~(ItemCount) 0 && features[0] == ~(ItemCount) 0);
	CHECK(TECClearSnifferContextInfo(sniffer) == noErr);
	CHECK(TECDisposeSniffer(sniffer) == noErr);

	// The limits stop the counting, and the likeliest encoding comes first
	TextEncoding japanese[] = {kTextEncodingEUC_JP, kTextEncodingShiftJIS};
	const UInt8 shiftJIS[] = {0x82, 0xA0, 0x82, 0xA2, 0x82, 0xA4};
	ItemCount badCounts[2], seenCounts[2];
	CHECK(TECCreateSniffer(&sniffer, japanese, 2) == noErr);
	CHECK(TECSniffTextEncoding(sniffer, shiftJIS, sizeof(shiftJIS), japanese, 2, badCounts, 100, seenCounts, 2) == noErr);
	CHECK(japanese[0] == kTextEncodingShiftJIS && badCounts[0] == 0 && seenCounts[0] == 2 && badCounts[1] > 0);
	CHECK(TECDisposeSniffer(sniffer) == noErr);
	return 0;
}
