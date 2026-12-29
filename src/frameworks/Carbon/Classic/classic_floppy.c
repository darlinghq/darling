/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/*
 * The Disk Driver. Sources: Inside Macintosh volume II, "The Disk Driver" (calls, tags, DrvSts, result codes) and volume V (the calls of
 * later ROMs); technical note DV17, "Sony Driver: What Your Sony Drives For You" (positioning, control and status codes, result codes).
 *
 * A read gives what is on the disk: the address and data fields of each track are gone through in the order in which they pass the head,
 * and a field that is damaged, missing or there twice is answered as the documents say for such a disk. Nothing is written: every disk
 * is write protected. Time does not pass (rotation, seeks), and the head stays where the last transfer left it.
 */
#include "classic_floppy.h"

#include <darling-dmg/floppy_tracks.h>
#include <string.h>

#include "classic_be.h"

enum {
	BLOCK = 512, TAGS = 12, DRIVES = 3,
	PB_IOVREFNUM = 22, PB_CSCODE = 26, PB_CSPARAM = 28, PB_IOBUFFER = 32, PB_IOREQCOUNT = 36, PB_IOACTCOUNT = 40, PB_IOPOSMODE = 44,
	PB_IOPOSOFFSET = 46,
	DCE_POSITION = 16,
	LM_TAG_BUFFER = 0x2FC,   /* BufTgFNum and the three globals after it */
	LM_DRIVE_QUEUE = 0x308,  /* DrvQHdr */
	/* ioPosMode */
	FROM_MARK_NOW = 0, FROM_START = 1, FROM_END = 2, FROM_MARK = 3, POSITION_MASK = 3, READ_VERIFY = 0x40,
	/* csCode */
	CTL_KILL_IO = 1, CTL_VERIFY = 5, CTL_FORMAT = 6, CTL_EJECT = 7, CTL_TAG_BUFFER = 8, CTL_TRACK_CACHE = 9, CTL_DRIVE_INFO = 23,
	STAT_FORMATS = 6, STAT_DRIVE = 8,
	/* result codes */
	NO_KILL = -1, CONTROL_ERR = -17, STATUS_ERR = -18, IO_ERR = -36, W_PR_ERR = -44, PARAM_ERR = -50, NS_DRV_ERR = -56, NO_DRIVE_ERR = -64, OFF_LIN_ERR = -65,
	NO_NYB_ERR = -66, NO_ADR_MK_ERR = -67, DATA_VER_ERR = -68, BAD_CKSM_ERR = -69, BAD_BT_SLP_ERR = -70, NO_DTA_MK_ERR = -71,
	BAD_DCKSUM = -72, BAD_DBT_SLP = -73, SEEK_ERR = -80, SECT_NF_ERR = -81, VER_ERR = -84,
};

struct drive {
	int16_t identity;     /* of the disk that was in the drive at the last call; 0: none */
	uint32_t cylinder;
	uint32_t at, cells;   /* the cell that passes the head next, and the length of the revolution it is in */
	uint16_t soft_errors;
};

static struct {
	struct classic_floppy_source source;
	uint8_t *lowmem;
	void *(*pointer)(uint32_t address);
	struct drive drive[DRIVES];
	uint32_t tag_buffer;  /* address, 0: none */
	/* the last track read */
	int16_t track_identity;
	uint32_t track_cylinder, track_side;
	int32_t track_length;
	uint8_t track[DARLING_FLOPPY_TRACK_MAXIMUM];
} floppy;

struct disk {
	int16_t number;
	struct drive *drive;
	uint8_t format[DARLING_FLOPPY_DISK_SIZE];
};

struct place {
	uint32_t cylinder, side, sector;
};

void classic_floppy_bind(const struct classic_floppy_source *source, uint8_t *lowmem, void *(*pointer)(uint32_t address))
{
	memset(&floppy, 0, sizeof floppy);
	if (source != NULL)
		floppy.source = *source;
	floppy.lowmem = lowmem;
	floppy.pointer = pointer;
}

