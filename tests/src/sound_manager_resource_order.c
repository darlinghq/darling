// Copyright (C) 2026 Lubos Dolezel
//
// The byte order of 'snd ' resources. A resource file is big-endian; the Resource Manager hands out the commands and the sound header in the
// byte order of the program (Endian.h, CoreEndianInstallFlipper) and writes them back big-endian. The 16-bit samples of an extended sound
// header are in the program's order as well, those of a compressed sound header stay as they are. The bytes that are expected here were
// observed black-box on Mojave 10.14.4 (i386).
#include <Carbon/Carbon.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

// The resources as in the file, and as a little-endian program sees them (NULL: not checked)
static const struct { const char *file, *memory; } sounds[] = {
	// a first format with a standard sound header
	{ "00010001000500000080" "0001" "8051000000000014" "0000000000000008562200000000000200000006003c" "0102030405060708",
	  "01000100050080000000" "0100" "5180000014000000" "0000000008000000000022560200000006000000003c" "0102030405060708" },
	// a second format
	{ "00021234" "0001" "805100000000000e" "0000000000000008562200000000000200000006003c" "0102030405060708",
	  "02003412" "0100" "518000000e000000" "0000000008000000000022560200000006000000003c" "0102030405060708" },
	// an extended sound header with 16-bit samples: two frames, and four bytes that are no samples
	{ "00010001000500000080" "0001" "8051000000000014" "0000000000000001562200000000000200000006ff3c" "00000002400dac44000000000000"
	  "112233442233445533445566001044555566778866778899778899aa" "0102030405060708",
	  "01000100050080000000" "0100" "5180000014000000" "0000000001000000000022560200000006000000ff3c" "0200000000000000000044ac0d40"
	  "443322115544332266554433100055448877665599887766aa998877" "0201040305060708" },
	// a compressed sound header with 16-bit samples
	{ "00010001000500000080" "0001" "8051000000000014" "0000000000000001562200000000000200000006fe3c" "00000004400dac44000000000000"
	  "1122334474776f73223344553344556644556677000300060007" "0010" "0102030405060708",
	  "01000100050080000000" "0100" "5180000014000000" "0000000001000000000022560200000006000000fe3c" "0400000000000000000044ac0d40"
	  "44332211736f7774554433226655443377665544030006000700" "1000" "0102030405060708" },
	// commands without data
	{ "000100000002" "002801f40000003c" "0003000000000000", "010000000200" "2800f4013c000000" "0300000000000000" },
};
#define COUNT ((int) (sizeof(sounds) / sizeof(sounds[0])))

static size_t bytes(const char* hex, UInt8* out)
{
	size_t n = strlen(hex) / 2;
	for (size_t i = 0; i < n; i++) {
		unsigned v;
		sscanf(hex + 2 * i, "%2x", &v);
		out[i] = (UInt8) v;
	}
	return n;
}

static UInt8* put(UInt8* p, UInt32 value, int width)
{
	for (int i = width; i--; value >>= 8)
		p[i] = (UInt8) value;
	return p + width;
}

int main(void)
{
	static UInt8 fork[4096], file[8192];
	UInt8 want[256];
	char path[] = "/tmp/sndorderXXXXXX";

	// a resource file with the sounds as 1, 2...
	UInt8* data = fork + 256;
	UInt32 offsets[COUNT];
	for (int i = 0; i < COUNT; i++) {
		size_t n = bytes(sounds[i].file, data + 4);
		offsets[i] = (UInt32) (data - fork - 256);
		put(data, (UInt32) n, 4);
		data += 4 + n;
	}
	const UInt32 mapAt = (UInt32) (data - fork), mapSize = 28 + 10 + 12 * COUNT;
	UInt8* p = put(put(put(put(fork, 256, 4), mapAt, 4), mapAt - 256, 4), mapSize, 4);
	p = put(put(data + 24, 28, 2), mapSize, 2);
	p = put(put(put(put(p, 0, 2), 'snd ', 4), COUNT - 1, 2), 10, 2);
	for (int i = 0; i < COUNT; i++)
		p = put(put(put(put(p, i + 1, 2), 0xFFFF, 2), offsets[i], 4), 0, 4);
	int fd = mkstemp(path);
	CHECK(write(fd, fork, mapAt + mapSize) == (ssize_t) (mapAt + mapSize));
	close(fd);

	FSRef ref;
	ResFileRefNum num = -1;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK(FSOpenResourceFile(&ref, 0, NULL, fsRdWrPerm, &num) == noErr);

	for (int i = 0; i < COUNT; i++) {
		Handle h = Get1Resource('snd ', (ResID) (i + 1));
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		size_t n = bytes(sounds[i].file, want);
#else
		size_t n = bytes(sounds[i].memory, want);
#endif
		CHECK(h != NULL && (size_t) GetHandleSize(h) == n && !memcmp(*h, want, n));
		if (!h)
			continue;
		long at = -1;
		if (i < 4) {
			CHECK(GetSoundHeaderOffset((SndListHandle) h, &at) == noErr && at == (i == 1 ? 14 : 20));
			CHECK(((SoundHeaderPtr) (*h + at))->sampleRate == 22050u << 16);
		}
		// a copy that is added goes to the file in the order of the file; so does a changed resource
		Handle copy = NewHandle(n);
		memcpy(*copy, want, n);
		AddResource(copy, 'snd ', (ResID) (i + 101), "\0");
		CHECK(ResError() == noErr);
		ChangedResource(h);
	}
	UpdateResFile(num);
	CHECK(ResError() == noErr);
	CloseResFile(num);

	fd = open(path, O_RDONLY);
	ssize_t size = read(fd, file, sizeof(file));
	close(fd);
	for (int i = 0; i < COUNT; i++) {
		size_t n = bytes(sounds[i].file, want);
		int found = 0;
		for (ssize_t at = 0; at + (ssize_t) n <= size; at++)
			found += !memcmp(file + at, want, n);
		CHECK(found == 2);
	}
	unlink(path);
	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
