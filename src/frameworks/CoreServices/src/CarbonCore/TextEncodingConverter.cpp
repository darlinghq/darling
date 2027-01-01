/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/UnicodeConverter.h>
#include <algorithm>
#include <new>
#include <vector>
#include <unicode/ucnv.h>
#include <unicode/normalizer2.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <ctype.h>
#include <string.h>
#include "TextEncodingInternal.h"

struct OpaqueTECObjectRef
{
	UConverter* inputConverter;
	UConverter* outputConverter;
#if !__LP64__
	TextEncoding inputEncoding;
	TextEncoding outputEncoding;
	std::vector<TextEncoding> path;
	std::vector<TECObjectRef> stages;
	std::vector<UInt8> pendingOutput;
	size_t outputOffset = 0;
	size_t flushStage = 0;
	UnicodeToTextRunInfo runConverter = nullptr;
#endif
	const UNormalizer2* normalizer;
	std::vector<UChar> normalizationTail;
	std::vector<UChar> normalized;
	size_t normalizedOffset = 0;
	bool normalizationFlushed = false;
	UChar buffer[4096];
	size_t bufferUsed;
	UChar* pivotSource;
	UChar* pivotTarget;
	OptionBits options = 0;
};

// The Unicode bases name a version of the standard (kTextEncodingUnicodeV2_0 and its like); the converter is the same for all.
// QUIRK: the bases accepted are not the ones of the constants alone: 0x101 (kTextEncodingUnicodeV1_1) is refused, and versions
// past the headers' last are accepted. Observed on Mac OS X 10.14.4 (i386, tier 2): every base from 0x100 to 0x12F, as source
// and destination. Test: tests/src/carbon_tec_unicode_versions.c
bool isUnicodeVersionBase(TextEncodingBase base)
{
	static const TextEncodingBase versions[] = { 0x100, 0x103, 0x104, 0x105, 0x106, 0x108, 0x10a, 0x10b, 0x10d, 0x10e,
		0x110, 0x111, 0x112, 0x113, 0x114, 0x115 };

	for (TextEncodingBase version : versions)
	{
		if (base == version)
			return true;
	}
	return false;
}

// QUIRK: the meta-encoding kTextEncodingMacUnicode gives the same converters, names and errors as kTextEncodingUnicodeDefault; the
// headers don't say that the converter takes it. Observed on macOS 26.7.3 (x86_64) and 27.3 (arm64) (tier 2), as source and
// destination, with formats 0 to 8 and variants 0 to 8. Test: tests/src/carbon_tec_mac_unicode.c
bool isConverterUnicodeBase(TextEncodingBase base)
{
	return base == kTextEncodingMacUnicode || isUnicodeVersionBase(base);
}

static UConverter* createConverter(TextEncodingBase base, TextEncodingFormat format)
{
	UErrorCode error = U_ZERO_ERROR;

	if (isConverterUnicodeBase(base))
		base = kTextEncodingUnicodeDefault;

	switch (base)
	{
		case kTextEncodingUnicodeDefault:
		{
			const char* enc;

			switch (format)
			{
				case kUnicodeUTF16Format:
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
					enc = "UTF-16LE";
#else
					enc = "UTF-16BE";
#endif
					break;
				case kUnicodeUTF7Format:
					enc = "UTF-7";
					break;
			   	case kUnicodeUTF8Format:
					enc = "UTF-8";
					break;
			   	case kUnicodeUTF32Format:
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
					enc = "UTF-32LE";
#else
					enc = "UTF-32BE";
#endif
					break;
				case kUnicodeUTF16BEFormat:
					enc = "UTF-16BE";
					break;
			  	case kUnicodeUTF16LEFormat:
					enc = "UTF-16LE";
					break;
				case kUnicodeUTF32BEFormat:
					enc = "UTF-32BE";
					break;
				case kUnicodeUTF32LEFormat:
					enc = "UTF-32LE";
					break;
				default:
					return NULL;
			}

			return ucnv_open(enc, &error);
		}
		case kTextEncodingMacRoman:
			return ucnv_open("macintosh", &error);
		case kTextEncodingISOLatin1:
			return ucnv_open("ISO-8859-1", &error);
		case kTextEncodingWindowsLatin1:
			return ucnv_open("windows-1252", &error);
		case kTextEncodingISO_2022_JP:
			return ucnv_open("ISO-2022-JP", &error);
		case kTextEncodingShiftJIS:
			return ucnv_open("Shift_JIS", &error);
		case kTextEncodingEUC_JP:
			return ucnv_open("EUC-JP", &error);
		case kTextEncodingUS_ASCII:
			return ucnv_open("US-ASCII", &error);
		default:
			return NULL;
	}
}

static void unpackEncoding(TextEncoding enc, TextEncodingBase* base, TextEncodingVariant* variant, TextEncodingFormat* format)
{
	*base = GetTextEncodingBase(enc);
	*variant = GetTextEncodingVariant(enc);
	*format = GetTextEncodingFormat(enc);
}

