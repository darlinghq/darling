/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Host checks of the Disk Driver (classic_floppy.c) on tracks made here: Inside Macintosh volume II, "The Disk Driver", and technical note
   DV17 for the calls and the result codes. */
#define _DEFAULT_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include <darling-dmg/floppy_tracks.h>

#include "classic_be.h"
#include "classic_floppy.h"

static int failures;
#define CHECK(what, condition) do { if (!(condition)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, what); failures++; } } while (0)

/* a fixed address below 4 GiB, since ioBuffer has 32 bits */
enum { LOW_AT = 0x20000000, LOW_SIZE = 0x40000, BUFFER = 0x10000, TAG_BUFFER = 0x8000, LIST = 0x9000, ELEMENT = 0xA000 };
enum { ALL_GOOD = 0xFF, CELLS = 74640 };

static uint8_t *low, pb[80], dce[40];
static int disk_there[4] = { 0, 1, 1, -1 };
static int16_t disk_identity[4] = { 0, -101, -102, 0 };
static uint8_t format[DARLING_FLOPPY_DISK_SIZE] = { 1, DARLING_FLOPPY_GCR, 80, 2, 1 };
static int track_reads, ejects, eject_works = 1, unreadable;

/* the special tracks of the disk */
static struct { uint8_t bytes[DARLING_FLOPPY_TRACK_MAXIMUM]; uint32_t length; } special;
static int special_cylinder = -1;

static uint8_t data_byte(unsigned cylinder, unsigned side, unsigned sector, unsigned copy, unsigned i)
{
	return (uint8_t)(cylinder * 7 + side * 3 + sector * 13 + copy * 101 + i);
}

static uint32_t begin(uint8_t *track, uint32_t cells)
{
	classic_put32(track, cells);
	classic_put16(track + DARLING_FLOPPY_TRACK_COUNT, 0);
	return DARLING_FLOPPY_TRACK_HEADER;
}

static uint32_t add(uint8_t *track, uint32_t at, unsigned cylinder, unsigned side, unsigned sector, unsigned copy, uint8_t flags, unsigned length)
{
	const unsigned n = classic_get16(track + DARLING_FLOPPY_TRACK_COUNT);
	uint8_t *entry = track + at;
	unsigned i;

	memset(entry, 0, DARLING_FLOPPY_SECTOR_DATA);
	classic_put16(track + DARLING_FLOPPY_TRACK_COUNT, (uint16_t)(n + 1));
	classic_put32(entry + DARLING_FLOPPY_SECTOR_POSITION, 100 + n * 6000);
	entry[DARLING_FLOPPY_SECTOR_FLAGS] = flags;
	entry[DARLING_FLOPPY_SECTOR_TRACK] = (uint8_t)cylinder;
	entry[DARLING_FLOPPY_SECTOR_SIDE] = (uint8_t)side;
	entry[DARLING_FLOPPY_SECTOR_NUMBER] = (uint8_t)sector;
	for (i = 0; i < 12; i++)
		entry[DARLING_FLOPPY_SECTOR_TAGS + i] = (uint8_t)(cylinder + sector * 16 + copy + i);
	classic_put16(entry + DARLING_FLOPPY_SECTOR_LENGTH, (uint16_t)length);
	for (i = 0; i < length; i++)
		entry[DARLING_FLOPPY_SECTOR_DATA + i] = data_byte(cylinder, side, sector, copy, i);
	return at + DARLING_FLOPPY_SECTOR_DATA + length;
}

static int source_disk(int16_t drive, uint8_t *disk, int16_t *identity)
{
	memcpy(disk, format, sizeof format);
	*identity = disk_identity[drive];
	return disk_there[drive];
}

static int32_t source_track(int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size)
{
	const int mfm = format[DARLING_FLOPPY_DISK_ENCODING] == DARLING_FLOPPY_MFM;
	const unsigned count = mfm ? 18 : 12 - cylinder / 16;
	uint32_t at;
	unsigned i;

	(void)drive;
	CHECK("room for any track", size == DARLING_FLOPPY_TRACK_MAXIMUM);
	track_reads++;
	if (unreadable)
		return -1;
	if ((int)cylinder == special_cylinder && side == 0) {
		memcpy(buffer, special.bytes, special.length);
		return (int32_t)special.length;
	}
	at = begin(buffer, CELLS);
	for (i = 0; i < count; i++)
		at = add(buffer, at, cylinder, side, (i * 7 + 3) % count + (mfm ? 1 : 0), 0, ALL_GOOD, 512);
	return (int32_t)at;
}