/* noErr with the disk in the drive that the parameter block names, else nsDrvErr or offLinErr (an empty drive: disk->drive is set) */
static int16_t disk_in(const uint8_t *pb, struct disk *disk)
{
	int16_t identity = 0;
	int there;

	memset(disk, 0, sizeof *disk);
	disk->number = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	if (disk->number < 1 || disk->number > DRIVES || floppy.source.disk == NULL
		|| (there = floppy.source.disk(disk->number, disk->format, &identity)) < 0)
		return NS_DRV_ERR;
	disk->drive = &floppy.drive[disk->number - 1];
	if (there == 0)
		identity = 0;
	if (disk->drive->identity != identity) {
		memset(disk->drive, 0, sizeof *disk->drive);
		disk->drive->identity = identity;
	}
	return there ? 0 : OFF_LIN_ERR;
}

static int is_mfm(const struct disk *disk)
{
	return disk->format[DARLING_FLOPPY_DISK_ENCODING] == DARLING_FLOPPY_MFM;
}

/* GCR disks have 12 sectors on a side of each of the first 16 cylinders and one less in each further group of 16; MFM disks have 18. */
static uint32_t sectors_of(const struct disk *disk, uint32_t cylinder)
{
	return is_mfm(disk) ? 18 : 12 - cylinder / 16;
}

static uint32_t blocks_of(const struct disk *disk)
{
	uint32_t cylinder, blocks = 0;

	for (cylinder = 0; cylinder < disk->format[DARLING_FLOPPY_DISK_CYLINDERS] && cylinder < 80; cylinder++)
		blocks += sectors_of(disk, cylinder) * disk->format[DARLING_FLOPPY_DISK_SIDES];
	return blocks;
}

/* Logical blocks go up through the sectors of a side, the sides of a cylinder and the cylinders. */
static struct place place_of(const struct disk *disk, uint32_t block)
{
	const uint32_t sides = disk->format[DARLING_FLOPPY_DISK_SIDES];
	struct place place = { 0, 0, 0 };

	while (block >= sectors_of(disk, place.cylinder) * sides)
		block -= sectors_of(disk, place.cylinder++) * sides;
	place.side = block / sectors_of(disk, place.cylinder);
	place.sector = block % sectors_of(disk, place.cylinder) + (is_mfm(disk) ? 1 : 0);
	return place;
}

/* Moves the head to a track and has it read. 0 if the image cannot be read. */
static int seek(const struct disk *disk, const struct place *place)
{
	struct drive *drive = disk->drive;
	uint32_t cells;

	if (floppy.track_identity != drive->identity || floppy.track_cylinder != place->cylinder || floppy.track_side != place->side) {
		floppy.track_identity = 0;
		floppy.track_length = floppy.source.track(disk->number, place->cylinder, place->side, floppy.track, sizeof floppy.track);
		if (floppy.track_length < DARLING_FLOPPY_TRACK_HEADER)
			return 0;
		floppy.track_identity = drive->identity;
		floppy.track_cylinder = place->cylinder;
		floppy.track_side = place->side;
	}
	drive->cylinder = place->cylinder;
	/* the disk is at the same angle on the new track, whose revolution may have another number of cells */
	cells = classic_get32(floppy.track + DARLING_FLOPPY_TRACK_CELLS);
	drive->at = drive->cells != 0 ? (uint32_t)((uint64_t)drive->at * cells / drive->cells) : 0;
	drive->cells = cells;
	return 1;
}

/* QUIRK: when a track has a sector more than once, the copy that passes the head next is read, so reads that follow each other get the copies in
   turn. Not documented. Evidence: inference, approved by the maintainer, not observed on a Mac: a driver that waits for a sector's address
   field sees the copies in the order of the rotation. The driver of the emulator PCE (https://www.hampa.ch/pce/) also gives the copies in turn,
   one per read; that shows how another project does it, not what a Mac did. OS versions: not known.
   Tests: tests/m68k-classic/check_floppy.c ("the copy that passes first" to "sector 5 lies between them"), tests/m68k-classic/floppy1.
   The entries are given from the one that passes the head next, for one revolution, as offsets in floppy.track; returns their number. */