OSStatus TECCreateConverter(TECObjectRef *newEncodingConverter, TextEncoding inputEncoding, TextEncoding outputEncoding)
{
	if (!newEncodingConverter)
		return paramErr;
	TextEncodingFormat format;
	TextEncodingBase base;
	TextEncodingVariant variant;
	*newEncodingConverter = nullptr;
	OpaqueTECObjectRef* obj = new (std::nothrow) OpaqueTECObjectRef{};
	if (!obj)
		return memFullErr;
	obj->pivotTarget = obj->pivotSource = obj->buffer;

	obj->inputConverter = obj->outputConverter = NULL;
#if !__LP64__
	obj->inputEncoding = inputEncoding;
	obj->outputEncoding = outputEncoding;
#endif
	obj->normalizer = NULL;
	obj->bufferUsed = 0;

	unpackEncoding(inputEncoding, &base, &variant, &format);

	obj->inputConverter = createConverter(base, format);
	if (!obj->inputConverter)
	{
		TECDisposeConverter(obj);
		*newEncodingConverter = NULL;
		return kTextUnsupportedEncodingErr;
	}

	unpackEncoding(outputEncoding, &base, &variant, &format);

	obj->outputConverter = createConverter(base, format);
	if (!obj->outputConverter)
	{
		TECDisposeConverter(obj);
		*newEncodingConverter = NULL;
		return kTextUnsupportedEncodingErr;
	}

	if (isConverterUnicodeBase(base))
	{
		switch (variant)
		{
			case kUnicodeNoSubset:
				break;
			case kUnicodeNormalizationFormD:
			{
				UErrorCode error = U_ZERO_ERROR;
				obj->normalizer = unorm2_getNFDInstance(&error);
				break;
			}
			case kUnicodeNormalizationFormC:
			{
				UErrorCode error = U_ZERO_ERROR;
				obj->normalizer = unorm2_getNFCInstance(&error);
				break; 
			}
			// ICU's canonical forms provide the normalization. The HFS-specific exclusions are unavailable here.
			case kUnicodeHFSPlusDecompVariant:
			case kUnicodeHFSPlusCompVariant:
			{
				UErrorCode error = U_ZERO_ERROR;
				obj->normalizer = variant == kUnicodeHFSPlusDecompVariant
					? unorm2_getNFDInstance(&error) : unorm2_getNFCInstance(&error);
				break;
			}
		}
	}

	*newEncodingConverter = obj;
	return noErr;
}

static UErrorCode convertNormalized(TECObjectRef converter, const char*& source, const char* limit,
	char*& output, const char* outputLimit, bool flush)
{
	for (;;)
	{
		auto& normalized = converter->normalized;
		const UChar empty = 0;
		const UChar* first = normalized.empty() ? &empty : normalized.data();
		const UChar* next = first + converter->normalizedOffset;
		UErrorCode error = U_ZERO_ERROR;
		ucnv_fromUnicode(converter->outputConverter, &output, outputLimit, &next, first + normalized.size(),
			nullptr, converter->normalizationFlushed, &error);
		if (U_FAILURE(error))
		{
			converter->normalizedOffset = next - first;
			return error;
		}
		converter->normalizedOffset = 0;
		normalized.clear();
		if (converter->normalizationFlushed)
		{
			converter->normalizationFlushed = false;
			return U_ZERO_ERROR;
		}

		UChar decoded[512];
		UChar* decodedEnd = decoded;
		ucnv_toUnicode(converter->inputConverter, &decodedEnd, decoded + sizeof(decoded) / sizeof(*decoded),
			&source, limit, nullptr, flush, &error);
		// Keep what was decoded ahead of an error: the input it came from is already consumed.
		auto& tail = converter->normalizationTail;
		tail.insert(tail.end(), decoded, decodedEnd);
		if (U_FAILURE(error) && error != U_BUFFER_OVERFLOW_ERROR)
			return error;
		converter->normalizationFlushed = flush && error != U_BUFFER_OVERFLOW_ERROR;

		// Keep the last normalization segment until another boundary or the end of the stream.
		size_t cut = 0;
		if (converter->normalizationFlushed)
			cut = tail.size();
		else if (!tail.empty())
		{
			size_t i = tail.size();
			if (U16_IS_LEAD(tail.back()))
				--i;
			while (i)
			{
				UChar32 scalar;
				U16_PREV(tail.data(), 0, i, scalar);
				if (unorm2_hasBoundaryBefore(converter->normalizer, scalar))
				{
					cut = i;
					break;
				}
			}
		}

		if (cut)
		{
			UErrorCode sizing = U_ZERO_ERROR;
			int32_t count = unorm2_normalize(converter->normalizer, tail.data(), cut, nullptr, 0, &sizing);
			if (U_FAILURE(sizing) && sizing != U_BUFFER_OVERFLOW_ERROR)
				return sizing;
			normalized.resize(count);
			sizing = U_ZERO_ERROR;
			unorm2_normalize(converter->normalizer, tail.data(), cut, normalized.data(), count, &sizing);
			if (U_FAILURE(sizing))
				return sizing;
			tail.erase(tail.begin(), tail.begin() + cut);
		}
		else if (!converter->normalizationFlushed && error != U_BUFFER_OVERFLOW_ERROR)
			return U_ZERO_ERROR;
	}
}

