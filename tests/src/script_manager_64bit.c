// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The Script Manager, International Utilities and date calls that CoreServices exports to 64-bit programs as well, although the 64-bit headers do
// not declare most of them (the 64-bit resource tools of the Command Line Tools import some). The byte ranges and widths are black-box observations
// on macOS 10.14.4.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __LP64__
extern short CharacterByteType(Ptr textBuf, short textOffset, ScriptCode script);
extern short CharacterType(Ptr textBuf, short textOffset, ScriptCode script);
extern void NumToString(long theNum, Str255 theString);
extern void StringToNum(ConstStr255Param theString, long* theNum);
extern Boolean EqualString(ConstStr255Param str1, ConstStr255Param str2, Boolean caseSensitive, Boolean diacSensitive);
extern OSStatus ConvertUTCToLocalDateTime(const UTCDateTime* utcDateTime, LocalDateTime* localDateTime);
extern OSStatus ConvertLocalToUTCDateTime(const LocalDateTime* localDateTime, UTCDateTime* utcDateTime);
extern OSStatus GetUTCDateTime(UTCDateTime* utcDateTime, OptionBits options);
#endif
// in no public header
extern short TUCharacterByteType(Ptr textBuf, short textOffset, ScriptCode script);

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

// the answers for the two bytes first and second at offsets 0 and 1
static int pair(unsigned char first, unsigned char second, ScriptCode script, short at0, short at1)
{
	char text[4] = { (char) first, (char) second, 0, 0 };

	return CharacterByteType(text, 0, script) == at0 && CharacterByteType(text, 1, script) == at1
		&& TUCharacterByteType(text, 0, script) == at0 && TUCharacterByteType(text, 1, script) == at1;
}

int main(void)
{
	CHECK(pair(0x82, 0xA0, smJapanese, smFirstByte, smLastByte));
	CHECK(pair(0x82, 0x3F, smJapanese, smFirstByte, smSingleByte));
	CHECK(pair(0xA0, 0xA4, smJapanese, smSingleByte, smSingleByte));
	CHECK(pair(0xB0, 0x40, smTradChinese, smFirstByte, smLastByte));
	CHECK(pair(0xB0, 0xA0, smTradChinese, smFirstByte, smSingleByte));
	CHECK(pair(0xB0, 0x41, smKorean, smFirstByte, smLastByte));
	CHECK(pair(0xB0, 0x7E, smKorean, smFirstByte, smSingleByte));
	CHECK(pair(0xB0, 0x81, smKorean, smFirstByte, smLastByte));
	CHECK(pair(0xB0, 0x42, smSimpChinese, smFirstByte, smSingleByte));
	CHECK(pair(0xFD, 0xA4, smSimpChinese, smSingleByte, smFirstByte));
	CHECK(pair(0x82, 0xA0, smRoman, smSingleByte, smSingleByte));

	CHECK((CharacterType((Ptr) "A", 0, smRoman) & 0x4000) != 0);

	Str255 text;
	NumToString(-5, text);
	CHECK(text[0] == 2 && memcmp(text + 1, "-5", 2) == 0);
	long number = 0;
	StringToNum("\002-5", &number);
	CHECK(number == -5);
#if __LP64__
	StringToNum("\0124294967297", &number);
	CHECK(number == 4294967297L);
	StringToNum("\0123000000000", &number);
	CHECK(number == 3000000000L);
#endif
	CHECK(EqualString("\003abc", "\003ABC", false, true) && !EqualString("\003abc", "\003abd", false, true));

	UTCDateTime now, local, back;
	CHECK(sizeof(UTCDateTime) == 8);
	CHECK(GetUTCDateTime(&now, kUTCDefaultOptions) == noErr);
	CHECK(ConvertUTCToLocalDateTime(&now, &local) == noErr);
	CHECK(ConvertLocalToUTCDateTime(&local, &back) == noErr);
	CHECK(back.highSeconds == now.highSeconds && back.lowSeconds == now.lowSeconds && back.fraction == now.fraction);

	LMSetTmpResLoad(1);
	CHECK(LMGetTmpResLoad() == 1);
	LMSetTmpResLoad(0);

	// FSSetCatalogInfo sets the modification date of a file
	char path[] = "/tmp/script_manager_64bit.XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);
	FSRef ref;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	FSCatalogInfo info;
	memset(&info, 0, sizeof info);
	info.contentModDate.lowSeconds = 3000000000u;
	CHECK(FSSetCatalogInfo(&ref, kFSCatInfoContentMod, &info) == noErr);
	struct stat st;
	CHECK(stat(path, &st) == 0 && st.st_mtime == (time_t) (3000000000ll - 2082844800ll));
	unlink(path);

	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
