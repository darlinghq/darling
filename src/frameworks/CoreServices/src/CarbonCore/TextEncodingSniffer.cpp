/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/MacErrors.h>
#undef U_SHOW_CPLUSPLUS_API
#define U_SHOW_CPLUSPLUS_API 0
#include <unicode/ucnv.h>
#include <new>
#include <vector>
#include <algorithm>
#include "TextEncodingInternal.h"

struct SniffEncoding
{
	TextEncoding encoding;
	const char* converter;
};

// QUIRK: Unicode has no sniffer: it is not listed, and a sniffer object that is asked about it reports both counts as all
// ones. Observed on Mac OS X 10.14.4 (i386, tier 2), and for UTF-7 and UTF-32 on macOS 26.7.3 (x86_64, tier 2).
// Test: carboncore_text_paths, carbon_tec_mac_unicode.
static const SniffEncoding* sniffEncodings()
{
	static const SniffEncoding entries[] = {
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF8Format), ""},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF16Format), ""},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF7Format), ""},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF32Format), ""},
		{kTextEncodingISO_2022_JP, "ISO-2022-JP"},
		{kTextEncodingShiftJIS, "Shift_JIS"},
		{kTextEncodingEUC_JP, "EUC-JP"},
		{kTextEncodingUnknown, nullptr}
	};
	return entries;
}

struct SniffProbe
{
	TextEncoding encoding;
	UConverter* converter;
};

struct OpaqueTECSnifferObjectRef
{
	std::vector<SniffProbe> probes;
	~OpaqueTECSnifferObjectRef()
	{
		for (const SniffProbe& probe : probes)
			ucnv_close(probe.converter);
	}
};

#if !__LP64__
OSStatus TECCountAvailableSniffers(ItemCount* numberOfEncodings)
{
	if (!numberOfEncodings)
		return paramErr;
	*numberOfEncodings = 0;
	for (const SniffEncoding* row = sniffEncodings(); row->converter; ++row)
		if (row->converter[0])
			++*numberOfEncodings;
	return noErr;
}

OSStatus TECGetAvailableSniffers(TextEncoding availableSniffers[], ItemCount maxAvailableSniffers, ItemCount* actualAvailableSniffers)
{
	if (!actualAvailableSniffers || (!availableSniffers && maxAvailableSniffers))
		return paramErr;
	*actualAvailableSniffers = 0;
	for (const SniffEncoding* row = sniffEncodings(); row->converter && *actualAvailableSniffers < maxAvailableSniffers; ++row)
		if (row->converter[0])
			availableSniffers[(*actualAvailableSniffers)++] = row->encoding;
	return noErr;
}
#endif

OSStatus TECCreateSniffer(TECSnifferObjectRef* encodingSniffer, const TextEncoding testEncodings[], ItemCount numTextEncodings)
{
	if (!encodingSniffer)
		return paramErr;
	*encodingSniffer = nullptr;
	if (!testEncodings || !numTextEncodings)
		return paramErr;
	auto* sniffer = new (std::nothrow) OpaqueTECSnifferObjectRef;
	if (!sniffer)
		return memFullErr;
	try
	{
		sniffer->probes.reserve(numTextEncodings);
		for (ItemCount i = 0; i < numTextEncodings; ++i)
		{
			TextEncodingBase base = GetTextEncodingBase(testEncodings[i]);
			if (isConverterUnicodeBase(base))
				base = kTextEncodingUnicodeDefault;
			TextEncoding encoding = CreateTextEncoding(base, 0, GetTextEncodingFormat(testEncodings[i]));
			const SniffEncoding* row = sniffEncodings();
			while (row->converter && row->encoding != encoding)
				++row;
			if (!row->converter)
			{
				delete sniffer;
				return kTextUnsupportedEncodingErr;
			}
			UErrorCode error = U_ZERO_ERROR;
			UConverter* codec = row->converter[0] ? ucnv_open(row->converter, &error) : nullptr;
			if (row->converter[0] && !codec)
			{
				delete sniffer;
				return kTECMissingTableErr;
			}
			sniffer->probes.push_back({testEncodings[i], codec});
		}
	}
	catch (const std::bad_alloc&)
	{
		delete sniffer;
		return memFullErr;
	}
	*encodingSniffer = sniffer;
	return noErr;
}