static OSStatus convertStage(TECObjectRef converter, ConstTextPtr input, ByteCount length, ByteCount* read,
	TextPtr output, ByteCount capacity, ByteCount* written, bool flush)
{
	char empty = 0;
	const char* source = input ? reinterpret_cast<const char*>(input) : &empty;
	const char* start = source;
	char* target = output ? reinterpret_cast<char*>(output) : &empty;
	char* outStart = target;
	UErrorCode error = U_ZERO_ERROR;
	if (converter->normalizer)
	{
		try
		{
			error = convertNormalized(converter, source, start + length, target, outStart + capacity, flush);
		}
		catch (const std::bad_alloc&)
		{
			error = U_MEMORY_ALLOCATION_ERROR;
		}
	}
	else
		ucnv_convertEx(converter->outputConverter, converter->inputConverter, &target, outStart + capacity,
			&source, start + length, converter->buffer, &converter->pivotSource, &converter->pivotTarget,
			converter->buffer + sizeof(converter->buffer) / sizeof(*converter->buffer), false, flush, &error);
	if (read)
		*read = source - start;
	if (written)
		*written = target - outStart;
	if (error == U_MEMORY_ALLOCATION_ERROR)
		return memFullErr;
	if (error == U_BUFFER_OVERFLOW_ERROR)
		return kTECOutputBufferFullStatus;
	if (error == U_TRUNCATED_CHAR_FOUND)
		return kTECIncompleteElementErr;
	if (error == U_INVALID_CHAR_FOUND)
		return kTECUnmappableElementErr;
	return U_FAILURE(error) ? (OSStatus) kTextMalformedInputErr : noErr;
}

#if !__LP64__
static OSStatus appendStage(TECObjectRef stage, ConstTextPtr input, ByteCount length, bool flush, std::vector<UInt8>& output)
{
	UInt8 bytes[4096];
	OSStatus status;
	do
	{
		ByteCount read = 0, written = 0;
		status = convertStage(stage, input, length, &read, bytes, sizeof(bytes), &written, flush);
		output.insert(output.end(), bytes, bytes + written);
		if (read)
			input += read;
		length -= read;
	} while (status == kTECOutputBufferFullStatus);
	return status;
}

static OSStatus runPath(TECObjectRef converter, ConstTextPtr input, ByteCount length, ByteCount* read,
	TextPtr output, ByteCount capacity, ByteCount* written, bool flush)
{
	ByteCount consumed = 0, produced = 0;
	OSStatus status = noErr;
	try
	{
		for (;;)
		{
			auto& pending = converter->pendingOutput;
			size_t copied = std::min<size_t>(capacity - produced, pending.size() - converter->outputOffset);
			if (copied)
			{
				memcpy(output + produced, pending.data() + converter->outputOffset, copied);
				produced += copied;
				converter->outputOffset += copied;
			}
			if (converter->outputOffset < pending.size())
			{
				status = kTECOutputBufferFullStatus;
				break;
			}
			pending.clear();
			converter->outputOffset = 0;

			if (consumed == length && (!flush || converter->flushStage == converter->stages.size()))
				break;
			if (produced == capacity)
			{
				status = kTECOutputBufferFullStatus;
				break;
			}
			std::vector<UInt8> running;
			size_t first = flush ? converter->flushStage++ : 0;
			ByteCount chunk = std::min<ByteCount>(length - consumed, 1024);
			ConstTextPtr data = chunk ? input + consumed : nullptr;
			for (size_t step = first; step < converter->stages.size(); ++step)
			{
				std::vector<UInt8> next;
				status = appendStage(converter->stages[step], data, chunk, flush && step == first, next);
				if (status != noErr)
					break;
				running.swap(next);
				data = running.data();
				chunk = running.size();
			}
			if (status != noErr)
				break;
			pending.swap(running);
			consumed += std::min<ByteCount>(length - consumed, 1024);
		}
	}
	catch (const std::bad_alloc&)
	{
		status = memFullErr;
	}
	if (read)
		*read = consumed;
	if (written)
		*written = produced;
	if (flush && status == noErr)
		converter->flushStage = 0;
	return status;
}
#endif