static unsigned entries_from_head(const struct disk *disk, uint32_t *entries)
{
	const unsigned count = classic_get16(floppy.track + DARLING_FLOPPY_TRACK_COUNT);
	uint32_t at = DARLING_FLOPPY_TRACK_HEADER, first = 0, n = 0, i;
	uint32_t before[DARLING_FLOPPY_TRACK_MAXIMUM / DARLING_FLOPPY_SECTOR_DATA];

	for (i = 0; i < count; i++) {
		if (at + DARLING_FLOPPY_SECTOR_DATA > (uint32_t)floppy.track_length)
			break;
		if (classic_get32(floppy.track + at + DARLING_FLOPPY_SECTOR_POSITION) < disk->drive->at)
			before[first++] = at;
		else
			entries[n++] = at;
		at += DARLING_FLOPPY_SECTOR_DATA + classic_get16(floppy.track + at + DARLING_FLOPPY_SECTOR_LENGTH);
		if (at > (uint32_t)floppy.track_length)
			break;
	}
	memcpy(entries + n, before, first * sizeof *before);
	return n + first;
}

/* What is wrong with the data field of an entry, 0 for nothing */
static int16_t data_field_error(const uint8_t *entry)
{
	const uint8_t flags = entry[DARLING_FLOPPY_SECTOR_FLAGS];

	if (!(flags & DARLING_FLOPPY_HAS_DATA))
		return NO_DTA_MK_ERR;
	if (!(flags & DARLING_FLOPPY_DATA_ENCODING_GOOD) || !(flags & DARLING_FLOPPY_DATA_CHECKSUM_GOOD)
		|| classic_get16(entry + DARLING_FLOPPY_SECTOR_LENGTH) != BLOCK)
		return BAD_DCKSUM;
	return flags & DARLING_FLOPPY_DATA_END_GOOD ? 0 : BAD_DBT_SLP;
}

/* QUIRK: the bytes and tags of a sector that is answered with an error (badDCksum, badDBtSlp) are in the program's buffers, but ioActCount does
   not count them. Not documented. Evidence: inference, approved by the maintainer, not observed on a Mac: the checksum follows the data on
   the disk, so the driver knows of the error only when it has read them. The drivers of other emulators do not settle it: PCE leaves the
   buffer as it was, none of them reports a bad checksum as such. OS versions: not known.
   Tests: tests/m68k-classic/check_floppy.c ("the data checksum", "the bytes are in the buffer"), tests/m68k-classic/floppy1 */
static int delivers_damaged_data(const uint8_t *entry)
{
	return classic_get16(entry + DARLING_FLOPPY_SECTOR_LENGTH) == BLOCK;
}

/* QUIRK: a sector that cannot be read is tried once for each of its copies on the track; every failed try is a soft error in DrvSts. The number of
   tries is not documented. Evidence: inference, approved by the maintainer, not observed on a Mac: DrvSts counts soft errors, the ones that a
   retry gets over, so the driver retries, and the same copy of a recorded disk is the same at the next try. The drivers of the emulators
   Basilisk II, Mini vMac and PCE try once and count nothing, so they do not help. OS versions: not known.
   Tests: tests/m68k-classic/check_floppy.c ("one soft error", "a bad copy first", "both bad"), tests/m68k-classic/floppy1 */
static int tries_again(unsigned next, unsigned entries)
{
	return next < entries;
}

