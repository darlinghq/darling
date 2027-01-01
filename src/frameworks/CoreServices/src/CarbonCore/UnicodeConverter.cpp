/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// The Unicode Converter: conversion contexts between a text encoding and UTF-16 (text to Unicode, Unicode to text,
// and the run variants that pick among several encodings), with the character tables supplied by ICU.
// Behaviour that the documentation does not state was taken from black-box probes on macOS 10.14.4
// (mac-probes/rl1204-host5/uc1.c, uc2.c, uc3.c, uc4.c); it is marked QUIRK: below.

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/UnicodeConverter.h>
#include <CarbonCore/MacErrors.h>
#include "TextEncodingInternal.h"
#include <unicode/ucnv.h>
#include <unicode/uchar.h>
#include <unicode/utf16.h>
#include <string.h>
#include <stdint.h>
#include <mutex>
#include <map>
#include <vector>

namespace
{

// How a character without a mapping in the table is treated in the Unicode to text direction.
enum IgnorableMode
{
	kIgnorableNone = 0,		// only U+FEFF converts to nothing
	kIgnorableFormat,		// the default-ignorable characters convert to nothing
	kIgnorableFormatAndHyphen	// the same, and U+00AD as well
};

struct EncodingEntry
{
	TextEncodingBase base;
	const char* icuName;
	IgnorableMode ignorable;
	bool dosControls;	// text to Unicode: the bytes 0x1A, 0x1C and 0x7F stand for the control characters of the same values
};

// bases whose character tables ICU provides; the others are reported as unsupported encodings
const EncodingEntry g_encodings[] = {
	{ kTextEncodingMacRoman, "macintosh", kIgnorableNone, false },
	{ kTextEncodingMacJapanese, "Shift_JIS", kIgnorableNone, false },
	{ kTextEncodingMacChineseTrad, "Big5", kIgnorableNone, false },
	{ kTextEncodingMacKorean, "windows-949", kIgnorableNone, false },
	{ kTextEncodingMacGreek, "x-mac-greek", kIgnorableNone, false },
	{ kTextEncodingMacCyrillic, "x-mac-cyrillic", kIgnorableNone, false },
	{ kTextEncodingMacCentralEurRoman, "x-mac-centraleurroman", kIgnorableNone, false },
	{ kTextEncodingMacTurkish, "x-mac-turkish", kIgnorableNone, false },
	{ kTextEncodingMacUkrainian, "x-mac-ukraine", kIgnorableNone, false },
	{ kTextEncodingISOLatin1, "ISO-8859-1", kIgnorableNone, false },
	{ kTextEncodingISOLatin2, "ISO-8859-2", kIgnorableFormat, false },
	{ kTextEncodingISOLatin3, "ISO-8859-3", kIgnorableFormat, false },
	{ kTextEncodingISOLatin4, "ISO-8859-4", kIgnorableFormat, false },
	{ kTextEncodingISOLatinCyrillic, "ISO-8859-5", kIgnorableFormat, false },
	{ kTextEncodingISOLatinGreek, "ibm-813_P100-1995", kIgnorableFormat, false },
	{ kTextEncodingISOLatin5, "ISO-8859-9", kIgnorableFormat, false },
	{ kTextEncodingISOLatin6, "ISO-8859-10", kIgnorableFormat, false },
	{ kTextEncodingISOLatin7, "ISO-8859-13", kIgnorableFormat, false },
	{ kTextEncodingISOLatin9, "ISO-8859-15", kIgnorableFormat, false },
	{ kTextEncodingDOSLatinUS, "ibm-437", kIgnorableFormatAndHyphen, true },
	{ kTextEncodingDOSGreek, "ibm-737", kIgnorableFormatAndHyphen, true },
	{ kTextEncodingDOSRussian, "ibm-866", kIgnorableFormatAndHyphen, true },
	{ kTextEncodingWindowsLatin1, "windows-1252", kIgnorableNone, false },
	{ kTextEncodingWindowsLatin2, "windows-1250", kIgnorableFormat, false },
	{ kTextEncodingWindowsCyrillic, "windows-1251", kIgnorableFormat, false },
	{ kTextEncodingWindowsGreek, "windows-1253", kIgnorableFormat, false },
	{ kTextEncodingWindowsLatin5, "windows-1254", kIgnorableFormat, false },
	{ kTextEncodingUS_ASCII, "US-ASCII", kIgnorableNone, false },
	{ kTextEncodingEUC_JP, "EUC-JP", kIgnorableNone, false },
	{ kTextEncodingEUC_CN, "EUC-CN", kIgnorableNone, false },
	{ kTextEncodingEUC_TW, "EUC-TW", kIgnorableFormatAndHyphen, false },
	{ kTextEncodingEUC_KR, "EUC-KR", kIgnorableNone, false },
	{ kTextEncodingShiftJIS, "Shift_JIS", kIgnorableNone, false },
	{ kTextEncodingKOI8_R, "KOI8-R", kIgnorableFormatAndHyphen, false },
	{ kTextEncodingBig5, "Big5", kIgnorableNone, false },
};

bool isUnicodeBase(TextEncodingBase base)
{
	return base >= 0x100 && base < 0x200;
}

const EncodingEntry* entryFor(TextEncoding encoding)
{
	TextEncodingBase base = GetTextEncodingBase(encoding);
	for (const EncodingEntry& e : g_encodings)
	{
		if (e.base == base)
			return &e;
	}
	return nullptr;
}

// One ICU converter for an "other" (non-Unicode) encoding.
struct Codec
{
	UConverter* cnv = nullptr;
	TextEncoding encoding = 0;
	bool singleByte = false;
	bool keepState = false;
	bool bigEndianOut = false;
	const EncodingEntry* entry = nullptr;

	~Codec() { if (cnv) ucnv_close(cnv); }