OSStatus TECConvertText(TECObjectRef encodingConverter, ConstTextPtr inputBuffer, ByteCount inputBufferLength,
	ByteCount* actualInputLength, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount* actualOutputLength)
{
	if (!encodingConverter || (inputBufferLength && !inputBuffer) || (outputBufferLength && !outputBuffer))
		return paramErr;
#if !__LP64__
	if (encodingConverter->runConverter)
		return paramErr;
	if (!encodingConverter->stages.empty())
		return runPath(encodingConverter, inputBuffer, inputBufferLength, actualInputLength, outputBuffer, outputBufferLength,
			actualOutputLength, false);
#endif
	return convertStage(encodingConverter, inputBuffer, inputBufferLength, actualInputLength, outputBuffer, outputBufferLength,
		actualOutputLength, false);
}

OSStatus TECFlushText(TECObjectRef encodingConverter, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount* actualOutputLength)
{
	if (!encodingConverter || (outputBufferLength && !outputBuffer))
		return paramErr;
#if !__LP64__
	if (encodingConverter->runConverter)
		return paramErr;
	if (!encodingConverter->stages.empty())
		return runPath(encodingConverter, nullptr, 0, nullptr, outputBuffer, outputBufferLength, actualOutputLength, true);
#endif
	return convertStage(encodingConverter, nullptr, 0, nullptr, outputBuffer, outputBufferLength, actualOutputLength, true);
}

OSStatus TECClearConverterContextInfo(TECObjectRef conv)
{
	if (!conv)
		return paramErr;
	conv->bufferUsed = 0;
	conv->pivotTarget = conv->pivotSource = conv->buffer;
	conv->normalizationTail.clear();
	conv->normalized.clear();
	conv->normalizedOffset = 0;
	conv->normalizationFlushed = false;
#if !__LP64__
	if (conv->runConverter)
		ResetUnicodeToTextRunInfo(conv->runConverter);
	for (TECObjectRef stage : conv->stages)
		TECClearConverterContextInfo(stage);
	conv->pendingOutput.clear();
	conv->outputOffset = 0;
	conv->flushStage = 0;
#endif
	if (conv->inputConverter)
		ucnv_reset(conv->inputConverter);
	if (conv->outputConverter)
		ucnv_reset(conv->outputConverter);
	return noErr;
}

// A converter information structure in a new handle of the application heap, which the caller disposes of (Text Encoding
// Conversion Manager Reference, TECGetInfo and TECInfo). The values are the ones Mojave 10.14.4 i386 returns (observed):
// version 0x0500 (5.0), Unicode Converter feature bits 0xFF, no other feature bits, empty folder and extension names, and
// 0x0500 as the lowest and the highest file version.
OSStatus TECGetInfo(TECInfoHandle *tecInfo)
{
	if (tecInfo == NULL)
		return paramErr;
	*tecInfo = (TECInfoHandle) NewHandle(sizeof(TECInfo));
	if (*tecInfo == NULL || **tecInfo == NULL)
		return memFullErr;
	TECInfo *info = **tecInfo;
	memset(info, 0, sizeof(*info));
	info->format = kTECInfoCurrentFormat;
	info->tecVersion = 0x0500;
	info->tecUnicodeConverterFeatures = 0xFF;
	info->tecLowestTEFileVersion = 0x0500;
	info->tecHighestTEFileVersion = 0x0500;
	return noErr;
}

OSStatus TECGetTextEncodingFromInternetName(TextEncoding *encoding, ConstStr255Param internetName)
{
	struct InternetName
	{
		const char* name;
		TextEncoding encoding;
	};

	static const InternetName names[] = {
		{ "utf-8", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF8Format) },
		{ "utf-16", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16Format) },
		{ "utf-16be", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16BEFormat) },
		{ "utf-16le", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF16LEFormat) },
		{ "utf-32", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32Format) },
		{ "utf-32be", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32BEFormat) },
		{ "utf-32le", CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicodeUTF32LEFormat) },
		{ "us-ascii", kTextEncodingUS_ASCII },
		{ "ascii", kTextEncodingUS_ASCII },
		// The ISO Latin 1 names map to the Windows Latin 1 base, as on macOS.
		{ "iso-8859-1", kTextEncodingWindowsLatin1 },
		{ "latin1", kTextEncodingWindowsLatin1 },
		{ "macintosh", CreateTextEncoding(kTextEncodingMacRoman, 2, 0) },
		{ "shift_jis", CreateTextEncoding(0xa01, 1, 0) },
	};

	if (!encoding || !internetName)
		return paramErr;

	// internetName is a Pascal string: a length byte followed by the characters
	char name[256];
	size_t len = internetName[0];
	for (size_t i = 0; i < len; i++)
		name[i] = (char) tolower((unsigned char) internetName[1 + i]);
	name[len] = '\0';

	for (const InternetName& entry : names)
	{
		if (strcmp(entry.name, name) == 0)
		{
			*encoding = entry.encoding;
			return noErr;
		}
	}

	*encoding = 0xffff; // kTextEncodingUnknown
	return kTextUnsupportedEncodingErr;
}