static uint8_t source_eject(int16_t drive)
{
	ejects++;
	if (eject_works)
		disk_there[drive] = 0;
	return (uint8_t)eject_works;
}

static void *pointer(uint32_t address) { return address != 0 ? low + address : NULL; }

static int16_t prime(enum classic_driver_call call, int16_t drive, uint16_t mode, int32_t offset, uint32_t count)
{
	memset(pb, 0, sizeof pb);
	classic_put16(pb + 22, (uint16_t)drive);
	classic_put32(pb + 32, LOW_AT + BUFFER);
	classic_put32(pb + 36, count);
	classic_put16(pb + 44, mode);
	classic_put32(pb + 46, (uint32_t)offset);
	return classic_floppy_call(pb, dce, call);
}

static int16_t read_at(uint32_t offset, uint32_t count) { return prime(CLASSIC_DRIVER_READ, 1, 1, (int32_t)offset, count); }
static uint32_t actual(void) { return classic_get32(pb + 40); }
static uint32_t position(void) { return classic_get32(dce + 16); }

static int16_t device(enum classic_driver_call call, int16_t drive, int16_t code, uint32_t param)
{
	memset(pb, 0, sizeof pb);
	classic_put16(pb + 22, (uint16_t)drive);
	classic_put16(pb + 26, (uint16_t)code);
	classic_put32(pb + 28, param);
	return classic_floppy_call(pb, dce, call);
}

static unsigned soft_errors(void)
{
	CHECK("DriveStatus", device(CLASSIC_DRIVER_STATUS, 1, 8, 0) == 0);
	return classic_get16(pb + 28 + 20);
}

static int holds(uint32_t offset, unsigned cylinder, unsigned side, unsigned sector, unsigned copy)
{
	unsigned i;

	for (i = 0; i < 512; i++)
		if (low[BUFFER + offset + i] != data_byte(cylinder, side, sector, copy, i))
			return 0;
	return 1;
}

static void positions(void)
{
	CHECK("fsFromStart", read_at(0, 1024) == 0 && actual() == 1024 && position() == 1024 && classic_get32(pb + 46) == 1024);
	CHECK("the first two blocks", holds(0, 0, 0, 0, 0) && holds(512, 0, 0, 1, 0));
	CHECK("fsAtMark goes on and ignores ioPosOffset", prime(CLASSIC_DRIVER_READ, 1, 0, 77, 512) == 0 && holds(0, 0, 0, 2, 0) && position() == 1536);
	CHECK("fsFromMark", prime(CLASSIC_DRIVER_READ, 1, 3, -1024, 512) == 0 && holds(0, 0, 0, 1, 0) && position() == 1024);
	CHECK("from the end", prime(CLASSIC_DRIVER_READ, 1, 2, -512, 512) == 0 && holds(0, 79, 1, 7, 0) && position() == 819200);
	CHECK("past the end", prime(CLASSIC_DRIVER_READ, 1, 0, 0, 512) == -50 && actual() == 0 && position() == 819200);
	CHECK("partly past the end", read_at(819200 - 512, 1024) == -50 && actual() == 0);
	CHECK("before the start", read_at((uint32_t)-512, 512) == -50);
	CHECK("a count that is not a multiple of 512", read_at(0, 511) == -50 && read_at(0, 513) == -50);
	CHECK("a position that is not a multiple of 512", read_at(256, 512) == -50);
	CHECK("no bytes", read_at(512, 0) == 0 && actual() == 0 && position() == 512);
	/* 12 sectors on the first side, then the second side, then the next cylinder; 11 sectors from cylinder 16 */
	CHECK("across sides and cylinders", read_at(11 * 512, 14 * 512) == 0 && holds(0, 0, 0, 11, 0) && holds(512, 0, 1, 0, 0) && holds(13 * 512, 1, 0, 0, 0));
	CHECK("the next zone", read_at((16 * 24 + 11) * 512, 512) == 0 && holds(0, 16, 1, 0, 0));
	low[BUFFER] ^= 1;
	CHECK("read-verify finds a difference", prime(CLASSIC_DRIVER_READ, 1, 0x41, (16 * 24 + 11) * 512, 512) == -68 && actual() == 0);
	low[BUFFER] ^= 1;
	CHECK("read-verify of the same", prime(CLASSIC_DRIVER_READ, 1, 0x41, (16 * 24 + 11) * 512, 512) == 0 && actual() == 512);
}