	OSStatus open(TextEncoding enc)
	{
		if (isUnicodeBase(GetTextEncodingBase(enc)))
			return kTextUnsupportedEncodingErr;
		const EncodingEntry* ent = entryFor(enc);
		if (!ent)
			return kTextUnsupportedEncodingErr;
		UErrorCode ec = U_ZERO_ERROR;
		UConverter* c = ucnv_open(ent->icuName, &ec);
		if (U_FAILURE(ec) || !c)
			return kTextUnsupportedEncodingErr;
		ucnv_setToUCallBack(c, UCNV_TO_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &ec);
		ucnv_setFromUCallBack(c, UCNV_FROM_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &ec);
		if (cnv)
			ucnv_close(cnv);
		cnv = c;
		encoding = enc;
		entry = ent;
		singleByte = ucnv_getMaxCharSize(c) == 1;
		keepState = false;
		bigEndianOut = false;
		return noErr;
	}

	void reset() { ucnv_reset(cnv); keepState = false; }

	// QUIRK: some characters that the table does not have are accepted and produce no output: U+FEFF at the start of the text for every
	// encoding, and per encoding the default-ignorable characters of the BMP (with U+00AD for some). Observed on
	// macOS 10.14.4 (tier 2, mac-probes/rl1204-host5/uc3.c, all BMP characters of 48 encodings). Test: unicode_converter.
	bool ignores(UChar32 cp, bool atStart) const
	{
		if (cp == 0xfeff && atStart)
			return true;
		if (entry->ignorable == kIgnorableNone || cp > 0xffff || cp == 0x180f || !u_hasBinaryProperty(cp, UCHAR_DEFAULT_IGNORABLE_CODE_POINT))
			return false;
		return cp != 0xad || entry->ignorable == kIgnorableFormatAndHyphen;
	}

	// bytes of the first character of text, or 0 when it cannot be converted
	size_t encode(UChar32 cp, uint8_t* out, size_t cap)
	{
		UChar units[2];
		int n = 0;
		U16_APPEND_UNSAFE(units, n, cp);
		char* t = (char*) out;
		const UChar* s = units;
		UErrorCode ec = U_ZERO_ERROR;
		ucnv_reset(cnv);
		ucnv_fromUnicode(cnv, &t, t + cap, &s, units + n, nullptr, TRUE, &ec);
		if (U_FAILURE(ec))
			return 0;
		return t - (char*) out;
	}
};

// The three kinds of context are different handle types: a handle is valid only for the calls of its own kind.
enum ContextKind { kKindTextToUnicode = 1, kKindUnicodeToText, kKindRun };

struct Registry
{
	std::mutex lock;
	std::map<const void*, int> live;
	void add(const void* p, int kind) { std::lock_guard<std::mutex> g(lock); live[p] = kind; }
	bool has(const void* p, int kind) { std::lock_guard<std::mutex> g(lock); auto i = live.find(p); return i != live.end() && i->second == kind; }
	void remove(const void* p) { std::lock_guard<std::mutex> g(lock); live.erase(p); }
};

Registry& registry()
{
	static Registry* r = new Registry;
	return *r;
}

struct Fallback
{
	UnicodeToTextFallbackUPP proc = nullptr;
	OptionBits flags = 0;
	LogicalAddress info = nullptr;
};

}

struct OpaqueTextToUnicodeInfo
{
	Codec codec;
};

struct OpaqueUnicodeToTextInfo
{
	Codec codec;
	Fallback fallback;
};

struct OpaqueUnicodeToTextRunInfo
{
	std::vector<Codec*> codecs;
	std::vector<ScriptCode> scripts;
	Fallback fallback;
	~OpaqueUnicodeToTextRunInfo() { for (Codec* c : codecs) delete c; }
};