OSStatus TECDisposeConverter(TECObjectRef conv)
{
	if (!conv)
		return paramErr;
#if !__LP64__
	for (TECObjectRef stage : conv->stages)
		TECDisposeConverter(stage);
	if (conv->runConverter)
		DisposeUnicodeToTextRunInfo(&conv->runConverter);
#endif
	ucnv_close(conv->inputConverter);
	ucnv_close(conv->outputConverter);
	delete conv;
	return noErr;
}

// Darling has no tables of the encodings each region's web uses, so none are
// available: the call reports the missing table, as the Text Encoding
// Converter does for data it does not have, and callers use their default.
OSStatus TECGetWebTextEncodings(RegionCode locale, TextEncoding *availableEncodings, ItemCount maxAvailableEncodings, ItemCount *actualAvailableEncodings)
{
	(void) locale;
	(void) availableEncodings;
	(void) maxAvailableEncodings;
	if (actualAvailableEncodings != NULL)
		*actualAvailableEncodings = 0;
	return kTECMissingTableErr;
}

#if !__LP64__
static bool supportedEncoding(TextEncoding encoding)
{
	UConverter* converter = createConverter(GetTextEncodingBase(encoding), GetTextEncodingFormat(encoding));
	if (!converter)
		return false;
	ucnv_close(converter);
	return true;
}

OSStatus TECCountDestinationTextEncodings(TextEncoding inputEncoding, ItemCount* numberOfEncodings)
{
	if (!numberOfEncodings)
		return paramErr;
	*numberOfEncodings = 0;
	if (!supportedEncoding(inputEncoding))
		return kTextUnsupportedEncodingErr;
	return TECCountAvailableTextEncodings(numberOfEncodings);
}

OSStatus TECGetDestinationTextEncodings(TextEncoding inputEncoding, TextEncoding destinationEncodings[],
	ItemCount maxDestinationEncodings, ItemCount* actualDestinationEncodings)
{
	if (!actualDestinationEncodings || (!destinationEncodings && maxDestinationEncodings))
		return paramErr;
	*actualDestinationEncodings = 0;
	if (!supportedEncoding(inputEncoding))
		return kTextUnsupportedEncodingErr;
	return TECGetAvailableTextEncodings(destinationEncodings, maxDestinationEncodings, actualDestinationEncodings);
}

OSStatus TECGetTextEncodingInternetName(TextEncoding textEncoding, Str255 encodingName)
{
	if (!encodingName)
		return paramErr;
	encodingName[0] = 0;
	TextEncodingBase base = GetTextEncodingBase(textEncoding);
	TextEncodingFormat format = GetTextEncodingFormat(textEncoding);
	UConverter* converter = createConverter(base, format);
	if (!converter)
		return kTextUnsupportedEncodingErr;

	UErrorCode error = U_ZERO_ERROR;
	const char* internalName = ucnv_getName(converter, &error);
	const char* name = nullptr;
	if (U_SUCCESS(error))
		name = ucnv_getStandardName(internalName, "IANA", &error);
	// The native-endian formats carry the IANA name of the generic UTF encoding.
	if (isConverterUnicodeBase(base) && format == kUnicodeUTF16Format)
		name = "UTF-16";
	else if (isConverterUnicodeBase(base) && format == kUnicodeUTF32Format)
		name = "UTF-32";
	OSStatus result = kTextUnsupportedEncodingErr;
	if (name && strlen(name) <= 255)
	{
		encodingName[0] = (UInt8) strlen(name);
		memcpy(encodingName + 1, name, encodingName[0]);
		result = noErr;
	}
	ucnv_close(converter);
	return result;
}

OSStatus TECGetEncodingList(TECObjectRef encodingConverter, ItemCount* numEncodings, Handle* encodingList)
{
	if (!encodingConverter || !numEncodings || !encodingList)
		return paramErr;
	*numEncodings = 0;
	*encodingList = nullptr;
	const TextEncoding path[] = { encodingConverter->inputEncoding, encodingConverter->outputEncoding };
	auto& configured = encodingConverter->path;
	ItemCount count = configured.empty() ? 2 : configured.size();
	OSErr result = PtrToHand(configured.empty() ? path : configured.data(), encodingList, count * sizeof(*path));
	if (result == noErr)
		*numEncodings = count;
	return result;
}

OSStatus TECCountWebTextEncodings(RegionCode locale, ItemCount* numberEncodings)
{
	if (!numberEncodings)
		return paramErr;
	return TECGetWebTextEncodings(locale, nullptr, 0, numberEncodings);
}

OSStatus TECCountDirectTextEncodingConversions(ItemCount* numberOfEncodings)
{
	if (!numberOfEncodings)
		return paramErr;
	ItemCount count;
	OSStatus status = TECCountAvailableTextEncodings(&count);
	*numberOfEncodings = status == noErr ? count * count : 0;
	return status;
}