static void drives(void)
{
	CHECK("no such drive", prime(CLASSIC_DRIVER_READ, 3, 1, 0, 512) == -56 && prime(CLASSIC_DRIVER_READ, 0, 1, 0, 512) == -56
		&& prime(CLASSIC_DRIVER_READ, 4, 1, 0, 512) == -56 && prime(CLASSIC_DRIVER_WRITE, 9, 1, 0, 512) == -56);
	CHECK("a write", prime(CLASSIC_DRIVER_WRITE, 1, 1, 0, 512) == -44 && actual() == 0);
	CHECK("a write past the end", prime(CLASSIC_DRIVER_WRITE, 1, 1, 819200, 512) == -50);
	unreadable = 1;
	CHECK("an image that cannot be read", read_at(40 * 512, 512) == -36);
	unreadable = 0;
	CHECK("and can again", read_at(40 * 512, 512) == 0);
}

static void tags(void)
{
	memset(low + TAG_BUFFER, 0xEE, 64);
	CHECK("SetTagBuffer", device(CLASSIC_DRIVER_CONTROL, 0, 8, TAG_BUFFER) == 0);
	CHECK("three blocks", read_at(0, 3 * 512) == 0);
	CHECK("the tags of each", low[TAG_BUFFER] == 0 && low[TAG_BUFFER + 12] == 16 && low[TAG_BUFFER + 24] == 32 && low[TAG_BUFFER + 35] == 43
		&& low[TAG_BUFFER + 36] == 0xEE);
	CHECK("the last ones are in the file tags buffer", !memcmp(low + 0x2FC, low + TAG_BUFFER + 24, 12));
	CHECK("the next request starts at the beginning", read_at(5 * 512, 512) == 0 && low[TAG_BUFFER] == 80 && low[TAG_BUFFER + 12] == 16);
	CHECK("SetTagBuffer(NIL)", device(CLASSIC_DRIVER_CONTROL, 0, 8, 0) == 0 && read_at(0, 512) == 0 && low[TAG_BUFFER] == 80 && low[0x2FC] == 0);
}

/* Cylinder 2, side 0 is made anew for each case and sector 4 read from it. */
static int16_t read_special(uint32_t length)
{
	special.length = length;
	special_cylinder = 2;
	classic_floppy_bind(&(struct classic_floppy_source){ source_disk, source_track, source_eject }, low, pointer);
	memset(low + BUFFER, 0xEE, 1024);
	return read_at((2 * 24 + 4) * 512, 512);
}

static uint32_t one(uint8_t flags, unsigned length) { return add(special.bytes, begin(special.bytes, CELLS), 2, 0, 4, 1, flags, length); }

static void damage(void)
{
	uint32_t at;

	CHECK("a blank track", read_special(begin(special.bytes, 0)) == -66);
	CHECK("no address mark", read_special(begin(special.bytes, CELLS)) == -67);
	CHECK("a data field alone is no address mark", read_special(one(0xF0, 512)) == -67);
	CHECK("the address checksum", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_ADDRESS_CHECKSUM_GOOD, 512)) == -69);
	CHECK("an address that does not decode", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_ADDRESS_ENCODING_GOOD, 512)) == -69);
	CHECK("the address bit slip bytes", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_ADDRESS_END_GOOD, 512)) == -70);
	CHECK("no data field", read_special(one(0x0F, 0)) == -71 && low[BUFFER] == 0xEE && soft_errors() == 1);
	CHECK("the data checksum", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_DATA_CHECKSUM_GOOD, 512)) == -72 && actual() == 0
		&& position() == (2 * 24 + 4) * 512);
	CHECK("the bytes are in the buffer", holds(0, 2, 0, 4, 1) && low[0x2FC] == 2 + 4 * 16 + 1);
	CHECK("one soft error", soft_errors() == 1);
	CHECK("data that does not decode", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_DATA_ENCODING_GOOD, 0)) == -72 && low[BUFFER] == 0xEE);
	CHECK("the data bit slip bytes", read_special(one(ALL_GOOD & ~DARLING_FLOPPY_DATA_END_GOOD, 512)) == -73);
	CHECK("another track's address", read_special(add(special.bytes, begin(special.bytes, CELLS), 3, 0, 4, 0, ALL_GOOD, 512)) == -80);
	CHECK("another sector", read_special(add(special.bytes, begin(special.bytes, CELLS), 2, 0, 5, 0, ALL_GOOD, 512)) == -81);
	CHECK("the other side's address", read_special(add(special.bytes, begin(special.bytes, CELLS), 2, 1, 4, 0, ALL_GOOD, 512)) == -81);

	/* the blocks before a bad one count */
	at = add(special.bytes, begin(special.bytes, CELLS), 2, 0, 3, 0, ALL_GOOD, 512);
	(void)read_special(add(special.bytes, at, 2, 0, 4, 0, 0xBF, 512));
	CHECK("a bad block after a good one", read_at((2 * 24 + 3) * 512, 1536) == -72 && actual() == 512 && position() == (2 * 24 + 4) * 512);

	/* two copies: in turn, from the first after the index at the start */
	at = add(special.bytes, begin(special.bytes, CELLS), 2, 0, 4, 1, ALL_GOOD, 512);
	at = add(special.bytes, at, 2, 0, 5, 0, ALL_GOOD, 512);
	CHECK("the copy that passes first", read_special(add(special.bytes, at, 2, 0, 4, 2, ALL_GOOD, 512)) == 0 && holds(0, 2, 0, 4, 1));
	CHECK("then the next", read_at((2 * 24 + 4) * 512, 512) == 0 && holds(0, 2, 0, 4, 2));
	CHECK("then the first again", read_at((2 * 24 + 4) * 512, 512) == 0 && holds(0, 2, 0, 4, 1));
	CHECK("sector 5 lies between them", read_at((2 * 24 + 5) * 512, 512) == 0 && read_at((2 * 24 + 4) * 512, 512) == 0 && holds(0, 2, 0, 4, 2));
	CHECK("no soft error", soft_errors() == 0);

	/* a bad copy and a good one: a retry finds the good one */
	at = add(special.bytes, begin(special.bytes, CELLS), 2, 0, 4, 1, 0xBF, 512);
	CHECK("a bad copy first", read_special(add(special.bytes, at, 2, 0, 4, 2, ALL_GOOD, 512)) == 0 && holds(0, 2, 0, 4, 2) && soft_errors() == 1);
	CHECK("both bad", read_special(add(special.bytes, at, 2, 0, 4, 2, 0xBF, 512)) == -72 && soft_errors() == 2);
	special_cylinder = -1;
	classic_floppy_bind(&(struct classic_floppy_source){ source_disk, source_track, source_eject }, low, pointer);
}