namespace
{

// The unicode side of a mapping must name a Unicode encoding; its format is not used (the text is UTF-16).
OSStatus checkMapping(ConstUnicodeMappingPtr mapping)
{
	if (!mapping)
		return paramErr;
	if (!isUnicodeBase(GetTextEncodingBase(mapping->unicodeEncoding)))
		return kTextUnsupportedEncodingErr;
	return noErr;
}

// QUIRK: the control flags are validated per call and an unsupported combination is paramErr. Observed on macOS
// 10.14.4 (tier 2, mac-probes/rl1204-host5/uc2.c, uc4.c): text to Unicode accepts bits 0, 1, 5, 6, 9, 10 and 13;
// Unicode to text accepts bits 0 to 6, 9, 10, 12 and 13; the run calls accept bits 0 to 13 except that
// kUnicodeKeepSameEncodingMask needs kUnicodeTextRunMask. Test: unicode_converter (flags).
const OptionBits kTextToUnicodeFlags = 0x2663;
const OptionBits kUnicodeToTextFlags = 0x367f;
const OptionBits kRunFlags = 0x3fff;

bool flagsValid(OptionBits flags, OptionBits allowed)
{
	return (flags & ~allowed) == 0;
}

bool runFlagsValid(OptionBits flags)
{
	if (!flagsValid(flags, kRunFlags))
		return false;
	return !(flags & kUnicodeKeepSameEncodingMask) || (flags & kUnicodeTextRunMask);
}

// Offsets: the output offset belonging to each requested input offset.
struct Boundary
{
	ByteCount in;
	ByteCount out;
};

void mapOffsets(const std::vector<Boundary>& bounds, ByteCount inEnd, ByteCount outEnd, ItemCount count,
	const ByteOffset* in, ItemCount* oCount, ByteOffset* out)
{
	if (oCount)
		*oCount = out ? count : 0;
	if (!out)
		return;
	for (ItemCount i = 0; i < count; i++)
	{
		ByteCount o = outEnd;
		if (in[i] < inEnd)
		{
			o = 0;
			for (const Boundary& b : bounds)
			{
				if (b.in <= in[i])
					o = b.out;
				else
					break;
			}
		}
		out[i] = o;
	}
}

OSStatus finishOutputStatus(bool full, ByteCount progress, OSStatus status)
{
	if (status != noErr)
		return status;
	if (full)
		return progress ? kTECOutputBufferFullStatus : kTECBufferBelowMinimumSizeErr;
	return noErr;
}

// Text to Unicode; the characters are found one byte at a time so that the amount read is exact.
OSStatus textToUnicode(Codec& codec, ByteCount srcLen, const uint8_t* src, OptionBits flags, ByteCount outLen,
	UniChar* out, ByteCount* oRead, ByteCount* oOut, std::vector<Boundary>* bounds)
{
	// QUIRK: with kUnicodeUseExternalEncodingFormMask the output is big endian and begins with a byte order mark,
	// and the converter keeps producing big endian output (without the mark) for later calls until
	// ChangeTextToUnicodeInfo is called; resetting it does not undo this. Observed on macOS 10.14.4 (tier 2, uc4.c,
	// uc5.c). Test: unicode_converter (external form).
	bool markRequested = (flags & kUnicodeUseExternalEncodingFormMask) != 0;
	if (markRequested)
		codec.bigEndianOut = true;
	bool external = codec.bigEndianOut;
	ByteCount outPos = 0, charStart = 0, i = 0;
	OSStatus status = noErr;
	bool full = false;

	if (!codec.keepState)
		ucnv_reset(codec.cnv);

	auto put = [&](UniChar u) {
		uint8_t* d = (uint8_t*) out + outPos;
		if (external) { d[0] = u >> 8; d[1] = u & 0xff; }
		else *(UniChar*) d = u;
		outPos += 2;
	};

	if (markRequested && srcLen)
	{
		if (outLen < 2)
			full = true;
		else
			put(0xfeff);
	}

	while (!full && i < srcLen)
	{
		UChar tmp[8];
		UChar* tp = tmp;
		const char* sp = (const char*) src + i;
		UErrorCode ec = U_ZERO_ERROR;

		ucnv_toUnicode(codec.cnv, &tp, tmp + 8, &sp, sp + 1, nullptr, FALSE, &ec);
		i++;
		if (U_FAILURE(ec))
		{
			ucnv_reset(codec.cnv);
			status = (codec.singleByte || ec == U_INVALID_CHAR_FOUND) ? kTECUnmappableElementErr : kTextMalformedInputErr;
			i = charStart;
			break;
		}
		size_t n = tp - tmp;
		if (n == 1 && codec.entry->dosControls && charStart + 1 == i
			&& (src[charStart] == 0x1a || src[charStart] == 0x1c || src[charStart] == 0x7f))
			tmp[0] = src[charStart];
		if (n)
		{
			if (outPos + n * 2 > outLen)
			{
				ucnv_reset(codec.cnv);
				full = true;
				i = charStart;
				break;
			}
			if (bounds)
				bounds->push_back({ charStart, outPos });
			for (size_t k = 0; k < n; k++)
				put(tmp[k]);
			charStart = i;
		}
	}
	if (status == noErr && !full && charStart < srcLen)
	{
		// the input ends inside a multibyte character: it is left unread
		ucnv_reset(codec.cnv);
		status = kTECPartialCharErr;
		i = charStart;
	}
	if (!(flags & kUnicodeKeepInfoMask))
		ucnv_reset(codec.cnv);
	else
		codec.keepState = true;

	*oRead = status != noErr || full ? i : srcLen;
	*oOut = outPos;
	return finishOutputStatus(full, outPos, status);
}

// The decoded UTF-16 input of the Unicode to text calls.
struct UnicodeInput
{
	std::vector<UChar> units;
	bool oddByte = false;
	ByteCount skipped = 0; // bytes of a byte order mark
};

UnicodeInput readUnicode(ByteCount len, const UniChar* str, OptionBits flags)
{
	UnicodeInput in;
	size_t count = len / 2;
	in.oddByte = len & 1;
	const uint8_t* b = (const uint8_t*) str;
	if (flags & kUnicodeUseExternalEncodingFormMask)
	{
		// big endian unless the text starts with a byte order mark in the other order
		bool little = count && b[0] == 0xff && b[1] == 0xfe;
		size_t first = 0;
		if (count && ((b[0] == 0xfe && b[1] == 0xff) || little))
			first = 1;
		in.skipped = first * 2;
		for (size_t i = first; i < count; i++)
			in.units.push_back(little ? (b[2 * i] | (b[2 * i + 1] << 8)) : ((b[2 * i] << 8) | b[2 * i + 1]));
	}
	else
	{
		in.units.resize(count);
		memcpy(in.units.data(), str, count * 2);
	}
	return in;
}

// End (in units) of the part of the input that may be converted when the text may continue: the last text
// element (a character with the combining marks that follow it) is kept back.
size_t convertibleEnd(const std::vector<UChar>& u, size_t end, bool unterminated)
{
	if (!unterminated || end == 0)
		return end;
	size_t i = end;
	// QUIRK: an unterminated string withholds its last text element, and a trailing high surrogate extends that to
	// the element before it. Observed on macOS 10.14.4 (tier 2, uc4.c, X4 to X7). Test: unicode_converter (unterminated).
	bool dangling = U16_IS_LEAD(u[i - 1]);
	if (dangling)
		i--;
	while (i > 0)
	{
		size_t p = i;
		UChar32 c;
		U16_PREV(u.data(), 0, p, c);
		i = p;
		int8_t t = u_charType(c);
		if (t != U_NON_SPACING_MARK && t != U_ENCLOSING_MARK && t != U_COMBINING_SPACING_MARK)
			break;
	}
	if (dangling && i > 0)
	{
		size_t p = i;
		UChar32 c;
		U16_PREV(u.data(), 0, p, c);
		i = p;
	}
	return i;
}

// Converts what fits: shared by the plain and the run Unicode to text calls. pick() chooses the codec for the code
// point at hand; it returns null when none can convert it.
struct RunState
{
	std::vector<std::pair<ByteCount, Codec*>> runs;
	ItemCount runCap = 0;
	bool wantRuns = false;
};

OSStatus unicodeToText(const std::vector<Codec*>& codecs, const Fallback& fb, bool textRun, const UnicodeInput& in,
	OptionBits flags, ByteCount outLen, uint8_t* out, ByteCount* oRead, ByteCount* oOut, std::vector<Boundary>* bounds,
	RunState* rs)
{
	size_t units = in.units.size();
	size_t end = convertibleEnd(in.units, units, (flags & kUnicodeStringUnterminatedMask) != 0);
	bool withheld = end < units;
	size_t pos = 0;
	ByteCount outPos = 0;
	OSStatus status = noErr;
	bool full = false, usedFallback = false;
	Codec* current = nullptr;
	Codec* lastUsed = nullptr;
	std::vector<uint8_t> buf(64);
	UnicodeMapping mapping = { 0, 0, kUnicodeUseLatestMapping };

	for (Codec* c : codecs)
		ucnv_reset(c->cnv);

	// without the text run flag, the codec that converts the longest prefix is used for the whole text
	if (!textRun || !rs)
	{
		size_t bestLen = 0;
		Codec* best = nullptr;
		for (Codec* c : codecs)
		{
			size_t p = 0;
			while (p < end)
			{
				UChar32 cp;
				size_t q = p;
				U16_NEXT(in.units.data(), q, end, cp);
				if (U_IS_SURROGATE(cp) || !c->encode(cp, buf.data(), buf.size()))
					break;
				p = q;
			}
			if (!best || p > bestLen)
			{
				best = c;
				bestLen = p;
			}
		}
		current = best;
	}

	while (pos < end)
	{
		UChar32 cp;
		size_t q = pos;
		U16_NEXT(in.units.data(), q, units, cp);
		size_t n = 0;
		Codec* use = nullptr;

		if (U_IS_SURROGATE(cp))
		{
			if (U16_IS_LEAD(cp) && q >= units)
			{
				// the text ends with a lone high surrogate: part of a character that is not there
				status = kTECPartialCharErr;
				break;
			}
			status = kTextMalformedInputErr;
			break;
		}

		if (textRun && rs)
		{
			// the first codec in the order given that can convert the character; with kUnicodeKeepSameEncodingMask
			// the codec of the current run is kept while it can
			if ((flags & kUnicodeKeepSameEncodingMask) && current)
			{
				n = current->encode(cp, buf.data(), buf.size());
				if (n)
					use = current;
			}
			for (size_t k = 0; !use && k < codecs.size(); k++)
			{
				n = codecs[k]->encode(cp, buf.data(), buf.size());
				if (n)
					use = codecs[k];
			}
		}
		else if (current)
		{
			n = current->encode(cp, buf.data(), buf.size());
			if (n)
				use = current;
		}

		if (!use)
		{
			bool ignored = false;
			for (Codec* c : codecs)
				ignored = ignored || c->ignores(cp, pos == 0);
			if (ignored)
			{
				if (bounds)
					bounds->push_back({ in.skipped + pos * 2, outPos });
				pos = q;
				continue;
			}
		}

		if (!use)
		{
			// no codec converts it: the fallbacks, when asked for
			Codec* base = current ? current : (codecs.empty() ? nullptr : codecs[0]);
			bool done = false;
			if ((flags & kUnicodeUseFallbacksMask) && base)
			{
				unsigned seq = fb.proc ? (fb.flags & kUnicodeFallbackSequencingMask) : kUnicodeFallbackDefaultOnly;
				for (int attempt = 0; attempt < 2 && !done; attempt++)
				{
					bool custom = (seq == kUnicodeFallbackCustomOnly) || (seq == kUnicodeFallbackCustomFirst && attempt == 0)
						|| (seq == kUnicodeFallbackDefaultFirst && attempt == 1);
					if (attempt == 1 && seq <= kUnicodeFallbackCustomOnly)
						break;
					if (custom && fb.proc)
					{
						UChar src[2];
						int sn = 0;
						U16_APPEND_UNSAFE(src, sn, cp);
						ByteCount srcConv = 0, destConv = 0;
						mapping.otherEncoding = base->encoding;
						if (InvokeUnicodeToTextFallbackUPP(src, sn * 2, &srcConv, buf.data(), buf.size(), &destConv, fb.info, &mapping,
							fb.proc) == noErr && destConv > 0)
						{
							n = destConv;
							done = true;
						}
					}
					else if (!custom)
					{
						n = base->encode('?', buf.data(), buf.size());
						done = n != 0;
					}
				}
			}
			if (!done)
			{
				status = kTECUnmappableElementErr;
				break;
			}
			usedFallback = true;
			use = base;
		}

		if (outPos + n > outLen)
		{
			full = true;
			break;
		}
		if (rs && use != lastUsed)
		{
			if (rs->runs.size() >= rs->runCap)
			{
				status = kTECArrayFullErr;
				break;
			}
			rs->runs.push_back({ outPos, use });
		}
		lastUsed = use;
		current = use;
		if (bounds)
			bounds->push_back({ in.skipped + pos * 2, outPos });
		memcpy(out + outPos, buf.data(), n);
		outPos += n;
		pos = q;
	}

	if (status == noErr && !full && pos == end && in.oddByte && !withheld)
		status = kTECPartialCharErr;
	if (status == noErr && !full && withheld)
		status = kTECIncompleteElementErr;
	if (status == noErr && usedFallback)
		status = kTECUsedFallbacksStatus;

	*oRead = in.skipped + pos * 2;
	*oOut = outPos;
	if (full && status == noErr)
		return finishOutputStatus(true, outPos, noErr);
	return status;
}

}