OSStatus TECGetDirectTextEncodingConversions(TECConversionInfo availableConversions[],
	ItemCount maxAvailableConversions, ItemCount* actualAvailableConversions)
{
	if (!actualAvailableConversions || (!availableConversions && maxAvailableConversions))
		return paramErr;
	*actualAvailableConversions = 0;
	TextEncoding encodings[64];
	ItemCount count;
	OSStatus status = TECGetAvailableTextEncodings(encodings, sizeof(encodings) / sizeof(*encodings), &count);
	if (status != noErr)
		return status;
	for (ItemCount i = 0; i < count; ++i)
	{
		for (ItemCount j = 0; j < count && *actualAvailableConversions < maxAvailableConversions; ++j)
			availableConversions[(*actualAvailableConversions)++] = {encodings[i], encodings[j], 0, 0};
	}
	return noErr;
}

OSStatus TECCreateConverterFromPath(TECObjectRef* newEncodingConverter, const TextEncoding inPath[], ItemCount inEncodings)
{
	if (!newEncodingConverter)
		return paramErr;
	*newEncodingConverter = nullptr;
	if (!inPath || inEncodings < 2)
		return paramErr;
	if (inEncodings == 2)
		return TECCreateConverter(newEncodingConverter, inPath[0], inPath[1]);
	TECObjectRef converter = new (std::nothrow) OpaqueTECObjectRef{};
	if (!converter)
		return memFullErr;
	OSStatus status = noErr;
	try
	{
		converter->path.assign(inPath, inPath + inEncodings);
		converter->stages.reserve(inEncodings - 1);
		for (ItemCount i = 1; i < inEncodings; ++i)
		{
			TECObjectRef stage;
			status = TECCreateConverter(&stage, inPath[i - 1], inPath[i]);
			if (status != noErr)
				break;
			converter->stages.push_back(stage);
		}
	}
	catch (const std::bad_alloc&)
	{
		status = memFullErr;
	}
	if (status != noErr)
		TECDisposeConverter(converter);
	else
		*newEncodingConverter = converter;
	return status;
}

// The character sets of ISO-2022-JP, as Mac OS X 10.14.4 lists them
static const TextEncoding japaneseSubEncodings[] = {kTextEncodingUS_ASCII, 0x0622 /* JIS X0208-90 */, kTextEncodingJIS_X0201_76};

OSStatus TECCountSubTextEncodings(TextEncoding inputEncoding, ItemCount* numberOfEncodings)
{
	if (!numberOfEncodings)
		return paramErr;
	*numberOfEncodings = 0;
	if (!supportedEncoding(inputEncoding))
		return kTextUnsupportedEncodingErr;
	if (GetTextEncodingBase(inputEncoding) == kTextEncodingISO_2022_JP)
		*numberOfEncodings = sizeof(japaneseSubEncodings) / sizeof(*japaneseSubEncodings);
	return noErr;
}

OSStatus TECGetSubTextEncodings(TextEncoding inputEncoding, TextEncoding subEncodings[],
	ItemCount maxSubEncodings, ItemCount* actualSubEncodings)
{
	if (!actualSubEncodings || (!subEncodings && maxSubEncodings))
		return paramErr;
	ItemCount count;
	OSStatus status = TECCountSubTextEncodings(inputEncoding, &count);
	*actualSubEncodings = std::min(count, maxSubEncodings);
	for (ItemCount i = 0; i < *actualSubEncodings; ++i)
		subEncodings[i] = japaneseSubEncodings[i];
	return status;
}

OSStatus TECCreateOneToManyConverter(TECObjectRef* newEncodingConverter, TextEncoding inputEncoding,
	ItemCount numOutputEncodings, const TextEncoding outputEncodings[])
{
	if (!newEncodingConverter)
		return paramErr;
	*newEncodingConverter = nullptr;
	if (!numOutputEncodings || !outputEncodings)
		return paramErr;
	TECObjectRef converter = new (std::nothrow) OpaqueTECObjectRef{};
	if (!converter)
		return memFullErr;
	converter->inputConverter = createConverter(GetTextEncodingBase(inputEncoding), GetTextEncodingFormat(inputEncoding));
	OSStatus status = kTECNoConversionPathErr;
	if (converter->inputConverter)
	{
		try
		{
			converter->path.push_back(inputEncoding);
			converter->path.insert(converter->path.end(), outputEncodings, outputEncodings + numOutputEncodings);
			status = CreateUnicodeToTextRunInfoByEncoding(numOutputEncodings, outputEncodings, &converter->runConverter);
		}
		catch (const std::bad_alloc&)
		{
			status = memFullErr;
		}
	}
	if (status != noErr)
		TECDisposeConverter(converter);
	else
		*newEncodingConverter = converter;
	return status;
}