static void controls(void)
{
	int reads;

	CHECK("KillIO", device(CLASSIC_DRIVER_KILL_IO, 1, 1, 0) == -1);
	CHECK("Format Disk", device(CLASSIC_DRIVER_CONTROL, 1, 6, 0) == -44);
	CHECK("Track Cache Control", device(CLASSIC_DRIVER_CONTROL, 1, 9, 0x01010000) == 0);
	CHECK("icons, the raw track dump and unknown codes", device(CLASSIC_DRIVER_CONTROL, 1, 21, 0) == -17 && device(CLASSIC_DRIVER_CONTROL, 1, 22, 0) == -17
		&& device(CLASSIC_DRIVER_CONTROL, 1, 18244, 0) == -17 && device(CLASSIC_DRIVER_CONTROL, 1, 99, 0) == -17);
	CHECK("Return Drive Info", device(CLASSIC_DRIVER_CONTROL, 1, 23, 0) == 0 && classic_get32(pb + 28) == 4
		&& device(CLASSIC_DRIVER_CONTROL, 2, 23, 0) == 0 && classic_get32(pb + 28) == 0x104 && device(CLASSIC_DRIVER_CONTROL, 3, 23, 0) == -56);
	reads = track_reads;
	CHECK("Verify Disk", device(CLASSIC_DRIVER_CONTROL, 1, 5, 0) == 0);
	CHECK("reads each track once", track_reads - reads == 160);
	special_cylinder = 7;
	special.length = add(special.bytes, begin(special.bytes, CELLS), 7, 0, 0, 0, 0xBF, 512);
	CHECK("Verify Disk finds a bad sector", device(CLASSIC_DRIVER_CONTROL, 1, 5, 0) == -72);
	special.length = begin(special.bytes, CELLS);
	add(special.bytes, special.length, 7, 0, 1, 0, ALL_GOOD, 512);
	special.length += DARLING_FLOPPY_SECTOR_DATA + 512;
	CHECK("and a missing one", device(CLASSIC_DRIVER_CONTROL, 1, 5, 0) == -84);
	special_cylinder = -1;

	CHECK("an unknown status", device(CLASSIC_DRIVER_STATUS, 1, 99, 0) == -18);
	memset(pb, 0, sizeof pb);
	classic_put16(pb + 22, 1);
	classic_put16(pb + 26, 6);
	classic_put16(pb + 28, 3);
	classic_put32(pb + 30, LIST);
	memset(low + LIST, 0xEE, 40);
	CHECK("Return Format List", classic_floppy_call(pb, dce, CLASSIC_DRIVER_STATUS) == 0 && classic_get16(pb + 28) == 3);
	CHECK("400K, 800K (this disk) and 720K", classic_get32(low + LIST) == 800 && low[LIST + 4] == 0x81 && low[LIST + 5] == 10 && classic_get16(low + LIST + 6) == 80
		&& classic_get32(low + LIST + 8) == 1600 && low[LIST + 12] == 0xC2 && classic_get32(low + LIST + 16) == 1440 && low[LIST + 24] == 0xEE);

	/* the drive queue element of drive 1 after another one */
	classic_put32(low + 0x308 + 2, ELEMENT);
	classic_put32(low + ELEMENT, ELEMENT + 32);
	classic_put16(low + ELEMENT + 6, 8);
	classic_put32(low + ELEMENT + 32, 0x1234);
	classic_put16(low + ELEMENT + 36, 0);
	classic_put16(low + ELEMENT + 38, 1);
	CHECK("a read on cylinder 16", read_at(16 * 24 * 512, 512) == 0);
	CHECK("DriveStatus", device(CLASSIC_DRIVER_STATUS, 1, 8, 0) == 0);
	CHECK("track, writeProt, diskInPlace, installed, sides", classic_get16(pb + 28) == 16 && pb[30] == 0x80 && pb[31] == 2 && pb[32] == 1 && pb[33] == 0xFF);
	CHECK("the queue element, two sides", classic_get32(pb + 34) == 0x1234 && classic_get16(pb + 40) == 1 && classic_get16(pb + 42) == 0xFFFB && pb[46] == 0xFF
		&& pb[47] == 0xFF);

	eject_works = 0;
	CHECK("a disk in use stays", device(CLASSIC_DRIVER_CONTROL, 1, 7, 0) == -17 && ejects == 1 && read_at(0, 512) == 0);
	eject_works = 1;
	CHECK("Eject", device(CLASSIC_DRIVER_CONTROL, 1, 7, 0) == 0 && ejects == 2);
	CHECK("an empty drive", read_at(0, 512) == -65 && prime(CLASSIC_DRIVER_WRITE, 1, 1, 0, 512) == -65 && classic_floppy_empty_drive(1)
		&& !classic_floppy_empty_drive(2) && !classic_floppy_empty_drive(3));
	CHECK("nothing to eject", device(CLASSIC_DRIVER_CONTROL, 1, 7, 0) == 0 && ejects == 2);
	CHECK("its status", device(CLASSIC_DRIVER_STATUS, 1, 8, 0) == 0 && pb[30] == 0 && pb[31] == 0 && pb[32] == 1 && pb[46] == 0);
	CHECK("its formats", device(CLASSIC_DRIVER_STATUS, 1, 6, 0) == -64);
	disk_there[1] = 1;
	disk_identity[1] = -110;
	reads = track_reads;
	CHECK("another disk is read anew", read_at(0, 512) == 0 && track_reads == reads + 1);
}