static void countSniffError(const void* context, UConverterToUnicodeArgs* args, const char* bytes, int32_t length,
	UConverterCallbackReason reason, UErrorCode* error)
{
	if (reason <= UCNV_IRREGULAR)
		++*static_cast<ItemCount*>(const_cast<void*>(context));
	UCNV_TO_U_CALLBACK_SKIP(nullptr, args, bytes, length, reason, error);
}

OSStatus TECSniffTextEncoding(TECSnifferObjectRef encodingSniffer, ConstTextPtr inputBuffer, ByteCount inputBufferLength,
	TextEncoding testEncodings[], ItemCount numTextEncodings, ItemCount numErrsArray[], ItemCount maxErrs,
	ItemCount numFeaturesArray[], ItemCount maxFeatures)
{
	if (!encodingSniffer || (!inputBuffer && inputBufferLength) || (!testEncodings && numTextEncodings)
		|| (!numErrsArray && maxErrs) || (!numFeaturesArray && maxFeatures))
		return paramErr;
	if (numTextEncodings != encodingSniffer->probes.size())
		return paramErr;
	const char empty = 0;
	const char* start = inputBuffer ? reinterpret_cast<const char*>(inputBuffer) : &empty;
	struct Result
	{
		TextEncoding encoding;
		ItemCount errors, features;
	};
	try
	{
		std::vector<Result> results;
		for (const SniffProbe& probe : encodingSniffer->probes)
		{
			Result result = {probe.encoding, 0, 0};
			if (!probe.converter)
			{
				result.errors = result.features = ~(ItemCount) 0;
				results.push_back(result);
				continue;
			}
			UConverterToUCallback prior;
			const void* oldContext;
			UErrorCode error = U_ZERO_ERROR;
			ucnv_setToUCallBack(probe.converter, countSniffError, &result.errors, &prior, &oldContext, &error);
			if (U_FAILURE(error))
				return kTECCorruptConverterErr;
			const char* source = start;
			UChar output[512];
			// The evidence for an encoding: its escape sequences, or else the characters outside ASCII that decode
			bool iso2022 = GetTextEncodingBase(probe.encoding) == kTextEncodingISO_2022_JP;
			if (iso2022)
			{
				for (ByteCount j = 0; inputBufferLength - j >= 3; ++j)
					if (inputBuffer[j] == 0x1B && (inputBuffer[j + 1] == '$' || inputBuffer[j + 1] == '('))
						++result.features;
			}
			do
			{
				UChar* target = output;
				error = U_ZERO_ERROR;
				ucnv_toUnicode(probe.converter, &target, output + sizeof(output) / sizeof(*output),
					&source, start + inputBufferLength, nullptr, false, &error);
				if (!iso2022)
					for (const UChar* next = output; next != target; ++next)
						if (*next > 0x7F && !U16_IS_TRAIL(*next))
							++result.features;
			} while (error == U_BUFFER_OVERFLOW_ERROR);
			UErrorCode reset = U_ZERO_ERROR;
			ucnv_setToUCallBack(probe.converter, prior, oldContext, nullptr, nullptr, &reset);
			if (U_FAILURE(error))
				return kTextMalformedInputErr;
			// QUIRK: maxErrs and maxFeatures are where the counting stops, and the arrays come back with the likeliest
			// encoding first: fewest errors, then most features. Observed on Mac OS X 10.14.4 (i386, tier 2).
			// Test: carboncore_text_paths.
			result.errors = std::min(result.errors, maxErrs);
			result.features = std::min(result.features, maxFeatures);
			results.push_back(result);
		}
		std::stable_sort(results.begin(), results.end(), [](const Result& a, const Result& b) {
			return a.errors != b.errors ? a.errors < b.errors : a.features > b.features;
		});
		for (ItemCount i = 0; i < numTextEncodings; ++i)
		{
			testEncodings[i] = results[i].encoding;
			if (numErrsArray)
				numErrsArray[i] = results[i].errors;
			if (numFeaturesArray)
				numFeaturesArray[i] = results[i].features;
		}
	}
	catch (const std::bad_alloc&)
	{
		return memFullErr;
	}
	return noErr;
}

OSStatus TECDisposeSniffer(TECSnifferObjectRef encodingSniffer)
{
	if (!encodingSniffer)
		return paramErr;
	delete encodingSniffer;
	return noErr;
}

OSStatus TECClearSnifferContextInfo(TECSnifferObjectRef encodingSniffer)
{
	if (!encodingSniffer)
		return paramErr;
	for (const SniffProbe& probe : encodingSniffer->probes)
		ucnv_resetToUnicode(probe.converter);
	return noErr;
}