static OSStatus convertRuns(TECObjectRef converter, ConstTextPtr input, ByteCount length, ByteCount* read,
	TextPtr output, ByteCount capacity, ByteCount* written, TextEncodingRun runs[], ItemCount maxRuns, ItemCount* runCount, bool flush)
{
	if (!converter || !converter->runConverter || !written || !runCount || (!input && length)
		|| (!output && capacity) || (!runs && maxRuns))
		return paramErr;
	*written = 0;
	*runCount = 0;
	if (read)
		*read = 0;
	const char empty = 0;
	const char* start = input ? reinterpret_cast<const char*>(input) : &empty;
	const char* source = start;
	// Each character may take a different encoding of the list, so the text is converted in runs.
	OptionBits flags = kUnicodeKeepInfoMask | kUnicodeTextRunMask | kUnicodeKeepSameEncodingMask;
	OSStatus result = noErr;
	if (!(converter->options & kTECDisableFallbacksMask))
		flags |= kUnicodeUseFallbacksMask;
	if (!(converter->options & kTECDisableLooseMappingsMask))
		flags |= kUnicodeLooseMappingsMask;

	for (;;)
	{
		UChar* target = converter->buffer + converter->bufferUsed;
		UErrorCode error = U_ZERO_ERROR;
		ucnv_toUnicode(converter->inputConverter, &target, converter->buffer + sizeof(converter->buffer) / sizeof(*target),
			&source, start + length, nullptr, flush, &error);
		if (read)
			*read = source - start;
		converter->bufferUsed = target - converter->buffer;
		if (error == U_TRUNCATED_CHAR_FOUND)
			return kTECIncompleteElementErr;
		if (U_FAILURE(error) && error != U_BUFFER_OVERFLOW_ERROR)
			return kTextMalformedInputErr;
		if (!converter->bufferUsed)
			return result;
		if (*written == capacity)
			return kTECOutputBufferFullStatus;
		if (*runCount == maxRuns)
			return kTECArrayFullErr;

		// Keep a surrogate at the end of one ICU buffer with the rest of its character.
		size_t units = converter->bufferUsed;
		if (error == U_BUFFER_OVERFLOW_ERROR && U16_IS_LEAD(converter->buffer[units - 1]))
			--units;
		ByteCount consumed = 0, produced = 0;
		ItemCount count = 0;
		OSStatus status = ConvertFromUnicodeToTextRun(converter->runConverter, units * sizeof(UChar), converter->buffer, flags,
			0, nullptr, nullptr, nullptr, capacity - *written, &consumed, &produced, output + *written,
			maxRuns - *runCount, &count, runs + *runCount);
		for (ItemCount i = 0; i < count; ++i)
			runs[*runCount + i].offset += *written;
		// A run goes on from the last one of the text converted before it.
		if (count && *runCount && runs[*runCount].textEncoding == runs[*runCount - 1].textEncoding)
		{
			--count;
			memmove(runs + *runCount, runs + *runCount + 1, count * sizeof(*runs));
		}
		*runCount += count;
		*written += produced;
		size_t readUnits = consumed / sizeof(UChar);
		converter->bufferUsed -= readUnits;
		memmove(converter->buffer, converter->buffer + readUnits, converter->bufferUsed * sizeof(UChar));
		// A used fallback does not stop the conversion; it is reported at the end.
		if (status == kTECUsedFallbacksStatus)
		{
			// Without progress the substitute did not fit.
			if (!readUnits)
				return kTECOutputBufferFullStatus;
			result = status;
		}
		else if (status == kTECBufferBelowMinimumSizeErr && *written)
			return kTECOutputBufferFullStatus;
		else if (status != noErr)
			return status;
		if (!converter->bufferUsed && source == start + length && error != U_BUFFER_OVERFLOW_ERROR)
			return result;
	}
}

OSStatus TECConvertTextToMultipleEncodings(TECObjectRef encodingConverter, ConstTextPtr inputBuffer,
	ByteCount inputBufferLength, ByteCount* actualInputLength, TextPtr outputBuffer, ByteCount outputBufferLength,
	ByteCount* actualOutputLength, TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns, ItemCount* actualOutEncodingRuns)
{
	return convertRuns(encodingConverter, inputBuffer, inputBufferLength, actualInputLength, outputBuffer, outputBufferLength,
		actualOutputLength, outEncodingsBuffer, maxOutEncodingRuns, actualOutEncodingRuns, false);
}

OSStatus TECFlushMultipleEncodings(TECObjectRef encodingConverter, TextPtr outputBuffer, ByteCount outputBufferLength,
	ByteCount* actualOutputLength, TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns, ItemCount* actualOutEncodingRuns)
{
	return convertRuns(encodingConverter, nullptr, 0, nullptr, outputBuffer, outputBufferLength,
		actualOutputLength, outEncodingsBuffer, maxOutEncodingRuns, actualOutEncodingRuns, true);
}
#endif