/* Finds a sector on the track under the head: noErr with its entry, or the error with the entry of the last try (NULL without one) */
static int16_t find_sector(const struct disk *disk, const struct place *place, const uint8_t **found)
{
	static uint32_t entries[DARLING_FLOPPY_TRACK_MAXIMUM / DARLING_FLOPPY_SECTOR_DATA];
	const unsigned count = entries_from_head(disk, entries);
	int16_t damaged = 0, result = 0;
	int elsewhere = 0, addresses = 0;
	unsigned i;

	*found = NULL;
	for (i = 0; tries_again(i, count); i++) {
		const uint8_t *entry = floppy.track + entries[i];
		const uint8_t flags = entry[DARLING_FLOPPY_SECTOR_FLAGS];

		if (!(flags & DARLING_FLOPPY_HAS_ADDRESS))
			continue;
		if (!(flags & DARLING_FLOPPY_ADDRESS_ENCODING_GOOD) || !(flags & DARLING_FLOPPY_ADDRESS_CHECKSUM_GOOD)) {
			damaged = BAD_CKSM_ERR;
			continue;
		}
		if (!(flags & DARLING_FLOPPY_ADDRESS_END_GOOD)) {
			damaged = BAD_BT_SLP_ERR;
			continue;
		}
		if (entry[DARLING_FLOPPY_SECTOR_TRACK] != place->cylinder) {
			elsewhere = 1;
			continue;
		}
		addresses = 1;
		if (entry[DARLING_FLOPPY_SECTOR_SIDE] != place->side || entry[DARLING_FLOPPY_SECTOR_NUMBER] != place->sector)
			continue;
		*found = entry;
		disk->drive->at = classic_get32(entry + DARLING_FLOPPY_SECTOR_POSITION) + 1;
		if ((result = data_field_error(entry)) == 0)
			return 0;
		disk->drive->soft_errors++;
	}
	if (*found != NULL)
		return result;
	if (damaged != 0)
		return damaged;
	if (addresses)
		return SECT_NF_ERR;
	if (elsewhere)
		return SEEK_ERR;
	return classic_get32(floppy.track + DARLING_FLOPPY_TRACK_CELLS) == 0 ? NO_NYB_ERR : NO_ADR_MK_ERR;
}

/* The tags of the block at the given place in the request: in the file tags buffer in low memory, then in the program's own */
static void give_tags(const uint8_t *tags, uint32_t index)
{
	uint8_t *own = floppy.tag_buffer != 0 && floppy.pointer != NULL ? floppy.pointer(floppy.tag_buffer) : NULL;

	if (floppy.lowmem != NULL)
		memcpy(floppy.lowmem + LM_TAG_BUFFER, tags, TAGS);
	if (own != NULL)
		memcpy(own + index * TAGS, tags, TAGS);
}

static int16_t read_blocks(const struct disk *disk, uint32_t first, uint32_t count, uint8_t *buffer, int verify, uint32_t *done)
{
	uint32_t i;

	for (i = 0; i < count; i++, *done += BLOCK) {
		const struct place place = place_of(disk, first + i);
		const uint8_t *entry;
		int16_t result;

		if (!seek(disk, &place))
			return IO_ERR;
		result = find_sector(disk, &place, &entry);
		if (entry != NULL && (result == 0 || delivers_damaged_data(entry))) {
			if (!is_mfm(disk))
				give_tags(entry + DARLING_FLOPPY_SECTOR_TAGS, i);
			if (!verify)
				memcpy(buffer + i * BLOCK, entry + DARLING_FLOPPY_SECTOR_DATA, BLOCK);
			else if (result == 0 && memcmp(buffer + i * BLOCK, entry + DARLING_FLOPPY_SECTOR_DATA, BLOCK) != 0)
				result = DATA_VER_ERR;
		}
		if (result != 0)
			return result;
	}
	return 0;
}