// ---- fallback procedure UPPs

UnicodeToTextFallbackUPP NewUnicodeToTextFallbackUPP(UnicodeToTextFallbackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeUnicodeToTextFallbackUPP(UnicodeToTextFallbackUPP userUPP)
{
}

OSStatus InvokeUnicodeToTextFallbackUPP(UniChar* iSrcUniStr, ByteCount iSrcUniStrLen, ByteCount* oSrcConvLen,
	TextPtr oDestStr, ByteCount iDestStrLen, ByteCount* oDestConvLen, LogicalAddress iInfoPtr,
	ConstUnicodeMappingPtr iUnicodeMappingPtr, UnicodeToTextFallbackUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(iSrcUniStr, iSrcUniStrLen, oSrcConvLen, oDestStr, iDestStrLen, oDestConvLen, iInfoPtr, iUnicodeMappingPtr);
}

// ---- creation and disposal

OSStatus CreateTextToUnicodeInfo(ConstUnicodeMappingPtr iUnicodeMapping, TextToUnicodeInfo* oTextToUnicodeInfo)
{
	OSStatus err = checkMapping(iUnicodeMapping);
	if (err != noErr)
		return err;
	if (!oTextToUnicodeInfo)
		return paramErr;
	OpaqueTextToUnicodeInfo* info = new OpaqueTextToUnicodeInfo;
	err = info->codec.open(iUnicodeMapping->otherEncoding);
	if (err != noErr)
	{
		delete info;
		return err;
	}
	registry().add(info, kKindTextToUnicode);
	*oTextToUnicodeInfo = info;
	return noErr;
}

const char* tableConverterName(TextEncodingBase base)
{
	const EncodingEntry* entry = entryFor(base);
	return entry ? entry->icuName : nullptr;
}

const TextEncodingBase* tableEncodingAt(ItemCount index)
{
	return index < sizeof(g_encodings) / sizeof(*g_encodings) ? &g_encodings[index].base : nullptr;
}

OSStatus CreateTextToUnicodeInfoByEncoding(TextEncoding iEncoding, TextToUnicodeInfo* oTextToUnicodeInfo)
{
	UnicodeMapping m = { CreateTextEncoding(kTextEncodingUnicodeDefault, 0, 0), iEncoding, kUnicodeUseLatestMapping };
	return CreateTextToUnicodeInfo(&m, oTextToUnicodeInfo);
}

OSStatus CreateUnicodeToTextInfo(ConstUnicodeMappingPtr iUnicodeMapping, UnicodeToTextInfo* oUnicodeToTextInfo)
{
	OSStatus err = checkMapping(iUnicodeMapping);
	if (err != noErr)
		return err;
	if (!oUnicodeToTextInfo)
		return paramErr;
	OpaqueUnicodeToTextInfo* info = new OpaqueUnicodeToTextInfo;
	err = info->codec.open(iUnicodeMapping->otherEncoding);
	if (err != noErr)
	{
		delete info;
		return err;
	}
	registry().add(info, kKindUnicodeToText);
	*oUnicodeToTextInfo = info;
	return noErr;
}

OSStatus CreateUnicodeToTextInfoByEncoding(TextEncoding iEncoding, UnicodeToTextInfo* oUnicodeToTextInfo)
{
	UnicodeMapping m = { CreateTextEncoding(kTextEncodingUnicodeDefault, 0, 0), iEncoding, kUnicodeUseLatestMapping };
	return CreateUnicodeToTextInfo(&m, oUnicodeToTextInfo);
}

namespace
{

// QUIRK: the encodings reported in the runs of a run conversion carry the variant of the script's own encoding
// (Roman and Greek variant 2, Cyrillic variant 3) when the encoding was given without a variant. Observed on
// macOS 10.14.4 (tier 2, uc2.c A1, A3, B1; uc4.c). Test: unicode_converter (runs).
TextEncoding reportedEncoding(TextEncoding enc)
{
	if (GetTextEncodingVariant(enc) != 0)
		return enc;
	switch (GetTextEncodingBase(enc))
	{
		case kTextEncodingMacRoman:
		case kTextEncodingMacGreek:
			return CreateTextEncoding(GetTextEncodingBase(enc), 2, GetTextEncodingFormat(enc));
		case kTextEncodingMacCyrillic:
			return CreateTextEncoding(GetTextEncodingBase(enc), 3, GetTextEncodingFormat(enc));
	}
	return enc;
}

OSStatus createRunInfo(ItemCount count, const TextEncoding* encodings, const ScriptCode* scripts,
	UnicodeToTextRunInfo* out)
{
	if (!out || (count && !encodings))
		return paramErr;
	OpaqueUnicodeToTextRunInfo* info = new OpaqueUnicodeToTextRunInfo;
	for (ItemCount i = 0; i < count; i++)
	{
		Codec* c = new Codec;
		OSStatus err = c->open(encodings[i]);
		if (err != noErr)
		{
			delete c;
			delete info;
			return err;
		}
		info->codecs.push_back(c);
		info->scripts.push_back(scripts ? scripts[i] : (GetTextEncodingBase(encodings[i]) < 0x100 ? (ScriptCode) GetTextEncodingBase(encodings[i]) : 0));
	}
	registry().add(info, kKindRun);
	*out = info;
	return noErr;
}

}

OSStatus CreateUnicodeToTextRunInfo(ItemCount iNumberOfMappings, const UnicodeMapping iUnicodeMappings[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo)
{
	std::vector<TextEncoding> encs;
	if (iNumberOfMappings && !iUnicodeMappings)
		return paramErr;
	for (ItemCount i = 0; i < iNumberOfMappings; i++)
	{
		OSStatus err = checkMapping(&iUnicodeMappings[i]);
		if (err != noErr)
			return err;
		encs.push_back(iUnicodeMappings[i].otherEncoding);
	}
	return createRunInfo(iNumberOfMappings, encs.data(), nullptr, oUnicodeToTextInfo);
}

OSStatus CreateUnicodeToTextRunInfoByEncoding(ItemCount iNumberOfEncodings, const TextEncoding iEncodings[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo)
{
	return createRunInfo(iNumberOfEncodings, iEncodings, nullptr, oUnicodeToTextInfo);
}

OSStatus CreateUnicodeToTextRunInfoByScriptCode(ItemCount iNumberOfScriptCodes, const ScriptCode iScripts[],
	UnicodeToTextRunInfo* oUnicodeToTextInfo)
{
	std::vector<TextEncoding> encs;
	if (iNumberOfScriptCodes && !iScripts)
		return paramErr;
	for (ItemCount i = 0; i < iNumberOfScriptCodes; i++)
	{
		TextEncoding enc;
		if (UpgradeScriptInfoToTextEncoding(iScripts[i], 0, 0, nullptr, &enc) != noErr)
			return kTextUnsupportedEncodingErr;
		encs.push_back(enc);
	}
	return createRunInfo(iNumberOfScriptCodes, encs.data(), iScripts, oUnicodeToTextInfo);
}

OSStatus ChangeTextToUnicodeInfo(TextToUnicodeInfo ioTextToUnicodeInfo, ConstUnicodeMappingPtr iUnicodeMapping)
{
	if (!ioTextToUnicodeInfo || !registry().has(ioTextToUnicodeInfo, kKindTextToUnicode))
		return paramErr;
	OSStatus err = checkMapping(iUnicodeMapping);
	if (err != noErr)
		return err;
	return ioTextToUnicodeInfo->codec.open(iUnicodeMapping->otherEncoding);
}

OSStatus ChangeUnicodeToTextInfo(UnicodeToTextInfo ioUnicodeToTextInfo, ConstUnicodeMappingPtr iUnicodeMapping)
{
	if (!ioUnicodeToTextInfo || !registry().has(ioUnicodeToTextInfo, kKindUnicodeToText))
		return paramErr;
	OSStatus err = checkMapping(iUnicodeMapping);
	if (err != noErr)
		return err;
	return ioUnicodeToTextInfo->codec.open(iUnicodeMapping->otherEncoding);
}

OSStatus DisposeTextToUnicodeInfo(TextToUnicodeInfo* ioTextToUnicodeInfo)
{
	if (!ioTextToUnicodeInfo || !*ioTextToUnicodeInfo || !registry().has(*ioTextToUnicodeInfo, kKindTextToUnicode))
		return paramErr;
	registry().remove(*ioTextToUnicodeInfo);
	delete *ioTextToUnicodeInfo;
	*ioTextToUnicodeInfo = nullptr;
	return noErr;
}

OSStatus DisposeUnicodeToTextInfo(UnicodeToTextInfo* ioUnicodeToTextInfo)
{
	if (!ioUnicodeToTextInfo || !*ioUnicodeToTextInfo || !registry().has(*ioUnicodeToTextInfo, kKindUnicodeToText))
		return paramErr;
	registry().remove(*ioUnicodeToTextInfo);
	delete *ioUnicodeToTextInfo;
	*ioUnicodeToTextInfo = nullptr;
	return noErr;
}

OSStatus DisposeUnicodeToTextRunInfo(UnicodeToTextRunInfo* ioUnicodeToTextRunInfo)
{
	if (!ioUnicodeToTextRunInfo || !*ioUnicodeToTextRunInfo || !registry().has(*ioUnicodeToTextRunInfo, kKindRun))
		return paramErr;
	registry().remove(*ioUnicodeToTextRunInfo);
	delete *ioUnicodeToTextRunInfo;
	*ioUnicodeToTextRunInfo = nullptr;
	return noErr;
}

OSStatus ResetTextToUnicodeInfo(TextToUnicodeInfo ioTextToUnicodeInfo)
{
	if (!ioTextToUnicodeInfo || !registry().has(ioTextToUnicodeInfo, kKindTextToUnicode))
		return paramErr;
	ioTextToUnicodeInfo->codec.reset();
	return noErr;
}

OSStatus ResetUnicodeToTextInfo(UnicodeToTextInfo ioUnicodeToTextInfo)
{
	if (!ioUnicodeToTextInfo || !registry().has(ioUnicodeToTextInfo, kKindUnicodeToText))
		return paramErr;
	ioUnicodeToTextInfo->codec.reset();
	return noErr;
}

OSStatus ResetUnicodeToTextRunInfo(UnicodeToTextRunInfo ioUnicodeToTextRunInfo)
{
	if (!ioUnicodeToTextRunInfo || !registry().has(ioUnicodeToTextRunInfo, kKindRun))
		return paramErr;
	for (Codec* c : ioUnicodeToTextRunInfo->codecs)
		c->reset();
	return noErr;
}

// ---- conversion

OSStatus ConvertFromTextToUnicode(TextToUnicodeInfo iTextToUnicodeInfo, ByteCount iSourceLen,
	ConstLogicalAddress iSourceStr, OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oSourceRead,
	ByteCount* oUnicodeLen, UniChar oUnicodeStr[])
{
	// QUIRK: the output counts are cleared before the arguments are checked, so a call that fails with paramErr leaves
	// them at zero. Observed on macOS 10.14.4 (tier 2, uc1.c T17, uc4.c). Test: unicode_converter (flags).
	if (oSourceRead)
		*oSourceRead = 0;
	if (oUnicodeLen)
		*oUnicodeLen = 0;
	if (!iTextToUnicodeInfo || !registry().has(iTextToUnicodeInfo, kKindTextToUnicode) || !oSourceRead || !oUnicodeLen)
		return paramErr;
	if (!flagsValid(iControlFlags, kTextToUnicodeFlags) || (iSourceLen && !iSourceStr)
		|| (iOutputBufLen && !oUnicodeStr) || (iOffsetCount && !iOffsetArray))
		return paramErr;
	std::vector<Boundary> bounds;
	OSStatus err = textToUnicode(iTextToUnicodeInfo->codec, iSourceLen, (const uint8_t*) iSourceStr, iControlFlags,
		iOutputBufLen, oUnicodeStr, oSourceRead, oUnicodeLen, &bounds);
	mapOffsets(bounds, *oSourceRead, *oUnicodeLen, iOffsetCount, iOffsetArray, oOffsetCount, oOffsetArray);
	return err;
}

OSStatus ConvertFromUnicodeToText(UnicodeToTextInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr)
{
	if (oInputRead)
		*oInputRead = 0;
	if (oOutputLen)
		*oOutputLen = 0;
	if (!iUnicodeToTextInfo || !registry().has(iUnicodeToTextInfo, kKindUnicodeToText) || !oInputRead || !oOutputLen)
		return paramErr;
	if (!flagsValid(iControlFlags, kUnicodeToTextFlags) || (iUnicodeLen && !iUnicodeStr)
		|| (iOutputBufLen && !oOutputStr) || (iOffsetCount && !iOffsetArray))
		return paramErr;
	UnicodeInput in = readUnicode(iUnicodeLen, iUnicodeStr, iControlFlags);
	std::vector<Boundary> bounds;
	std::vector<Codec*> codecs = { &iUnicodeToTextInfo->codec };
	OSStatus err = unicodeToText(codecs, iUnicodeToTextInfo->fallback, false, in, iControlFlags, iOutputBufLen,
		(uint8_t*) oOutputStr, oInputRead, oOutputLen, &bounds, nullptr);
	// the amount read counts the bytes of the input as given (the byte order mark of the external form included)
	mapOffsets(bounds, *oInputRead, *oOutputLen, iOffsetCount, iOffsetArray, oOffsetCount, oOffsetArray);
	return err;
}

namespace
{

OSStatus convertRun(UnicodeToTextRunInfo info, ByteCount len, const UniChar* str, OptionBits flags, ItemCount offCount,
	const ByteOffset* offs, ItemCount* oOffCount, ByteOffset* oOffs, ByteCount outLen, ByteCount* oRead,
	ByteCount* oOut, LogicalAddress out, ItemCount runCap, ItemCount* oRunCount, void* runs, bool script)
{
	if (oRead)
		*oRead = 0;
	if (oOut)
		*oOut = 0;
	if (oRunCount)
		*oRunCount = 0;
	if (!info || !registry().has(info, kKindRun) || !oRead || !oOut || !oRunCount || !runs || runCap == 0)
		return paramErr;
	if (!runFlagsValid(flags) || (len && !str) || (outLen && !out) || (offCount && !offs))
		return paramErr;
	UnicodeInput in = readUnicode(len, str, flags);
	std::vector<Boundary> bounds;
	RunState rs;
	rs.runCap = runCap;
	rs.wantRuns = true;
	OSStatus err = unicodeToText(info->codecs, info->fallback, (flags & kUnicodeTextRunMask) != 0, in, flags, outLen,
		(uint8_t*) out, oRead, oOut, &bounds, &rs);
	*oRunCount = rs.runs.size();
	for (size_t i = 0; i < rs.runs.size(); i++)
	{
		size_t k = 0;
		while (k < info->codecs.size() && info->codecs[k] != rs.runs[i].second)
			k++;
		if (script)
		{
			ScriptCodeRun r;
			memset(&r, 0, sizeof r);
			r.offset = rs.runs[i].first;
			r.script = info->scripts[k];
			((ScriptCodeRun*) runs)[i] = r;
		}
		else
		{
			TextEncodingRun r;
			memset(&r, 0, sizeof r);
			r.offset = rs.runs[i].first;
			r.textEncoding = reportedEncoding(rs.runs[i].second->encoding);
			((TextEncodingRun*) runs)[i] = r;
		}
	}
	mapOffsets(bounds, *oRead, *oOut, offCount, offs, oOffCount, oOffs);
	return err;
}

}

OSStatus ConvertFromUnicodeToTextRun(UnicodeToTextRunInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr, ItemCount iEncodingRunBufLen, ItemCount* oEncodingRunOutLen,
	TextEncodingRun oEncodingRuns[])
{
	return convertRun(iUnicodeToTextInfo, iUnicodeLen, iUnicodeStr, iControlFlags, iOffsetCount, iOffsetArray, oOffsetCount,
		oOffsetArray, iOutputBufLen, oInputRead, oOutputLen, oOutputStr, iEncodingRunBufLen, oEncodingRunOutLen,
		oEncodingRuns, false);
}

OSStatus ConvertFromUnicodeToScriptCodeRun(UnicodeToTextRunInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], OptionBits iControlFlags, ItemCount iOffsetCount, const ByteOffset iOffsetArray[],
	ItemCount* oOffsetCount, ByteOffset oOffsetArray[], ByteCount iOutputBufLen, ByteCount* oInputRead,
	ByteCount* oOutputLen, LogicalAddress oOutputStr, ItemCount iScriptRunBufLen, ItemCount* oScriptRunOutLen,
	ScriptCodeRun oScriptCodeRuns[])
{
	return convertRun(iUnicodeToTextInfo, iUnicodeLen, iUnicodeStr, iControlFlags, iOffsetCount, iOffsetArray, oOffsetCount,
		oOffsetArray, iOutputBufLen, oInputRead, oOutputLen, oOutputStr, iScriptRunBufLen, oScriptRunOutLen,
		oScriptCodeRuns, true);
}

OSStatus SetFallbackUnicodeToText(UnicodeToTextInfo iUnicodeToTextInfo, UnicodeToTextFallbackUPP iFallback,
	OptionBits iControlFlags, LogicalAddress iInfoPtr)
{
	if (!iUnicodeToTextInfo || !registry().has(iUnicodeToTextInfo, kKindUnicodeToText))
		return paramErr;
	iUnicodeToTextInfo->fallback.proc = iFallback;
	iUnicodeToTextInfo->fallback.flags = iControlFlags;
	iUnicodeToTextInfo->fallback.info = iInfoPtr;
	return noErr;
}

OSStatus SetFallbackUnicodeToTextRun(UnicodeToTextRunInfo iUnicodeToTextRunInfo, UnicodeToTextFallbackUPP iFallback,
	OptionBits iControlFlags, LogicalAddress iInfoPtr)
{
	if (!iUnicodeToTextRunInfo || !registry().has(iUnicodeToTextRunInfo, kKindRun))
		return paramErr;
	iUnicodeToTextRunInfo->fallback.proc = iFallback;
	iUnicodeToTextRunInfo->fallback.flags = iControlFlags;
	iUnicodeToTextRunInfo->fallback.info = iInfoPtr;
	return noErr;
}

// ---- truncation, Pascal strings

OSStatus TruncateForTextToUnicode(ConstTextToUnicodeInfo iTextToUnicodeInfo, ByteCount iSourceLen,
	ConstLogicalAddress iSourceStr, ByteCount iMaxLen, ByteCount* oTruncatedLen)
{
	if (!iTextToUnicodeInfo || !registry().has(iTextToUnicodeInfo, kKindTextToUnicode) || !oTruncatedLen || (iSourceLen && !iSourceStr))
		return paramErr;
	// the longest prefix of at most iMaxLen bytes that holds whole characters, found with a scratch converter
	OpaqueTextToUnicodeInfo scratch;
	if (scratch.codec.open(iTextToUnicodeInfo->codec.encoding) != noErr)
		return kTextUnsupportedEncodingErr;
	ByteCount limit = iSourceLen < iMaxLen ? iSourceLen : iMaxLen, charStart = 0;
	for (ByteCount i = 0; i < limit; i++)
	{
		UChar tmp[8], *tp = tmp;
		const char* sp = (const char*) iSourceStr + i;
		UErrorCode ec = U_ZERO_ERROR;
		ucnv_toUnicode(scratch.codec.cnv, &tp, tmp + 8, &sp, sp + 1, nullptr, FALSE, &ec);
		if (U_FAILURE(ec))
			break;
		if (tp != tmp)
			charStart = i + 1;
	}
	*oTruncatedLen = charStart;
	return noErr;
}

OSStatus TruncateForUnicodeToText(ConstUnicodeToTextInfo iUnicodeToTextInfo, ByteCount iSourceLen,
	const UniChar iSourceStr[], OptionBits iControlFlags, ByteCount iMaxLen, ByteCount* oTruncatedLen)
{
	if (!iUnicodeToTextInfo || !registry().has(iUnicodeToTextInfo, kKindUnicodeToText) || !oTruncatedLen || (iSourceLen && !iSourceStr))
		return paramErr;
	// the longest prefix of at most iMaxLen bytes that does not split a surrogate pair
	size_t units = (iSourceLen < iMaxLen ? iSourceLen : iMaxLen) / 2;
	if (units && U16_IS_LEAD(iSourceStr[units - 1]))
		units--;
	*oTruncatedLen = units * 2;
	return noErr;
}

OSStatus ConvertFromPStringToUnicode(TextToUnicodeInfo iTextToUnicodeInfo, ConstStr255Param iPascalStr,
	ByteCount iOutputBufLen, ByteCount* oUnicodeLen, UniChar oUnicodeStr[])
{
	if (!iPascalStr || !oUnicodeLen)
		return paramErr;
	ByteCount read;
	return ConvertFromTextToUnicode(iTextToUnicodeInfo, iPascalStr[0], iPascalStr + 1, 0, 0, nullptr, nullptr, nullptr,
		iOutputBufLen, &read, oUnicodeLen, oUnicodeStr);
}

OSStatus ConvertFromUnicodeToPString(UnicodeToTextInfo iUnicodeToTextInfo, ByteCount iUnicodeLen,
	const UniChar iUnicodeStr[], Str255 oPascalStr)
{
	if (!oPascalStr)
		return paramErr;
	ByteCount read, written;
	// QUIRK: the string conversion to a Pascal string substitutes characters that the encoding does not have, and
	// reports it with kTECUsedFallbacksStatus. Observed on macOS 10.14.4 (tier 2, uc1.c T11). Test: unicode_converter.
	OSStatus err = ConvertFromUnicodeToText(iUnicodeToTextInfo, iUnicodeLen, iUnicodeStr, kUnicodeUseFallbacksMask, 0,
		nullptr, nullptr, nullptr, 255, &read, &written, oPascalStr + 1);
	oPascalStr[0] = err == noErr || err == kTECUsedFallbacksStatus || err == kTECOutputBufferFullStatus ? written : 0;
	return err;
}

// ---- the mapping catalogue

namespace
{

std::vector<UnicodeMapping> catalogue(OptionBits filter, ConstUnicodeMappingPtr find)
{
	static const TextEncodingVariant unicodeVariants[] = { kUnicodeNoSubset, kUnicodeHFSPlusDecompVariant, kUnicodeHFSPlusCompVariant };
	std::vector<UnicodeMapping> all;
	for (const EncodingEntry& e : g_encodings)
	{
		for (TextEncodingVariant v : unicodeVariants)
		{
			UnicodeMapping m = { CreateTextEncoding(kTextEncodingUnicodeDefault, v, kUnicode16BitFormat),
				CreateTextEncoding(e.base, 0, 0), kUnicodeUseHFSPlusMapping };
			if (find)
			{
				if ((filter & kUnicodeMatchUnicodeBaseMask) && GetTextEncodingBase(m.unicodeEncoding) != GetTextEncodingBase(find->unicodeEncoding))
					continue;
				if ((filter & kUnicodeMatchUnicodeVariantMask) && GetTextEncodingVariant(m.unicodeEncoding) != GetTextEncodingVariant(find->unicodeEncoding))
					continue;
				if ((filter & kUnicodeMatchUnicodeFormatMask) && GetTextEncodingFormat(m.unicodeEncoding) != GetTextEncodingFormat(find->unicodeEncoding))
					continue;
				if ((filter & kUnicodeMatchOtherBaseMask) && GetTextEncodingBase(m.otherEncoding) != GetTextEncodingBase(find->otherEncoding))
					continue;
				if ((filter & kUnicodeMatchOtherVariantMask) && GetTextEncodingVariant(m.otherEncoding) != GetTextEncodingVariant(find->otherEncoding))
					continue;
				if ((filter & kUnicodeMatchOtherFormatMask) && GetTextEncodingFormat(m.otherEncoding) != GetTextEncodingFormat(find->otherEncoding))
					continue;
			}
			all.push_back(m);
		}
	}
	return all;
}

}

OSStatus CountUnicodeMappings(OptionBits iFilter, ConstUnicodeMappingPtr iFindMapping, ItemCount* oActualCount)
{
	if (!oActualCount || (iFilter && !iFindMapping))
		return paramErr;
	*oActualCount = catalogue(iFilter, iFindMapping).size();
	return noErr;
}

OSStatus QueryUnicodeMappings(OptionBits iFilter, ConstUnicodeMappingPtr iFindMapping, ItemCount iMaxCount,
	ItemCount* oActualCount, UnicodeMapping oReturnedMappings[])
{
	if (!oActualCount || (iFilter && !iFindMapping) || (iMaxCount && !oReturnedMappings))
		return paramErr;
	std::vector<UnicodeMapping> all = catalogue(iFilter, iFindMapping);
	*oActualCount = all.size();
	for (ItemCount i = 0; i < iMaxCount && i < all.size(); i++)
		oReturnedMappings[i] = all[i];
	return all.size() > iMaxCount ? kTECArrayFullErr : noErr;
}