OSStatus TECSetBasicOptions(TECObjectRef encodingConverter, OptionBits controlFlags)
{
	if (!encodingConverter || (controlFlags & ~(kTECDisableFallbacksMask | kTECDisableLooseMappingsMask)))
		return paramErr;
	encodingConverter->options = controlFlags;
#if !__LP64__
	for (TECObjectRef stage : encodingConverter->stages)
		TECSetBasicOptions(stage, controlFlags);
#endif
	// The options govern the mapping to the destination only; malformed input is treated as before.
	UErrorCode status = U_ZERO_ERROR;
	if (encodingConverter->outputConverter)
	{
		UConverter* output = encodingConverter->outputConverter;
		ucnv_setFallback(output, !(controlFlags & kTECDisableLooseMappingsMask));
		ucnv_setFromUCallBack(output, controlFlags & kTECDisableFallbacksMask ? UCNV_FROM_U_CALLBACK_STOP : UCNV_FROM_U_CALLBACK_SUBSTITUTE,
			nullptr, nullptr, nullptr, &status);
	}
	return U_FAILURE(status) ? (OSStatus) kTECCorruptConverterErr : noErr;
}

struct InternetEncoding
{
	TextEncoding encoding;
	const char* name;
	SInt32 mib;
};

static const InternetEncoding* internetEncodings()
{
	static const InternetEncoding entries[] = {
		{kTextEncodingUS_ASCII, "US-ASCII", 3},
		{kTextEncodingISOLatin1, "ISO-8859-1", 4},
		{kTextEncodingShiftJIS, "Shift_JIS", 17},
		{kTextEncodingEUC_JP, "EUC-JP", 18},
		{kTextEncodingISO_2022_JP, "ISO-2022-JP", 39},
		{kTextEncodingMacRoman, "macintosh", 2027},
		{kTextEncodingWindowsLatin1, "windows-1252", 2252},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF7Format), "UTF-7", 1012},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF8Format), "UTF-8", 106},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF16Format), "UTF-16", 1015},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF16BEFormat), "UTF-16BE", 1013},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF16LEFormat), "UTF-16LE", 1014},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF32Format), "UTF-32", 1017},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF32BEFormat), "UTF-32BE", 1018},
		{CreateTextEncoding(kTextEncodingUnicodeDefault, 0, kUnicodeUTF32LEFormat), "UTF-32LE", 1019},
		{kTextEncodingUnknown, nullptr, kTEC_MIBEnumDontCare}
	};
	return entries;
}

OSStatus TECCopyTextEncodingInternetNameAndMIB(TextEncoding textEncoding, TECInternetNameUsageMask usage,
	CFStringRef* encodingNamePtr, SInt32* mibEnumPtr)
{
	if ((!encodingNamePtr && !mibEnumPtr) || usage > kTECInternetNameTolerantUsageMask)
		return paramErr;
	if (encodingNamePtr)
		*encodingNamePtr = nullptr;
	if (mibEnumPtr)
		*mibEnumPtr = kTEC_MIBEnumDontCare;
	TextEncodingBase base = GetTextEncodingBase(textEncoding);
	if (isConverterUnicodeBase(base))
		base = kTextEncodingUnicodeDefault;
	TextEncoding encoding = CreateTextEncoding(base, 0, GetTextEncodingFormat(textEncoding));
	for (const InternetEncoding* row = internetEncodings(); row->name; ++row)
	{
		if (row->encoding != encoding)
			continue;
		if (encodingNamePtr)
		{
			*encodingNamePtr = CFStringCreateWithCString(nullptr, row->name, kCFStringEncodingASCII);
			if (!*encodingNamePtr)
				return memFullErr;
		}
		if (mibEnumPtr)
			*mibEnumPtr = row->mib;
		return noErr;
	}
	return kTextUnsupportedEncodingErr;
}

OSStatus TECGetTextEncodingFromInternetNameOrMIB(TextEncoding* textEncodingPtr, TECInternetNameUsageMask usage,
	CFStringRef encodingName, SInt32 mibEnum)
{
	if (!textEncodingPtr || usage > kTECInternetNameTolerantUsageMask || (!encodingName && mibEnum == kTEC_MIBEnumDontCare))
		return paramErr;
	*textEncodingPtr = kTextEncodingUnknown;
	char name[256] = {};
	bool hasName = encodingName && CFStringGetCString(encodingName, name, sizeof(name), kCFStringEncodingASCII);
	for (const InternetEncoding* row = internetEncodings(); row->name; ++row)
	{
		if (mibEnum != kTEC_MIBEnumDontCare && mibEnum != row->mib)
			continue;
		if (encodingName && (!hasName || (usage == kTECInternetNameStrictUsageMask
			? strcasecmp(row->name, name) : ucnv_compareNames(row->name, name))))
			continue;
		*textEncodingPtr = ResolveDefaultTextEncoding(row->encoding);
		return noErr;
	}
	if (hasName && mibEnum == kTEC_MIBEnumDontCare && usage != kTECInternetNameStrictUsageMask)
	{
		Str255 pascalName;
		pascalName[0] = strlen(name);
		memcpy(pascalName + 1, name, pascalName[0]);
		return TECGetTextEncodingFromInternetName(textEncodingPtr, pascalName);
	}
	return kTextUnsupportedEncodingErr;
}
