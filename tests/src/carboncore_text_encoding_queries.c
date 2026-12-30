// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main(void)
{
	ItemCount total, actual;
	const TextEncoding source = CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF8Format);
	CHECK(TECCountDestinationTextEncodings(source, &total) == noErr && total > 0);
	TextEncoding options[2] = {0, kTextEncodingUnknown};
	CHECK(TECGetDestinationTextEncodings(source, options, 1, &actual) == noErr && actual == 1);
	CHECK(options[1] == kTextEncodingUnknown);
	CHECK(TECGetDestinationTextEncodings(source, NULL, 1, &actual) == paramErr);

	Str255 name;
	CHECK(TECGetTextEncodingInternetName(source, name) == noErr);
	CHECK(name[0] == 5 && strncasecmp((const char*) name + 1, "UTF-8", 5) == 0);

	TECObjectRef converter;
	CHECK(TECCreateConverter(&converter, source, kTextEncodingMacRoman) == noErr);
	Handle list;
	CHECK(TECGetEncodingList(converter, &actual, &list) == noErr && actual == 2);
	CHECK(GetHandleSize(list) == 2 * sizeof(TextEncoding));
	TextEncoding encodings[2];
	memcpy(encodings, *list, sizeof(encodings));
	CHECK(encodings[0] == source && encodings[1] == kTextEncodingMacRoman);
	DisposeHandle(list);
	CHECK(TECDisposeConverter(converter) == noErr);

	OSStatus status = TECCountWebTextEncodings(0, &total);
	CHECK(status == noErr || (status == kTECMissingTableErr && !total));
	CHECK(TECCountAvailableSniffers(&total) == noErr);
	CHECK(TECGetAvailableSniffers(options, 1, &actual) == noErr && actual <= 1 && actual <= total);
	return 0;
}
