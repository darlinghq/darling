// Copyright (C) 2026 Lubos Dolezel
//
// Unicode Converter (CarbonCore): contexts, text to Unicode, Unicode to text, runs, truncation, Pascal strings.
// The expected values were observed on macOS 10.14.4 (i386 and x86_64); the lines tagged QUIRK cover behaviour the
// documentation does not state.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kRoman = 0, kJapanese = 1, kCyrillic = 7, kLatin2 = 0x202, kUS_ASCII = 0x600, kDOSLatinUS = 0x400 };
#define U16 CreateTextEncoding(0x100, 0, 0)

static OSStatus t2u(TextToUnicodeInfo i, const void* s, ByteCount n, OptionBits f, ByteCount cap, ByteCount* rd, ByteCount* ul, UniChar* out)
{
	return ConvertFromTextToUnicode(i, n, s, f, 0, NULL, NULL, NULL, cap, rd, ul, out);
}
static OSStatus u2t(UnicodeToTextInfo i, const UniChar* s, ByteCount n, OptionBits f, ByteCount cap, ByteCount* rd, ByteCount* ol, void* out)
{
	return ConvertFromUnicodeToText(i, n, s, f, 0, NULL, NULL, NULL, cap, rd, ol, out);
}

int main(void)
{
	TextToUnicodeInfo roman = NULL, sjis = NULL;
	UnicodeToTextInfo toRoman = NULL, toLatin2 = NULL, toDos = NULL;
	UniChar ub[64];
	unsigned char tb[128];
	ByteCount rd, ul;
	OSStatus e;

	setbuf(stdout, NULL);
	CHECK(CreateTextToUnicodeInfoByEncoding(kRoman, &roman) == noErr && roman);
	CHECK(CreateTextToUnicodeInfoByEncoding(kJapanese, &sjis) == noErr);
	CHECK(CreateUnicodeToTextInfoByEncoding(kRoman, &toRoman) == noErr);
	CHECK(CreateUnicodeToTextInfoByEncoding(kLatin2, &toLatin2) == noErr);
	CHECK(CreateUnicodeToTextInfoByEncoding(kDOSLatinUS, &toDos) == noErr);

	// text to Unicode
	{ const unsigned char s[] = { 'c', 'a', 'f', 0x8e };
	  e = t2u(roman, s, 4, 0, 100, &rd, &ul, ub); CHECK(e == noErr && rd == 4 && ul == 8 && ub[3] == 0xe9);
	  e = t2u(roman, s, 4, 0, 4, &rd, &ul, ub); CHECK(e == kTECOutputBufferFullStatus && rd == 2 && ul == 4);
	  e = t2u(roman, s, 4, 0, 1, &rd, &ul, ub); CHECK(e == kTECBufferBelowMinimumSizeErr && rd == 0 && ul == 0);
	  e = t2u(roman, s, 0, 0, 10, &rd, &ul, ub); CHECK(e == noErr && rd == 0 && ul == 0);
	  e = t2u(roman, s, 4, 0, 3, &rd, &ul, ub); CHECK(e == kTECOutputBufferFullStatus && rd == 1 && ul == 2); // an odd capacity
	  ByteOffset in[2] = { 1, 3 }, out[4] = { 77, 77, 77, 77 }; ItemCount no = 9;
	  e = ConvertFromTextToUnicode(roman, 4, s, 0, 2, in, &no, out, 100, &rd, &ul, ub); CHECK(e == noErr && no == 2 && out[0] == 2 && out[1] == 6 && out[2] == 77);
	  e = t2u(NULL, s, 4, 0, 100, &rd, &ul, ub); CHECK(e == paramErr && rd == 0 && ul == 0);
	  e = t2u(roman, NULL, 4, 0, 100, &rd, &ul, ub); CHECK(e == paramErr);
	  e = ConvertFromTextToUnicode(roman, 4, s, 0, 0, NULL, NULL, NULL, 100, NULL, &ul, ub); CHECK(e == paramErr);
	  // QUIRK: the flags are checked per call (bits 2 to 4, 7, 8, 11, 12, 14 and 15 are refused by text to Unicode)
	  { int bad[] = { 2, 3, 4, 7, 8, 11, 12, 14, 15 }, good[] = { 0, 1, 5, 6, 9, 10 };
	    for (unsigned k = 0; k < sizeof bad / sizeof bad[0]; k++) { e = t2u(roman, s, 4, 1u << bad[k], 100, &rd, &ul, ub); CHECK(e == paramErr && ul == 0); }
	    for (unsigned k = 0; k < sizeof good / sizeof good[0]; k++) { e = t2u(roman, s, 4, 1u << good[k], 100, &rd, &ul, ub); CHECK(e == noErr && ul == 8); } }
	  // QUIRK: the external form is big endian and starts with a byte order mark
	  { const unsigned char ab[] = { 'a', 'b' }; e = t2u(roman, ab, 2, 1u << 13, 100, &rd, &ul, ub);
	    CHECK(e == noErr && ul == 6 && memcmp(ub, "\xfe\xff\x00\x61\x00\x62", 6) == 0);
	    // and the converter then stays big endian (no mark) until it is changed; a reset does not undo it
	    e = t2u(roman, ab, 2, 0, 100, &rd, &ul, ub); CHECK(e == noErr && ul == 4 && memcmp(ub, "\x00\x61\x00\x62", 4) == 0);
	    ResetTextToUnicodeInfo(roman);
	    e = t2u(roman, ab, 2, 0, 100, &rd, &ul, ub); CHECK(e == noErr && ul == 4 && memcmp(ub, "\x00\x61\x00\x62", 4) == 0);
	    { UnicodeMapping m; m.unicodeEncoding = U16; m.otherEncoding = kRoman; m.mappingVersion = kUnicodeUseLatestMapping;
	      CHECK(ChangeTextToUnicodeInfo(roman, &m) == noErr);
	      e = t2u(roman, ab, 2, 0, 100, &rd, &ul, ub); CHECK(e == noErr && ul == 4 && ub[0] == 0x61 && ub[1] == 0x62); } }
	}
	// multibyte text: a partial character at the end is left unread, an invalid second byte is malformed input
	{ const unsigned char sj[] = { 'A', 0x82, 0xa0, 0x82 };
	  e = t2u(sjis, sj, 4, 0, 100, &rd, &ul, ub); CHECK(e == kTECPartialCharErr && rd == 3 && ul == 4 && ub[0] == 'A' && ub[1] == 0x3042);
	  e = t2u(sjis, sj, 4, kUnicodeKeepInfoMask, 100, &rd, &ul, ub); CHECK(e == kTECPartialCharErr && rd == 3);
	  { const unsigned char bad[] = { 0x81, 0x20, 'x' }; e = t2u(sjis, bad, 3, 0, 100, &rd, &ul, ub); CHECK(e == kTextMalformedInputErr && rd == 0 && ul == 0); }
	  ByteCount t;
	  e = TruncateForTextToUnicode(sjis, 4, sj, 3, &t); CHECK(e == noErr && t == 3);
	  e = TruncateForTextToUnicode(sjis, 4, sj, 2, &t); CHECK(e == noErr && t == 1);
	  e = TruncateForTextToUnicode(sjis, 4, sj, 100, &t); CHECK(e == noErr && t == 3);
	}
	// Unicode to text
	{ UniChar s[] = { 'A', 0x20ac, 0xe9, 0x4e2d, 'z' }; ByteCount ol;
	  e = u2t(toRoman, s, 10, 0, 100, &rd, &ol, tb); CHECK(e == kTECUnmappableElementErr && rd == 6 && ol == 3 && memcmp(tb, "\x41\xdb\x8e", 3) == 0);
	  e = u2t(toRoman, s, 10, kUnicodeUseFallbacksMask, 100, &rd, &ol, tb); CHECK(e == kTECUsedFallbacksStatus && rd == 10 && ol == 5 && memcmp(tb, "\x41\xdb\x8e\x3f\x7a", 5) == 0);
	  e = u2t(toRoman, s, 10, 0, 2, &rd, &ol, tb); CHECK(e == kTECOutputBufferFullStatus && rd == 4 && ol == 2);
	  { UniChar d[] = { 'e', 0x301, 'a' }; e = u2t(toRoman, d, 6, 0, 100, &rd, &ol, tb); CHECK(e == kTECUnmappableElementErr && rd == 2 && ol == 1); }
	  { UniChar odd[] = { 'a' }; e = u2t(toRoman, odd, 1, 0, 100, &rd, &ol, tb); CHECK(e == kTECPartialCharErr && rd == 0 && ol == 0); }
	  { UniChar hi[] = { 'a', 0xd83d }; e = u2t(toRoman, hi, 4, 0, 100, &rd, &ol, tb); CHECK(e == kTECPartialCharErr && rd == 2 && ol == 1); }
	  { UniChar lo[] = { 0xdc00 }; e = u2t(toRoman, lo, 2, 0, 100, &rd, &ol, tb); CHECK(e == kTextMalformedInputErr && rd == 0); }
	  { UniChar ab[] = { 'a', 'b' }; e = u2t(toRoman, ab, 4, 0, 2, &rd, &ol, tb); CHECK(e == noErr && rd == 4 && ol == 2); } // exact fit
	  { ByteOffset in[2] = { 2, 6 }, out[4] = { 77, 77, 77, 77 }; ItemCount no = 9;
	    e = ConvertFromUnicodeToText(toRoman, 10, s, 0, 2, in, &no, out, 100, &rd, &ol, tb); CHECK(e == kTECUnmappableElementErr && no == 2 && out[0] == 1 && out[1] == 3); }
	  { ByteCount t; e = TruncateForUnicodeToText(toRoman, 10, s, 0, 3, &t); CHECK(e == noErr && t == 2);
	    e = TruncateForUnicodeToText(toRoman, 10, s, 0, 0, &t); CHECK(e == noErr && t == 0); }
	  // QUIRK: with kUnicodeStringUnterminatedMask the last text element is withheld
	  { UniChar x[] = { 'a', 'b', 'c' }; e = u2t(toRoman, x, 6, kUnicodeStringUnterminatedMask, 100, &rd, &ol, tb); CHECK(e == kTECIncompleteElementErr && rd == 4 && ol == 2);
	    UniChar one[] = { 'a' }; e = u2t(toRoman, one, 2, kUnicodeStringUnterminatedMask, 100, &rd, &ol, tb); CHECK(e == kTECIncompleteElementErr && rd == 0 && ol == 0);
	    UniChar ec[] = { 'a', 'e', 0x301 }; e = u2t(toRoman, ec, 6, kUnicodeStringUnterminatedMask, 100, &rd, &ol, tb); CHECK(e == kTECIncompleteElementErr && rd == 2 && ol == 1); }
	  // QUIRK: flags refused by Unicode to text: bits 7, 8, 11, 14 and 15
	  { UniChar a[] = { 'a' }; int bad[] = { 7, 8, 11, 14, 15 }, good[] = { 0, 1, 2, 3, 4, 5, 9, 10, 12 };
	    for (unsigned k = 0; k < sizeof bad / sizeof bad[0]; k++) { e = u2t(toRoman, a, 2, 1u << bad[k], 100, &rd, &ol, tb); CHECK(e == paramErr && ol == 0); }
	    for (unsigned k = 0; k < sizeof good / sizeof good[0]; k++) { e = u2t(toRoman, a, 2, 1u << good[k], 100, &rd, &ol, tb); CHECK(e == noErr && ol == 1); } }
	  // QUIRK: characters the table does not have but that convert to nothing: U+FEFF at the start of the text everywhere, the default-ignorable
	  // characters in Latin 2 (and the soft hyphen in the DOS table), while MacRoman refuses them
	  { UniChar f[] = { 0xfeff, 'a', 'b' }; e = u2t(toRoman, f, 6, 0, 100, &rd, &ol, tb); CHECK(e == noErr && rd == 6 && ol == 2);
	    UniChar fm[] = { 'a', 0xfeff, 'b' }; e = u2t(toRoman, fm, 6, 0, 100, &rd, &ol, tb); CHECK(e == kTECUnmappableElementErr && rd == 2 && ol == 1);
	    e = u2t(toLatin2, fm, 6, 0, 100, &rd, &ol, tb); CHECK(e == noErr && ol == 2);
	    UniChar z[] = { 'a', 0x200b, 'b' }; e = u2t(toLatin2, z, 6, 0, 100, &rd, &ol, tb); CHECK(e == noErr && rd == 6 && ol == 2);
	    e = u2t(toRoman, z, 6, 0, 100, &rd, &ol, tb); CHECK(e == kTECUnmappableElementErr && rd == 2 && ol == 1);
	    UniChar sh[] = { 'a', 0xad }; e = u2t(toDos, sh, 4, 0, 100, &rd, &ol, tb); CHECK(e == noErr && ol == 1);
	    e = u2t(toLatin2, sh, 4, 0, 100, &rd, &ol, tb); CHECK(e == noErr && ol == 2 && tb[1] == 0xad); }
	  // Pascal strings
	  { Str255 p; e = ConvertFromUnicodeToPString(toRoman, 10, s, p); CHECK(e == kTECUsedFallbacksStatus && p[0] == 5 && p[1] == 0x41 && p[4] == 0x3f);
	    UniChar hi[] = { 'h', 'i' }; e = ConvertFromUnicodeToPString(toRoman, 4, hi, p); CHECK(e == noErr && p[0] == 2);
	    e = ConvertFromUnicodeToPString(toRoman, 0, hi, p); CHECK(e == noErr && p[0] == 0);
	    const unsigned char ps[] = { 3, 'a', 'b', 0x8e }; e = ConvertFromPStringToUnicode(roman, ps, 100, &ul, ub); CHECK(e == noErr && ul == 6 && ub[2] == 0xe9);
	    e = ConvertFromPStringToUnicode(roman, ps, 2, &ul, ub); CHECK(e == kTECOutputBufferFullStatus && ul == 2); }
	}

	// creation, change, reset, disposal, mappings
	{ TextToUnicodeInfo tmp = NULL; UnicodeMapping m;
	  m.unicodeEncoding = U16; m.otherEncoding = 0x201; m.mappingVersion = kUnicodeUseLatestMapping;
	  CHECK(CreateTextToUnicodeInfoByEncoding(0xffff, &tmp) == kTextUnsupportedEncodingErr);
	  CHECK(CreateTextToUnicodeInfoByEncoding(U16, &tmp) == kTextUnsupportedEncodingErr);
	  CHECK(CreateTextToUnicodeInfoByEncoding(CreateTextEncoding(0, 2, 0), &tmp) == noErr && tmp);
	  DisposeTextToUnicodeInfo(&tmp); CHECK(tmp == NULL);
	  CHECK(CreateTextToUnicodeInfo(NULL, &tmp) == paramErr);
	  CHECK(CreateTextToUnicodeInfoByEncoding(0, NULL) == paramErr);
	  CHECK(DisposeTextToUnicodeInfo(&tmp) == paramErr);
	  CHECK(DisposeTextToUnicodeInfo(NULL) == paramErr);
	  { const unsigned char hi[] = { 0xe9 }; CHECK(ChangeTextToUnicodeInfo(roman, &m) == noErr); e = t2u(roman, hi, 1, 0, 100, &rd, &ul, ub); CHECK(e == noErr && ul == 2 && ub[0] == 0xe9); }
	  CHECK(ResetTextToUnicodeInfo(roman) == noErr);
	  CHECK(ResetTextToUnicodeInfo(NULL) == paramErr);
	}

	// runs: encodings
	{ TextEncoding en[2] = { kRoman, kCyrillic }; UnicodeToTextRunInfo run = NULL; TextEncodingRun runs[8]; ItemCount nr; ByteCount ol;
	  CHECK(CreateUnicodeToTextRunInfoByEncoding(2, en, &run) == noErr);
	  UniChar a[] = { 0xe9, ' ', 0x0431, 'a', 0xe9, 'z' };
	  // without the text run flag no encoding is switched
	  e = ConvertFromUnicodeToTextRun(run, 12, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == kTECUnmappableElementErr && rd == 4 && ol == 2 && nr == 1 && runs[0].offset == 0);
	  // with it, the first encoding that has the character; QUIRK: the reported encodings carry their variant
	  e = ConvertFromUnicodeToTextRun(run, 12, a, kUnicodeTextRunMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs);
	  CHECK(e == noErr && rd == 12 && ol == 6 && nr == 3 && memcmp(tb, "\x8e\x20\xe1\x61\x8e\x7a", 6) == 0);
	  CHECK(runs[0].offset == 0 && runs[0].textEncoding == CreateTextEncoding(0, 2, 0));
	  CHECK(runs[1].offset == 2 && runs[1].textEncoding == CreateTextEncoding(7, 3, 0));
	  CHECK(runs[2].offset == 3 && runs[2].textEncoding == CreateTextEncoding(0, 2, 0));
	  e = ConvertFromUnicodeToTextRun(run, 12, a, kUnicodeTextRunMask | kUnicodeKeepSameEncodingMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs);
	  CHECK(e == noErr && nr == 3 && runs[2].offset == 4);
	  e = ConvertFromUnicodeToTextRun(run, 12, a, kUnicodeKeepSameEncodingMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == paramErr && nr == 0);
	  { UniChar b[] = { 'a', 0x0431, 'a', 0xe9 };
	    e = ConvertFromUnicodeToTextRun(run, 8, b, kUnicodeTextRunMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 1, &nr, runs); CHECK(e == kTECArrayFullErr && rd == 2 && ol == 1 && nr == 1);
	    e = ConvertFromUnicodeToTextRun(run, 8, b, kUnicodeTextRunMask, 0, NULL, NULL, NULL, 3, &rd, &ol, tb, 8, &nr, runs); CHECK(e == kTECOutputBufferFullStatus && rd == 6 && ol == 3 && nr == 3);
	    ByteOffset in[4] = { 0, 2, 4, 6 }, out[5] = { 77, 77, 77, 77, 77 }; ItemCount no = 9;
	    e = ConvertFromUnicodeToTextRun(run, 8, b, kUnicodeTextRunMask, 4, in, &no, out, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == noErr && no == 4 && out[0] == 0 && out[1] == 1 && out[2] == 2 && out[3] == 3); }
	  { UniChar u[] = { 'a', 0x4e2d, 'b' };
	    e = ConvertFromUnicodeToTextRun(run, 6, u, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == kTECUnmappableElementErr && rd == 2 && ol == 1 && nr == 1);
	    e = ConvertFromUnicodeToTextRun(run, 6, u, kUnicodeUseFallbacksMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == kTECUsedFallbacksStatus && rd == 6 && ol == 3 && memcmp(tb, "a?b", 3) == 0); }
	  e = ConvertFromUnicodeToTextRun(run, 0, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == noErr && nr == 0 && rd == 0);
	  e = ConvertFromUnicodeToTextRun(run, 12, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, NULL); CHECK(e == paramErr);
	  e = ConvertFromUnicodeToTextRun(run, 12, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 0, &nr, runs); CHECK(e == paramErr);
	  e = ConvertFromUnicodeToTextRun(NULL, 12, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == paramErr);
	  e = ConvertFromUnicodeToTextRun((UnicodeToTextRunInfo) toRoman, 12, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == paramErr); // a single converter is no run converter
	  CHECK(DisposeUnicodeToTextRunInfo(&run) == noErr);
	}
	// runs: with no flag the encoding that converts the most is used
	{ TextEncoding en[3] = { kRoman, kJapanese, kCyrillic }; UnicodeToTextRunInfo run = NULL; TextEncodingRun runs[4]; ItemCount nr; ByteCount ol;
	  UniChar a[] = { 'A', 0x0431, 0x65e5, 'B', ' ' };
	  CHECK(CreateUnicodeToTextRunInfoByEncoding(3, en, &run) == noErr);
	  e = ConvertFromUnicodeToTextRun(run, 10, a, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 4, &nr, runs);
	  CHECK(e == noErr && rd == 10 && ol == 7 && nr == 1 && runs[0].textEncoding == kJapanese && memcmp(tb, "\x41\x84\x71\x93\xfa\x42\x20", 7) == 0);
	  DisposeUnicodeToTextRunInfo(&run);
	}
	// runs: script codes (the records are 2-byte packed)
	{ ScriptCode sc[3] = { 0, 7, 1 }; UnicodeToTextRunInfo run = NULL; ScriptCodeRun runs[8]; ItemCount nr; ByteCount ol;
	  UniChar a[] = { 'a', 0x0431, 0x65e5, 'a' };
	  CHECK(CreateUnicodeToTextRunInfoByScriptCode(3, sc, &run) == noErr);
	  e = ConvertFromUnicodeToScriptCodeRun(run, 8, a, kUnicodeTextRunMask, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs);
	  CHECK(e == noErr && ol == 5 && nr == 4 && memcmp(tb, "\x61\xe1\x93\xfa\x61", 5) == 0);
	  CHECK(runs[0].offset == 0 && runs[0].script == 0 && runs[1].offset == 1 && runs[1].script == 7 && runs[2].offset == 2 && runs[2].script == 1 && runs[3].offset == 4 && runs[3].script == 0);
	  CHECK(sizeof(ScriptCodeRun) == sizeof(ByteOffset) + 2);
	  { UniChar ar[] = { 0x0627 }; e = ConvertFromUnicodeToScriptCodeRun(run, 2, ar, 0, 0, NULL, NULL, NULL, 100, &rd, &ol, tb, 8, &nr, runs); CHECK(e == kTECUnmappableElementErr && rd == 0 && nr == 0); }
	  DisposeUnicodeToTextRunInfo(&run);
	  ScriptCode bad[1] = { 99 }; CHECK(CreateUnicodeToTextRunInfoByScriptCode(1, bad, &run) == kTextUnsupportedEncodingErr);
	}
	// the mapping catalogue (structure only: the tables differ from the system's)
	{ ItemCount n = 99, n2 = 99; UnicodeMapping f, list[400]; f.unicodeEncoding = 0; f.otherEncoding = 0; f.mappingVersion = 0;
	  e = CountUnicodeMappings(kUnicodeMatchOtherBaseMask, &f, &n); CHECK(e == noErr && n > 0);
	  e = QueryUnicodeMappings(kUnicodeMatchOtherBaseMask, &f, 400, &n2, list); CHECK(e == noErr && n2 > 0 && GetTextEncodingBase(list[0].otherEncoding) == 0);
	  e = QueryUnicodeMappings(kUnicodeMatchOtherBaseMask, &f, 1, &n2, list); CHECK(e == kTECArrayFullErr && n2 > 1);
	  e = CountUnicodeMappings(0, NULL, &n2); CHECK(e == noErr && n2 > n);
	}

	DisposeTextToUnicodeInfo(&roman); DisposeTextToUnicodeInfo(&sjis);
	DisposeUnicodeToTextInfo(&toRoman); DisposeUnicodeToTextInfo(&toLatin2); DisposeUnicodeToTextInfo(&toDos);
	printf(g_failures ? "FAILED: %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