static int16_t transfer(uint8_t *pb, uint8_t *dce, int write)
{
	const uint16_t mode = classic_get16(pb + PB_IOPOSMODE);
	const uint32_t count = classic_get32(pb + PB_IOREQCOUNT);
	int64_t position = (int32_t)classic_get32(pb + PB_IOPOSOFFSET);
	uint32_t size, done = 0;
	struct disk disk;
	int16_t result;

	classic_put32(pb + PB_IOACTCOUNT, 0);
	if ((result = disk_in(pb, &disk)) != 0)
		return result;
	size = blocks_of(&disk) * BLOCK;
	switch (mode & POSITION_MASK) {
	case FROM_START: break;
	case FROM_END: position += size; break;
	case FROM_MARK: position += classic_get32(dce + DCE_POSITION); break;
	case FROM_MARK_NOW: position = classic_get32(dce + DCE_POSITION); break;
	}
	if (position < 0 || position % BLOCK != 0 || count % BLOCK != 0 || position + count > size)
		return PARAM_ERR;
	if (write)
		return W_PR_ERR;
	if (count != 0) {
		uint8_t *buffer = (uint8_t *)(uintptr_t)classic_get32(pb + PB_IOBUFFER);

		if (buffer == NULL)
			return PARAM_ERR;
		result = read_blocks(&disk, (uint32_t)position / BLOCK, count / BLOCK, buffer, (mode & READ_VERIFY) != 0, &done);
	}
	classic_put32(pb + PB_IOACTCOUNT, done);
	classic_put32(pb + PB_IOPOSOFFSET, (uint32_t)position + done);
	classic_put32(dce + DCE_POSITION, (uint32_t)position + done);
	return result;
}

/* Verify Disk reads every sector and stops at the first bad one. */
static int16_t verify_disk(const struct disk *disk)
{
	const uint32_t blocks = blocks_of(disk);
	uint32_t block;

	for (block = 0; block < blocks; block++) {
		const struct place place = place_of(disk, block);
		const uint8_t *entry;
		int16_t result;

		if (!seek(disk, &place))
			return IO_ERR;
		if ((result = find_sector(disk, &place, &entry)) != 0)
			return result <= NO_NYB_ERR && result >= BAD_DBT_SLP ? result : VER_ERR;
	}
	return 0;
}

static int16_t control(uint8_t *pb)
{
	const int16_t code = (int16_t)classic_get16(pb + PB_CSCODE);
	struct disk disk;
	int16_t result;

	switch (code) {
	case CTL_KILL_IO: return NO_KILL;
	case CTL_TAG_BUFFER:
		floppy.tag_buffer = classic_get32(pb + PB_CSPARAM);
		return 0;
	case CTL_TRACK_CACHE:  /* reads give the same with and without it */
		return 0;
	case CTL_VERIFY:
	case CTL_FORMAT:
	case CTL_EJECT:
	case CTL_DRIVE_INFO: break;
	default: return CONTROL_ERR;
	}
	result = disk_in(pb, &disk);
	if (result == NS_DRV_ERR)
		return result;
	if (code == CTL_DRIVE_INFO) {
		/* the type in bits 0 to 3: 4, a drive for 400K to 1440K disks; bit 8: external, bit 11: secondary */
		classic_put32(pb + PB_CSPARAM, disk.number == 1 ? 0x0004 : disk.number == 2 ? 0x0104 : 0x0904);
		return 0;
	}
	if (code == CTL_EJECT)
		/* controlErr: a disk that stays in the drive (its files are open) */
		return result == OFF_LIN_ERR || (floppy.source.eject != NULL && floppy.source.eject(disk.number)) ? 0 : CONTROL_ERR;
	if (result != 0)
		return result;
	return code == CTL_VERIFY ? verify_disk(&disk) : W_PR_ERR;
}