static void other_formats(void)
{
	format[DARLING_FLOPPY_DISK_ENCODING] = DARLING_FLOPPY_MFM;
	disk_identity[1]--;
	memset(low + 0x2FC, 0xEE, 12);
	CHECK("a 1440K disk", read_at((18 + 5) * 512, 512) == 0 && holds(0, 0, 1, 6, 0) && read_at(2879 * 512, 512) == 0 && holds(0, 79, 1, 18, 0)
		&& read_at(2880 * 512, 512) == -50);
	CHECK("has no tags", low[0x2FC] == 0xEE);
	format[DARLING_FLOPPY_DISK_ENCODING] = DARLING_FLOPPY_GCR;
	format[DARLING_FLOPPY_DISK_SIDES] = 1;
	disk_identity[1]--;
	CHECK("a 400K disk", read_at(12 * 512, 512) == 0 && holds(0, 1, 0, 0, 0) && read_at(799 * 512, 512) == 0 && read_at(800 * 512, 512) == -50);
	CHECK("has one side", device(CLASSIC_DRIVER_STATUS, 1, 8, 0) == 0 && pb[46] == 0 && pb[33] == 0xFF);
}

int main(void)
{
	low = mmap((void *)(uintptr_t)LOW_AT, LOW_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (low != (void *)(uintptr_t)LOW_AT) {
		fprintf(stderr, "no memory at a low address\n");
		return 1;
	}
	classic_floppy_bind(&(struct classic_floppy_source){ source_disk, source_track, source_eject }, low, pointer);
	positions();
	drives();
	tags();
	damage();
	controls();
	other_formats();
	if (failures == 0)
		puts("ok: the Disk Driver");
	return failures != 0;
}