/* Return Format List: csParam has the most records there is room for and the address for them; the word becomes the number given. */
static int16_t format_list(uint8_t *pb, const struct disk *disk)
{
	/* blocks, flags (bit 7: track, side and sector are valid; bit 4: double density; low bits: sides), sectors on a side (0: varies), cylinders */
	static const struct { uint32_t blocks; uint8_t flags, sectors; uint16_t cylinders; } formats[] = {
		{ 800, 0x81, 10, 80 }, { 1600, 0x82, 10, 80 }, { 1440, 0x82, 9, 80 }, { 2880, 0x92, 18, 80 },
	};
	const uint16_t room = classic_get16(pb + PB_CSPARAM);
	const uint32_t blocks = blocks_of(disk);
	uint8_t *list = floppy.pointer != NULL ? floppy.pointer(classic_get32(pb + PB_CSPARAM + 2)) : NULL;
	uint16_t i;

	if (list == NULL || (int16_t)room < 0)
		return PARAM_ERR;
	for (i = 0; i < room && i < sizeof formats / sizeof *formats; i++, list += 8) {
		classic_put32(list, formats[i].blocks);
		list[4] = (uint8_t)(formats[i].flags | (formats[i].blocks == blocks ? 0x40 : 0));
		list[5] = formats[i].sectors;
		classic_put16(list + 6, formats[i].cylinders);
	}
	classic_put16(pb + PB_CSPARAM, i);
	return 0;
}

/* DriveStatus: the DrvSts record at csParam, whose middle is the drive's drive queue element */
static void drive_status(uint8_t *pb, const struct disk *disk, int there)
{
	uint8_t *status = pb + PB_CSPARAM;
	const uint8_t *element = NULL;

	memset(status, 0, 22);
	if (floppy.lowmem != NULL && floppy.pointer != NULL) {
		uint32_t at = classic_get32(floppy.lowmem + LM_DRIVE_QUEUE + 2);

		while (at != 0 && (element = floppy.pointer(at)) != NULL && (int16_t)classic_get16(element + 6) != disk->number)
			at = classic_get32(element);
		if (at == 0)
			element = NULL;
	}
	classic_put16(status, (uint16_t)disk->drive->cylinder);
	status[2] = there ? 0x80 : 0;                    /* writeProt */
	status[3] = there ? 2 : 0;                       /* diskInPlace: 2, a disk that was accessed (its volume is mounted) */
	status[4] = 1;                                   /* installed */
	status[5] = 0xFF;                                /* sides: a double-sided drive */
	if (element != NULL)
		memcpy(status + 6, element, 6);          /* qLink and qType */
	classic_put16(status + 12, (uint16_t)disk->number);
	classic_put16(status + 14, (uint16_t)CLASSIC_FLOPPY_REF_NUM);
	status[18] = there && disk->format[DARLING_FLOPPY_DISK_SIDES] == 2 ? 0xFF : 0;  /* twoSideFmt */
	status[19] = 0xFF;                               /* the drive takes 800K disks and larger ones */
	classic_put16(status + 20, disk->drive->soft_errors);
}

static int16_t status(uint8_t *pb)
{
	const int16_t code = (int16_t)classic_get16(pb + PB_CSCODE);
	struct disk disk;
	int16_t result;

	if (code != STAT_FORMATS && code != STAT_DRIVE)
		return STATUS_ERR;
	result = disk_in(pb, &disk);
	if (result == NS_DRV_ERR)
		return result;
	if (code == STAT_FORMATS)
		return result != 0 ? NO_DRIVE_ERR : format_list(pb, &disk);
	drive_status(pb, &disk, result == 0);
	return 0;
}

int16_t classic_floppy_call(uint8_t *pb, uint8_t *dce, enum classic_driver_call call)
{
	switch (call) {
	case CLASSIC_DRIVER_READ: return transfer(pb, dce, 0);
	case CLASSIC_DRIVER_WRITE: return transfer(pb, dce, 1);
	case CLASSIC_DRIVER_CONTROL:
	case CLASSIC_DRIVER_KILL_IO: return control(pb);
	case CLASSIC_DRIVER_STATUS: return status(pb);
	}
	return PARAM_ERR;
}

int classic_floppy_empty_drive(int16_t drive)
{
	uint8_t disk[DARLING_FLOPPY_DISK_SIZE];
	int16_t identity;

	return drive >= 1 && drive <= DRIVES && floppy.source.disk != NULL && floppy.source.disk(drive, disk, &identity) == 0;
}
