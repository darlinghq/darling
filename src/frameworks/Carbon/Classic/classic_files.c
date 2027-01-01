/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_files.h. The parameter blocks are the 68k records of Inside Macintosh: Files; the offsets below are the common header and the
   slots that the old-style and HFS records share. */
#include "classic_files.h"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "classic_be.h"
#include "classic_driver.h"
#include "classic_floppy.h"
#include "classic_glue.h"
#include "classic_late.h"
#include "classic_toolbox.h"
#include "classic_sounddrv.h"
#include "classic_video.h"
#include "classic_zone.h"
#include "classic_internal.h"
#include "classic_reshandle.h"

/* The File Manager host test links without the DRVR subsystem; a full classic launch supplies it. */
extern int classic_driver_open_named(const uint8_t *, void *, int16_t *, int16_t *) __attribute__((weak));
extern int classic_driver_has_ref(int16_t) __attribute__((weak));
extern int16_t classic_driver_close(int16_t) __attribute__((weak));
extern int16_t classic_driver_dispatch(void *, enum classic_driver_call) __attribute__((weak));
extern int classic_floppy_empty_drive(int16_t) __attribute__((weak));

enum {
	PB_IORESULT = 16, PB_IONAMEPTR = 18, PB_IOVREFNUM = 22, PB_IOREFNUM = 24,
	PB_CSCODE = 26, PB_CSPARAM = 28,                       /* the control and status calls: csCode and csParam (which holds the address of the call's record) */
	PB_KILL_IO_CODE = 1,                                    /* cscKillIO: what PBKillIO does to a video driver */
	PB_IODIRID = 48,                                        /* ioDirID of the HFS records; ioFlNum of the old file record, ioWDDirID */
	PB_IOWDPROCID = 28, PB_IOWDINDEX = 26, PB_IOWDVREFNUM = 32,
	PB_IOVOLINDEX = 28, PB_IOVLSBKUP = 34, PB_IOVBKUP = 72, PB_IOVFNDRINFO = 90,                                    /* ioVFndrInfo of HVolumeParam: the volume's Finder information, 32 bytes */
	PB_VOLUME_END = 64,                                     /* the size of the old volume record (VolumeParam); HVolumeParam is 122 bytes */
	PB_IOPARAM_END = 50, PB_FILEPARAM_END = 80,             /* the sizes of the old I/O record (IOParam: open, create, delete, rename, lock, volume) and of FileParam */
	PB_RECORD_MAX = 128,                                    /* the longest record an old call is served with: HVolumeParam, 122 bytes */
	OLD_NAME_MAX = 31, NAME_BUFFER = 256,                   /* the longest name an old call returns (Str31), and a Pascal string buffer */
	ROOT_DIR_ID = 2,                                        /* fsRtDirID */
	STARTUP_VREF = -100,                                    /* kBootVolumeRefNum: the startup volume */
	FSSPEC_SIZE = 70,
	PB_IOVDRVINFO = 66,                                     /* ioVDrvInfo of VolumeParam: the drive number of the volume */
	VOL_ONLIN_ERR = -55, NS_DRV_ERR = -56, OFF_LIN_ERR = -65,
	READ_ERR = -19, NSV_ERR = -35, FNF_ERR = -43, PARAM_ERR = -50, TMWDO_ERR = -121, EOF_ERR = -39, FRAG_NO_MEMORY = -2809, FS_FROM_START = 1,
};

/* Darling's File Manager, late bound (the layer is linked with no framework) */
CLASSIC_LATE(int16_t, PBHOpenSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHOpenRFSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHOpenDFSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHCreateSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHDeleteSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHRenameSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHGetFInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHSetFInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHSetFLockSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHRstFLockSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHGetVolSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHSetVolSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBGetCatInfoSync, (void *pb), (pb))
CLASSIC_LATE(int32_t, FSPathMakeRef, (const uint8_t *path, void *ref, uint8_t *is_directory), (path, ref, is_directory))
CLASSIC_LATE(int16_t, FSGetCatalogInfo, (const void *ref, uint32_t which, void *info, void *name, void *spec, void *parent), (ref, which, info, name, spec, parent))
CLASSIC_LATE(int16_t, PBSetCatInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBDirCreateSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBCatMoveSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHGetVInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBFlushVolSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBUnmountVol, (void *pb), (pb))
CLASSIC_LATE(int16_t, HGetVol, (void *name, int16_t *volume, int32_t *dir), (name, volume, dir))
CLASSIC_LATE_VOID(LMSetResErr, (int16_t error), (error))
CLASSIC_LATE(int16_t, PBReadSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBWriteSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBCloseSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBSetFPosSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBGetFPosSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBGetEOFSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBSetEOFSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBAllocateSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBAllocContigSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBFlushFileSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBCatSearchSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, HOpenResFile, (int16_t volume, int32_t dir, const void *name, int8_t permission), (volume, dir, name, permission))
CLASSIC_LATE(int16_t, FSpOpenResFile, (const void *spec, int8_t permission), (spec, permission))
CLASSIC_LATE_VOID(CloseResFile, (int16_t ref), (ref))
CLASSIC_LATE_VOID(UpdateResFile, (int16_t ref), (ref))
CLASSIC_LATE(int16_t, GetTopResourceFile, (int16_t *ref), (ref))
CLASSIC_LATE(int16_t, GetNextResourceFile, (int16_t ref, int16_t *next), (ref, next))
CLASSIC_LATE_VOID(HCreateResFile, (int16_t volume, int32_t dir, const void *name), (volume, dir, name))
CLASSIC_LATE(int16_t, FSMakeFSSpec, (int16_t volume, int32_t dir, const void *name, void *spec), (volume, dir, name, spec))
CLASSIC_LATE(int16_t, FSpOpenDF, (const void *spec, int8_t permission, int16_t *ref), (spec, permission, ref))
CLASSIC_LATE(int16_t, FSpOpenRF, (const void *spec, int8_t permission, int16_t *ref), (spec, permission, ref))
CLASSIC_LATE(int16_t, FSRead, (int16_t ref, int32_t *count, void *buffer), (ref, count, buffer))
CLASSIC_LATE(int16_t, GetEOF, (int16_t ref, int32_t *eof), (ref, eof))
CLASSIC_LATE(int16_t, SetFPos, (int16_t ref, int16_t mode, int32_t offset), (ref, mode, offset))
CLASSIC_LATE(int16_t, FSClose, (int16_t ref), (ref))
CLASSIC_LATE(int16_t, FSpCreate, (const void *spec, uint32_t creator, uint32_t type, int16_t script), (spec, creator, type, script))
CLASSIC_LATE(int16_t, FSpDirCreate, (const void *spec, int16_t script, int32_t *created), (spec, script, created))
CLASSIC_LATE(int16_t, FSpDelete, (const void *spec), (spec))
CLASSIC_LATE(int16_t, FSpGetFInfo, (const void *spec, void *info), (spec, info))
CLASSIC_LATE(int16_t, FSpSetFInfo, (const void *spec, const void *info), (spec, info))
CLASSIC_LATE(int16_t, PBHGetVolParmsSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBGetFCBInfoSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHOpenDenySync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHOpenRFDenySync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBExchangeFilesSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHCopyFileSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHMoveRenameSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBLockRangeSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBUnlockRangeSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHGetDirAccessSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHSetDirAccessSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHMapIDSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBHMapNameSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBCreateFileIDRefSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBResolveFileIDRefSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, PBDeleteFileIDRefSync, (void *pb), (pb))
CLASSIC_LATE(int16_t, FSpSetFLock, (const void *spec), (spec))
CLASSIC_LATE(int16_t, FSpRstFLock, (const void *spec), (spec))
CLASSIC_LATE(int16_t, FSpCatMove, (const void *source, const void *dest), (source, dest))
CLASSIC_LATE(int16_t, FSpExchangeFiles, (const void *source, const void *dest), (source, dest))
CLASSIC_LATE(int16_t, FSpRename, (const void *spec, const void *new_name), (spec, new_name))

static const struct classic_glue_env *files_env;

/* A pointer field of a record holds a guest address, in a record of the program and in one of this file: the block it names, and the address
   of a block. The glue has already moved a field that names low memory (cg_pb_in). */
static uint8_t *named_by(const uint8_t *field)
{
	const uint32_t guest = classic_get32(field);

	return guest == 0 ? NULL : files_env != NULL ? cg_host(files_env, guest) : (uint8_t *)(uintptr_t)guest;
}

static uint32_t address_of(const void *block)
{
	return files_env != NULL ? cg_guest(files_env, block) : (uint32_t)(uintptr_t)block;
}

/* The name buffers of this file that a record names, so they have a guest address: static ones, as in the 32-bit program, or where guest memory
   has a base, those that classic_files_bind got. */
enum { LIMIT_BUFFER, VERSION_BUFFER, CATALOG_BUFFER, NAME_BUFFERS };
_Static_assert(NAME_BUFFERS * NAME_BUFFER == CLASSIC_FILES_NAMES_SIZE, "the block of name buffers (classic_files.h)");

static uint8_t *files_names;

static uint8_t *name_buffer(unsigned which)
{
	static uint8_t fixed[CLASSIC_FILES_NAMES_SIZE];

	return (files_names != NULL ? files_names : fixed) + which * NAME_BUFFER;
}

static int16_t finish(uint8_t *pb, int16_t err)
{
	classic_put16(pb + PB_IORESULT, (uint16_t)err);
	return err;
}

/* QUIRK: the volume reference number -1 names the startup volume, which Darling's File Manager numbers -100 (kBootVolumeRefNum).
   In the classic System that Darling emulates the startup volume is -1, as in System 7, where volumes were numbered from -1 in the order they were
   mounted; programs of that period hard-code it and keep it, negated, in SFSaveDisk (an installer starts the Standard File dialog on SFSaveDisk 1 and asks
   _HGetVInfo about vRefNum -1). macOS 10.14.4's Carbon File Manager answers nsvErr for -1 (black-box observation on mac148, tier 2), so the Carbon
   layer is left alone and only this classic layer translates the number, for every call that takes a volume reference number (a working directory
   reference number is not a volume reference number and is handled before). Evidence for the classic numbering: inference (tier 5), approved by the
   maintainer. Test: tests/m68k-classic/vref1 */
static int16_t classic_startup_volume_alias(int16_t vref)
{
	return vref == -1 && !classic_tb_is_wd_ref(vref) ? -100 : vref;
}

/* The volume and directory a volume specification stands for, as an old-style call takes them: 0 is the default volume and directory (ID 0 for
   Darling's File Manager), a working directory reference number is its directory, and a volume reference number is the root directory
   of the volume. A working directory number that is not open names no volume. */
static int16_t resolve(int16_t vref, int16_t *vol, int32_t *dir)
{
	int32_t proc;

	vref = classic_startup_volume_alias(vref);

	if (vref == 0) {
		*vol = 0;
		*dir = 0;
		return 0;
	}
	if (classic_tb_is_wd_ref(vref)) {
		if (!classic_tb_wd_lookup(classic_tb_process(), vref, vol, dir, &proc))
			return NSV_ERR;
		return 0;
	}
	*vol = vref;
	*dir = ROOT_DIR_ID;
	return 0;
}

/* An old-style call: its block has no directory ID, so the one of the volume specification goes into the slot that holds it in the HFS record.
   keep_slot: the call answers in that slot (the file number of GetFInfo), which is left as the call set it. */
static int16_t old_style(int16_t (*call)(void *), void *block, int keep_slot)
{
	uint8_t *pb = block;
	int16_t vref, vol, err;
	int32_t dir;
	uint32_t slot;

	if (pb == NULL)
		return PARAM_ERR;
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	if ((err = resolve(vref, &vol, &dir)) != 0)
		return finish(pb, err);
	slot = classic_get32(pb + PB_IODIRID);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vol);
	classic_put32(pb + PB_IODIRID, (uint32_t)dir);
	err = call(pb);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
	if (!keep_slot)
		classic_put32(pb + PB_IODIRID, slot);
	return err;
}

/* An HFS call: a working directory reference number with an ioDirID of 0 stands for the working directory's directory. */
static int16_t hfs_style(int16_t (*call)(void *), void *block)
{
	uint8_t *pb = block;
	int16_t vref, vol, err;
	int32_t dir, proc;

	if (pb == NULL)
		return PARAM_ERR;
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	if (!classic_tb_is_wd_ref(vref)) {
		if (classic_startup_volume_alias(vref) == vref)
			return call(pb);
		classic_put16(pb + PB_IOVREFNUM, (uint16_t)classic_startup_volume_alias(vref));
		err = call(pb);
		classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
		return err;
	}
	if (!classic_tb_wd_lookup(classic_tb_process(), vref, &vol, &dir, &proc))
		return finish(pb, NSV_ERR);
	if (classic_get32(pb + PB_IODIRID) == 0)
		classic_put32(pb + PB_IODIRID, (uint32_t)dir);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vol);
	err = call(pb);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
	return err;
}

/* A call that names a volume only: a working directory reference number stands for its volume. */
static int16_t volume_style(int16_t (*call)(void *), void *block, int answers_vref)
{
	uint8_t *pb = block;
	int16_t vref, vol, err;
	int32_t dir, proc;

	if (pb == NULL)
		return PARAM_ERR;
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	if (!classic_tb_is_wd_ref(vref)) {
		if (classic_startup_volume_alias(vref) == vref)
			return call(pb);
		classic_put16(pb + PB_IOVREFNUM, (uint16_t)classic_startup_volume_alias(vref));
		err = call(pb);
		if (!answers_vref)
			classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
		return err;
	}
	if (!classic_tb_wd_lookup(classic_tb_process(), vref, &vol, &dir, &proc))
		return finish(pb, NSV_ERR);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vol);
	err = call(pb);
	if (!answers_vref)
		classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
	return err;
}

/* An old call whose record is shorter than the HFS record of the call that serves it (Inside Macintosh: Files: IOParam is 50 bytes, FileParam
   80, VolumeParam 64, where HVolumeParam is 122): the HFS call runs on a copy of the old record in a zeroed block of the longest HFS record, and
   only the old record's own bytes are taken back. A program keeps its old record in a frame of its own, so what follows it is other data of the
   program, which the HFS call would overwrite (and the directory ID slot of the HFS record is in the last bytes of an IOParam). */
static int16_t old_record(int16_t (*serve)(void *), void *block, size_t old_size)
{
	uint8_t copy[PB_RECORD_MAX];
	int16_t err;

	if (block == NULL)
		return PARAM_ERR;
	memset(copy, 0, sizeof copy);
	memcpy(copy, block, old_size);
	err = serve(copy);
	memcpy(block, copy, old_size);
	return err;
}

/* A call that returns a name at the Pascal string pointer at offset in its record: the buffer of a program is a Str31 (Inside Macintosh: Files),
   while the host's names are up to 255 characters. Carbon's File Manager shortens the names these calls return to 31 characters itself (as macOS does, with
   the item's ID), so this is the guard of the program's buffer for a name that still comes back longer. The call writes the name into a buffer of its own, which
   holds the name given at first (a name may be an argument as well), and the program's buffer gets the name only if the call changed it, cut to 31
   characters. The classic layer runs on one thread, so one buffer is enough (name_buffer). */
static int16_t limit_name(int16_t (*call)(void *), void *block, unsigned offset)
{
	uint8_t *const given = name_buffer(LIMIT_BUFFER);
	uint8_t *pb = block, *name, before[NAME_BUFFER];
	uint32_t name_at;
	int16_t err;

	if (pb == NULL)
		return PARAM_ERR;
	name_at = classic_get32(pb + offset);
	name = named_by(pb + offset);
	if (name == NULL)
		return call(pb);
	memset(given, 0, NAME_BUFFER);
	memcpy(given, name, 1u + name[0]);
	memcpy(before, given, sizeof before);
	classic_put32(pb + offset, address_of(given));
	err = call(pb);
	classic_put32(pb + offset, name_at);
	if (memcmp(given, before, sizeof before) != 0) {
		name[0] = given[0] > OLD_NAME_MAX ? OLD_NAME_MAX : given[0];
		memcpy(name + 1, given + 1, name[0]);
	}
	return err;
}

static int16_t named_PBHGetFInfoSync(void *pb) { return limit_name(PBHGetFInfoSync, pb, PB_IONAMEPTR); }
static int16_t named_PBGetCatInfoSync(void *pb) { return limit_name(PBGetCatInfoSync, pb, PB_IONAMEPTR); }
static int16_t named_PBHGetVInfoSync(void *pb) { return limit_name(PBHGetVInfoSync, pb, PB_IONAMEPTR); }
static int16_t named_PBHGetVolSync(void *pb) { return limit_name(PBHGetVolSync, pb, PB_IONAMEPTR); }

#define OLD_STYLE(name, darling, keep, size) \
	static int16_t serve_##name(void *pb) { return old_style(darling, pb, keep); } \
	int16_t classic_##name(void *pb) { return old_record(serve_##name, pb, size); }
/* PBOpen of the driver ".Sound" is the Sound Driver's (classic_sounddrv.h); any other name is a file */
static int16_t serve_PBOpenSync(void *block)
{
	uint8_t *pb = block;
	int16_t ref, result;
	const uint8_t *name = named_by(pb + PB_IONAMEPTR);

	if (classic_sd_open_by_name(name, &ref)) {
		classic_put16(pb + PB_IOREFNUM, (uint16_t)ref);
		return finish(pb, 0);
	}
	/* Device names begin with a period. A desk accessory's NUL-prefixed resource name reaches OpenDeskAcc instead. */
	if (name != NULL && name[0] >= 2 && name[1] == '.' && classic_driver_open_named != NULL
		&& classic_driver_open_named(name, pb, &ref, &result)) {
		if (result == 0)
			classic_put16(pb + PB_IOREFNUM, (uint16_t)ref);
		return finish(pb, result);
	}
	return old_style(PBHOpenSync, block, 0);
}
int16_t classic_PBOpenSync(void *block) { return old_record(serve_PBOpenSync, block, PB_IOPARAM_END); }
OLD_STYLE(PBOpenRFSync, PBHOpenRFSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBOpenDFSync, PBHOpenDFSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBCreateSync, PBHCreateSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBDeleteSync, PBHDeleteSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBRenameSync, PBHRenameSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBGetFInfoSync, named_PBHGetFInfoSync, 1, PB_FILEPARAM_END)
OLD_STYLE(PBSetFInfoSync, PBHSetFInfoSync, 0, PB_FILEPARAM_END)
OLD_STYLE(PBSetFLockSync, PBHSetFLockSync, 0, PB_IOPARAM_END)
OLD_STYLE(PBRstFLockSync, PBHRstFLockSync, 0, PB_IOPARAM_END)

#define HFS_STYLE(name, darling) int16_t classic_##name(void *pb) { return hfs_style(darling, pb); }
HFS_STYLE(PBHOpenSync, PBHOpenSync)
HFS_STYLE(PBHOpenRFSync, PBHOpenRFSync)
HFS_STYLE(PBHOpenDFSync, PBHOpenDFSync)
HFS_STYLE(PBHCreateSync, PBHCreateSync)
HFS_STYLE(PBHDeleteSync, PBHDeleteSync)
HFS_STYLE(PBHRenameSync, PBHRenameSync)
HFS_STYLE(PBHGetFInfoSync, named_PBHGetFInfoSync)
HFS_STYLE(PBHSetFInfoSync, PBHSetFInfoSync)
HFS_STYLE(PBHSetFLockSync, PBHSetFLockSync)
HFS_STYLE(PBHRstFLockSync, PBHRstFLockSync)
HFS_STYLE(PBHSetVolSync, PBHSetVolSync)
HFS_STYLE(PBGetCatInfoSync, named_PBGetCatInfoSync)
HFS_STYLE(PBSetCatInfoSync, PBSetCatInfoSync)
HFS_STYLE(PBDirCreateSync, PBDirCreateSync)
HFS_STYLE(PBCatMoveSync, PBCatMoveSync)
HFS_STYLE(PBHOpenDenySync, PBHOpenDenySync)
HFS_STYLE(PBHOpenRFDenySync, PBHOpenRFDenySync)
HFS_STYLE(PBHGetDirAccessSync, PBHGetDirAccessSync)
HFS_STYLE(PBHSetDirAccessSync, PBHSetDirAccessSync)

/* Parameter blocks of the HFS dispatch calls whose pointer fields are not in the record the generated glue translates (ioNamePtr and the other
   fields of every call's header are): the second name of PBExchangeFiles and of the file ID calls (ioDestNamePtr), the destination and new
   names of PBHCopyFile and PBHMoveRename (ioNewName, ioCopyName), the name of PBHMapID and PBHMapName (ioObjNamePtr). Each is a 68k address
   (a 24-bit one may carry flag bits) that is turned into the address Darling's File Manager reads, for the call only. */
enum { PB_IODESTNAMEPTR = 28, PB_IONEWNAME = 28, PB_IOCOPYNAME = 32, PB_IOOBJNAMEPTR = 28 };

static int16_t extra_ptrs(int16_t (*call)(void *), void *block, const uint8_t *offsets, int count)
{
	uint8_t *pb = block;
	uint32_t saved[2];
	int16_t err;
	int i;

	if (pb == NULL)
		return PARAM_ERR;
	for (i = 0; i < count; i++) {
		saved[i] = classic_get32(pb + offsets[i]);
		if (files_env != NULL)
			classic_put32(pb + offsets[i], cg_guest(files_env, cg_ptr(files_env, saved[i])));
	}
	err = call(pb);
	for (i = 0; i < count; i++)
		classic_put32(pb + offsets[i], saved[i]);
	return err;
}

static int16_t hfs_copy(void *pb) { return hfs_style(PBHCopyFileSync, pb); }
static int16_t hfs_move_rename(void *pb) { return hfs_style(PBHMoveRenameSync, pb); }

#define EXTRA_PTRS(name, darling, ...) \
	int16_t classic_##name(void *pb) \
	{ \
		static const uint8_t offsets[] = { __VA_ARGS__ }; \
		return extra_ptrs(darling, pb, offsets, (int)sizeof offsets); \
	}
EXTRA_PTRS(PBExchangeFilesSync, PBExchangeFilesSync, PB_IODESTNAMEPTR)
EXTRA_PTRS(PBHCopyFileSync, hfs_copy, PB_IONEWNAME, PB_IOCOPYNAME)
EXTRA_PTRS(PBHMoveRenameSync, hfs_move_rename, PB_IONEWNAME, PB_IOCOPYNAME)
static int16_t named_PBHMapIDSync(void *pb) { return limit_name(PBHMapIDSync, pb, PB_IOOBJNAMEPTR); }
static int16_t named_PBResolveFileIDRefSync(void *pb) { return limit_name(PBResolveFileIDRefSync, pb, PB_IONAMEPTR); }
EXTRA_PTRS(PBHMapIDSync, named_PBHMapIDSync, PB_IOOBJNAMEPTR)
EXTRA_PTRS(PBHMapNameSync, PBHMapNameSync, PB_IOOBJNAMEPTR)
EXTRA_PTRS(PBCreateFileIDRefSync, PBCreateFileIDRefSync, PB_IODESTNAMEPTR)
EXTRA_PTRS(PBResolveFileIDRefSync, named_PBResolveFileIDRefSync, PB_IODESTNAMEPTR)
EXTRA_PTRS(PBDeleteFileIDRefSync, PBDeleteFileIDRefSync, PB_IODESTNAMEPTR)

/* The System Folder of a classic program. The first word of a volume's Finder information is the directory ID of the volume's blessed folder, the
   System Folder that a program keeps its preferences in and puts its extensions in, which it may write to. Darling's File Manager answers with the
   blessed folder of the system, /System/Library/CoreServices (as on macOS), which a user cannot write to. The classic programs have a System Folder
   of their own that is the user's, as the Classic environment of Mac OS X gave them a Mac OS 9 System Folder that was not part of /System: a
   directory of the user's home, with the folders that Mac OS keeps in a System Folder. It is made when first asked for. The ID is that of the
   directory in Darling's File Manager (a catalog lookup of its path). Zero when the folder cannot be made. */
#define CLASSIC_SYSTEM_FOLDER "Library/Classic/System Folder"

static int32_t classic_system_folder_id(void)
{
	static int32_t id;
	static int done;
	static const char *const subfolders[] = { "Preferences", "Extensions", "Control Panels", "Fonts", "Startup Items", "Apple Menu Items" };
	const char *home = getenv("HOME");
	char path[1024], sub[1100];
	/* kFSCatInfoNodeID; an FSRef is 80 bytes, the nodeID of an FSCatalogInfo (144 bytes) is at offset 8 */
	enum { CATINFO_NODE_ID = 0x10, CATINFO_NODE_ID_OFFSET = 8, FSREF_SIZE = 80, CATINFO_SIZE = 144 };
	uint8_t ref[FSREF_SIZE], info[CATINFO_SIZE];
	size_t i;

	if (done)
		return id;
	done = 1;
	if (home == NULL || home[0] != '/')
		return 0;
	snprintf(path, sizeof path, "%s/Library", home);
	mkdir(path, 0755);
	snprintf(path, sizeof path, "%s/Library/Classic", home);
	mkdir(path, 0755);
	snprintf(path, sizeof path, "%s/%s", home, CLASSIC_SYSTEM_FOLDER);
	if (mkdir(path, 0755) != 0 && errno != EEXIST)
		return 0;
	for (i = 0; i < sizeof subfolders / sizeof subfolders[0]; i++) {
		snprintf(sub, sizeof sub, "%s/%s", path, subfolders[i]);
		mkdir(sub, 0755);
	}
	/* the directory ID by way of the path: a pathname of a parameter block is in Mac OS Roman, the home directory's is not */
	if (FSPathMakeRef((const uint8_t *)path, ref, NULL) == 0 && FSGetCatalogInfo(ref, CATINFO_NODE_ID, info, NULL, NULL, NULL) == 0)
		memcpy(&id, info + CATINFO_NODE_ID_OFFSET, sizeof id);
	return id;
}

static int16_t system_folder_answer(int16_t err, void *block)
{
	uint8_t *pb = block;
	int32_t id;

	/* only the startup volume has a System Folder of the program's own (the other volumes answer with their own Finder information) */
	if (err == 0 && (int16_t)classic_get16(pb + PB_IOVREFNUM) == STARTUP_VREF && (id = classic_system_folder_id()) != 0)
		classic_put32(pb + PB_IOVFNDRINFO, (uint32_t)id);
	return err;
}

/* PBGetVInfo, the call without the H, answers from the same volume record as PBHGetVInfo: Darling's File Manager answers paramErr to the Carbon
   PBGetVInfoSync (as macOS does), which a classic program may call, so the classic call is served by PBHGetVInfoSync. The two records have the
   same fields up to the allocation blocks; the one at offset 34 is the last backup date in the old record and the modification date in the H record,
   which the backup date field of the H record (offset 72) supplies. The old record ends at offset 64 (ioVFrBlk is its last field) while the H record goes
   on to the Finder information at 90 to 121 (old_record keeps the call to the 64 bytes). */
static int16_t serve_PBGetVInfoSync(void *block)
{
	uint8_t *pb = block;
	int16_t err = volume_style(named_PBHGetVInfoSync, pb, 1);

	if (err == 0)
		classic_put32(pb + PB_IOVLSBKUP, classic_get32(pb + PB_IOVBKUP));
	return system_folder_answer(err, pb);
}
int16_t classic_PBGetVInfoSync(void *block) { return old_record(serve_PBGetVInfoSync, block, PB_VOLUME_END); }
int16_t classic_PBHGetVInfoSync(void *pb) { return system_folder_answer(volume_style(named_PBHGetVInfoSync, pb, 1), pb); }
int16_t classic_PBFlushVolSync(void *pb) { return volume_style(PBFlushVolSync, pb, 0); }

/* the calls with a name to return that Darling's File Manager serves as they are (an HFS record, no old one), with the name limited */
int16_t classic_PBHGetVolSync(void *pb) { return named_PBHGetVolSync(pb); }
int16_t classic_PBGetFCBInfoSync(void *pb) { return limit_name(PBGetFCBInfoSync, pb, PB_IONAMEPTR); }

/* PBSetVInfo (HFSDispatch selector 11) changes the volume's dates, attributes, backup date and Finder information (Inside Macintosh: Files, "Volume
   Information"). Darling's volume is the root file system of the host, which keeps none of these, and Carbon's file manager has no call that sets them.
   GUESS: the call answers what a look-up of the volume answers (a volume that is not there: nsvErr) and then succeeds without changing anything, so that a
   program that touches the volume's modification date after changing a folder goes on. The look-up runs on a copy of the parameter block, which keeps what
   the program put in its fields.
   Test: tests/m68k-classic/setvinfo1 */
int16_t classic_PBSetVInfoSync(void *pb)
{
	uint8_t copy[PB_IOVFNDRINFO + 32];

	if (pb == NULL)
		return PARAM_ERR;
	memcpy(copy, pb, sizeof copy);
	classic_put16(copy + PB_IOVOLINDEX, 0);  /* the look-up is by the volume, not by an index */
	return volume_style(PBHGetVInfoSync, copy, 0);
}
int16_t classic_PBHGetVolParmsSync(void *pb) { return volume_style(PBHGetVolParmsSync, pb, 0); }

/* Eject takes the volume away and ejects its media, as UnmountVol does and then asks the drive. The startup volume cannot be taken away while
   the system runs from it, and a fixed disk has no media to eject: the call answers what UnmountVol answers (GUESS.tsv F2); a disk image is
   unmounted and ejected by the File Manager. */
int16_t classic_PBEject(void *pb) { return volume_style(PBUnmountVol, pb, 0); }

/* OffLine takes a volume off line (its files must be closed; the volume stays in the volume queue). Darling's volume is the startup volume,
   which stays on line while the system runs from it: the call answers what UnmountVol answers (fBsyErr for the startup volume, nsvErr for a volume
   that is not there), the result codes the book lists for OffLine (GUESS.tsv F4). */
int16_t classic_PBOffLine(void *pb) { return volume_style(PBUnmountVol, pb, 0); }

/* MountVol mounts the volume in the drive that ioVRefNum numbers. A volume is on a drive (ioVDrvInfo) while it is mounted, so that a number
   which names one gives volOnLinErr. A floppy drive without a disk gives offLinErr, and any other number names no drive (nsDrvErr): result
   codes of the book's list for MountVol (GUESS.tsv F5). */
int16_t classic_PBMountVol(void *block)
{
	uint8_t *pb = block, info[128];
	int16_t drive, err;

	if (pb == NULL)
		return PARAM_ERR;
	drive = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	memset(info, 0, sizeof info);
	classic_put16(info + PB_IOVREFNUM, (uint16_t)drive);
	err = PBHGetVInfoSync(info);
	if (err == 0 && drive != 0 && drive == (int16_t)classic_get16(info + PB_IOVDRVINFO))
		return finish(pb, VOL_ONLIN_ERR);
	return finish(pb, classic_floppy_empty_drive != NULL && classic_floppy_empty_drive(drive) ? OFF_LIN_ERR : NS_DRV_ERR);
}

/* PBGetVol: the default volume's name (at ioNamePtr) and its reference number: the working directory reference number of the default directory
   (that of any user, or one for user 0 made when it has none), or the volume reference number when that is the root directory. The old record is
   the 50 bytes of IOParam: the other fields of the HFS call that serves it (the working directory's process and volume, its directory) stay in the copy. */
static int16_t serve_PBGetVolSync(void *block)
{
	uint8_t *pb = block;
	int16_t err, vol, answer;
	int32_t dir;
	uint32_t slot = classic_get32(pb + PB_IODIRID);

	err = named_PBHGetVolSync(pb);
	vol = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	dir = (int32_t)classic_get32(pb + PB_IODIRID);
	classic_put32(pb + PB_IODIRID, slot);  /* the last two bytes of IOParam (ioPosOffset) are not an answer of GetVol */
	if (err == 0) {
		struct classic_tb *tb = classic_tb_process();

		answer = dir == ROOT_DIR_ID || dir == 0 ? vol : classic_tb_wd_for_dir(tb, vol, dir);
		if (answer == 0)
			answer = classic_tb_wd_ref(tb, vol, dir, 0);
		classic_put16(pb + PB_IOVREFNUM, (uint16_t)(answer != 0 ? answer : vol));
	}
	return finish(pb, err);
}
int16_t classic_PBGetVolSync(void *block) { return old_record(serve_PBGetVolSync, block, PB_IOPARAM_END); }

/* PBSetVol: makes the volume, or the directory of a working directory reference number, or the directory a pathname names (relative to the
   directory the reference number names) the default. The name that GetVol hands out with a reference number (a bare name) is the same
   specification said twice and is dropped when a number is given. */
static int16_t serve_PBSetVolSync(void *block)
{
	uint8_t *pb = block;
	uint32_t name;
	int16_t vref, vol, err;
	int32_t dir;
	uint32_t slot;
	const uint8_t *s;

	if (pb == NULL)
		return PARAM_ERR;
	name = classic_get32(pb + PB_IONAMEPTR);
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	if (vref == 0 && name == 0)
		return finish(pb, PARAM_ERR);
	if ((err = resolve(vref, &vol, &dir)) != 0)
		return finish(pb, err);
	s = named_by(pb + PB_IONAMEPTR);
	if (vref != 0 && s != NULL && memchr(s + 1, ':', s[0]) == NULL)
		classic_put32(pb + PB_IONAMEPTR, 0);
	slot = classic_get32(pb + PB_IODIRID);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vol);
	classic_put32(pb + PB_IODIRID, (uint32_t)dir);
	err = PBHSetVolSync(pb);
	classic_put32(pb + PB_IONAMEPTR, name);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)vref);
	classic_put32(pb + PB_IODIRID, slot);
	return err;
}
int16_t classic_PBSetVolSync(void *block) { return old_record(serve_PBSetVolSync, block, PB_IOPARAM_END); }

/* PBSetFVers (the trap _SetFilType) changes the version number of a file of a flat (MFS) volume and "has no effect on hierarchical volumes"
   (Inside Macintosh volume II, "The File Manager"), which every volume of Darling is: ioVersNum and ioMisc are not read and nothing changes.
   GUESS F8: the file is still looked up, so that a missing file or volume is the result code the book lists for it (fnfErr, nsvErr). The
   look-up runs on a copy, so that the caller's block and name stay as they are. */
int16_t classic_PBSetFVersSync(void *block)
{
	uint8_t *const name = name_buffer(VERSION_BUFFER);
	uint8_t *pb = block, copy[PB_FILEPARAM_END];
	const uint8_t *given;

	if (pb == NULL)
		return PARAM_ERR;
	memset(copy, 0, sizeof copy);
	given = named_by(pb + PB_IONAMEPTR);
	if (given != NULL) {
		memcpy(name, given, 1u + given[0]);
		classic_put32(copy + PB_IONAMEPTR, address_of(name));
	}
	classic_put16(copy + PB_IOVREFNUM, classic_get16(pb + PB_IOVREFNUM));
	return finish(pb, classic_PBGetFInfoSync(copy));
}

/* The calls on an open file, whose blocks need no translation: Darling's File Manager does them */
#define AS_IT_IS(name) int16_t classic_##name##Sync(void *pb) { return name##Sync(pb); }
AS_IT_IS(PBSetFPos)
AS_IT_IS(PBGetFPos)
AS_IT_IS(PBGetEOF)
AS_IT_IS(PBSetEOF)
AS_IT_IS(PBAllocate)
AS_IT_IS(PBAllocContig)
AS_IT_IS(PBFlushFile)
AS_IT_IS(PBLockRange)
AS_IT_IS(PBUnlockRange)

/* The directory ID of the directory that the pathname name names, relative to the directory dir of the volume vol (a bare name or a partial
   pathname, as every HFS call takes it; Inside Macintosh: Files, "Specifying a File or a Directory"). fnfErr when there is no such item or it is not a
   directory. */
static int16_t named_dir(int16_t vol, int32_t dir, const uint8_t *name, int32_t *out)
{
	enum { CAT_SIZE = 128, CAT_IOFDIRINDEX = 28, CAT_IOFLATTRIB = 30, FS_DIRECTORY_BIT = 0x10 };
	uint8_t spec[FSSPEC_SIZE], cat[CAT_SIZE], *const item = name_buffer(CATALOG_BUFFER);
	int16_t err;

	if ((err = FSMakeFSSpec(vol, dir, name, spec)) != 0)
		return err == NSV_ERR ? NSV_ERR : FNF_ERR;
	/* the record names the item by a buffer of the program's memory (the call reads the field as a guest address), not the specification on the stack */
	memcpy(item, spec + 6, 1u + spec[6]);
	memset(cat, 0, sizeof cat);
	classic_put32(cat + PB_IONAMEPTR, address_of(item));
	classic_put16(cat + PB_IOVREFNUM, classic_get16(spec));
	classic_put16(cat + CAT_IOFDIRINDEX, 0);
	classic_put32(cat + PB_IODIRID, classic_get32(spec + 2));
	if ((err = PBGetCatInfoSync(cat)) != 0)
		return err;
	if ((cat[CAT_IOFLATTRIB] & FS_DIRECTORY_BIT) == 0)
		return FNF_ERR;
	*out = (int32_t)classic_get32(cat + PB_IODIRID);
	return 0;
}

/* PBOpenWD(ioNamePtr, ioVRefNum, ioWDDirID, ioWDProcID): a working directory for the directory, which must exist; ioVRefNum answers its
   reference number (the volume reference number for the root directory). The directory is the one that the name (if there is one) names
   relative to ioWDDirID: a directory ID of 0 is the directory of the volume specification. */
int16_t classic_PBOpenWDSync(void *block)
{
	uint8_t *pb = block;
	uint8_t spec[FSSPEC_SIZE];
	static const uint8_t empty[1] = { 0 };
	const uint8_t *name;
	int16_t vref, vol, err, ref;
	int32_t dir, base;

	if (pb == NULL)
		return PARAM_ERR;
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	dir = (int32_t)classic_get32(pb + PB_IODIRID);
	if (vref == 0) {
		if ((err = HGetVol(NULL, &vol, &base)) != 0)
			return finish(pb, err);
	} else if ((err = resolve(vref, &vol, &base)) != 0) {
		return finish(pb, err);
	}
	if (dir == 0)
		dir = base;
	name = named_by(pb + PB_IONAMEPTR);
	/* the directory must exist: the specification of its (empty) name is made, which fnfErr refuses */
	if (name != NULL && name[0] != 0)
		err = named_dir(vol, dir, name, &dir);
	else if ((err = FSMakeFSSpec(vol, dir, empty, spec)) != 0)
		err = err == NSV_ERR ? NSV_ERR : FNF_ERR;
	if (err != 0)
		return finish(pb, err);
	if ((ref = classic_tb_wd_ref(classic_tb_process(), vol, dir, (int32_t)classic_get32(pb + PB_IOWDPROCID))) == 0)
		return finish(pb, TMWDO_ERR);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)ref);
	return finish(pb, 0);
}

/* PBCloseWD(ioVRefNum): releases the working directory. */
int16_t classic_PBCloseWDSync(void *block)
{
	uint8_t *pb = block;
	int32_t err;

	if (pb == NULL)
		return PARAM_ERR;
	(void)classic_tb_close_wd(classic_tb_process(), (int16_t)classic_get16(pb + PB_IOVREFNUM), &err);
	return finish(pb, (int16_t)err);
}

/* PBWrite, PBRead and PBClose: the Sound Driver (reference number -4) takes the synthesizer records (classic_sounddrv.h) and answers no read;
   an installed resource driver's negative reference number reaches its prime or close routine; other reference numbers are open files. */
int16_t classic_PBWriteSync(void *block)
{
	uint8_t *pb = block;
	int16_t ref = pb != NULL ? (int16_t)classic_get16(pb + PB_IOREFNUM) : 0;

	return classic_sd_is_driver(ref) ? classic_sd_write(block, 0)
		: classic_driver_has_ref != NULL && classic_driver_has_ref(ref) ? classic_driver_dispatch(block, CLASSIC_DRIVER_WRITE) : PBWriteSync(block);
}

int16_t classic_PBReadSync(void *block)
{
	uint8_t *pb = block;
	int16_t ref = pb != NULL ? (int16_t)classic_get16(pb + PB_IOREFNUM) : 0;

	return classic_sd_is_driver(ref) ? finish(block, READ_ERR)
		: classic_driver_has_ref != NULL && classic_driver_has_ref(ref) ? classic_driver_dispatch(block, CLASSIC_DRIVER_READ) : PBReadSync(block);
}

int16_t classic_PBCloseSync(void *block)
{
	uint8_t *pb = block;
	int16_t ref = pb != NULL ? (int16_t)classic_get16(pb + PB_IOREFNUM) : 0;

	return classic_sd_is_driver(ref) ? finish(block, 0)
		: classic_driver_has_ref != NULL && classic_driver_has_ref(ref) ? finish(block, classic_driver_close(ref)) : PBCloseSync(block);
}

/* PBControl, PBStatus and PBKillIO, the Device Manager calls (the reference number of the driver is at the offset of ioRefNum, the call's
   csCode and csParam after it): sound, open resource drivers and screen-device drivers answer in that order. An unoccupied unit gives
   unitEmptyErr and a number outside the unit table gives badUnitErr through classic_tb_close_driver. */
enum { DEVICE_CONTROL, DEVICE_STATUS, DEVICE_KILL_IO };

static int16_t device_call(void *block, int kind)
{
	uint8_t *pb = block;
	int16_t ref, err;

	if (pb == NULL)
		return PARAM_ERR;
	ref = (int16_t)classic_get16(pb + PB_IOREFNUM);
	if (classic_sd_is_driver(ref))
		return kind == DEVICE_STATUS ? classic_sd_status(pb) : kind == DEVICE_KILL_IO ? classic_sd_kill(pb) : classic_sd_control(pb);
	if (classic_driver_has_ref != NULL && classic_driver_has_ref(ref))
		return classic_driver_dispatch(pb, kind == DEVICE_STATUS ? CLASSIC_DRIVER_STATUS
			: kind == DEVICE_KILL_IO ? CLASSIC_DRIVER_KILL_IO : CLASSIC_DRIVER_CONTROL);
	if (classic_video_driver_call(kind == DEVICE_STATUS, ref, kind == DEVICE_KILL_IO ? PB_KILL_IO_CODE : (int16_t)classic_get16(pb + PB_CSCODE),
		pb + PB_CSPARAM, &err))
		return finish(pb, err);
	return finish(pb, (int16_t)classic_tb_close_driver(classic_tb_process(), ref));
}

int16_t classic_PBControlSync(void *block)
{
	return device_call(block, DEVICE_CONTROL);
}

int16_t classic_PBStatusSync(void *block)
{
	return device_call(block, DEVICE_STATUS);
}

int16_t classic_PBKillIOSync(void *block)
{
	return device_call(block, DEVICE_KILL_IO);
}

/* PBGetWDInfo: classic_tb_wd_info (the answers and the errors are described there); the volume's name goes to ioNamePtr. */
static int16_t serve_PBGetWDInfoSync(void *block)
{
	uint8_t *pb = block;
	int16_t vref, index, def_vol = 0, vol, answer = 0, err;
	int32_t def_dir = 0, dir, proc;

	if (pb == NULL)
		return PARAM_ERR;
	vref = (int16_t)classic_get16(pb + PB_IOVREFNUM);
	index = (int16_t)classic_get16(pb + PB_IOWDINDEX);
	if (index < 0)
		return finish(pb, PARAM_ERR);
	/* the volume, which names the one volume (and fills the name asked for) */
	if ((err = HGetVol(named_by(pb + PB_IONAMEPTR), &def_vol, &def_dir)) != 0)
		return finish(pb, err);
	/* the number of another volume that the File Manager knows names that volume (its root directory): it is the volume of the answer then, and
	   its name is the one asked for */
	vref = classic_startup_volume_alias(vref);
	if (vref < 0 && !classic_tb_is_wd_ref(vref) && vref != def_vol) {
		uint8_t info[PB_IOVFNDRINFO + 32];

		memset(info, 0, sizeof info);
		classic_put32(info + PB_IONAMEPTR, classic_get32(pb + PB_IONAMEPTR));
		classic_put16(info + PB_IOVREFNUM, (uint16_t)vref);
		if (PBHGetVInfoSync(info) == 0) {
			def_vol = vref;
			def_dir = ROOT_DIR_ID;
		}
	}
	if ((err = (int16_t)classic_tb_wd_info(classic_tb_process(), vref, index, def_vol, def_dir, &answer, &vol, &dir, &proc)) != 0)
		return finish(pb, err);
	classic_put16(pb + PB_IOVREFNUM, (uint16_t)answer);
	classic_put32(pb + PB_IOWDPROCID, (uint32_t)proc);
	classic_put16(pb + PB_IOWDVREFNUM, (uint16_t)vol);
	classic_put32(pb + PB_IODIRID, (uint32_t)dir);
	return finish(pb, 0);
}
int16_t classic_PBGetWDInfoSync(void *block) { return limit_name(serve_PBGetWDInfoSync, block, PB_IONAMEPTR); }

/* OpenRFPerm, OpenResFile and CreateResFile name a resource file by a file name relative to the default directory, or to the volume or
   working directory of vRefNum (Inside Macintosh: More Macintosh Toolbox, Resource Manager). They are Darling's HOpenResFile and
   HCreateResFile on the volume and directory that the specification stands for. An open call answers the reference number of the file, and
   -1 with ResError set when it cannot (ResError is Darling's own: the mirror keeps the low-memory ResErr equal to it). */
int16_t classic_OpenRFPerm(const void *name, int16_t vref, uint8_t permission)
{
	int16_t vol, err;
	int32_t dir;

	if (name == NULL)
		return -1;
	if ((err = resolve(vref, &vol, &dir)) != 0) {
		LMSetResErr(err);
		return -1;
	}
	return classic_HOpenResFile(vol, dir, name, (int8_t)permission);
}

int16_t classic_OpenResFile(const void *name)
{
	return classic_OpenRFPerm(name, 0, 0);
}

void classic_CreateResFile(const void *name)
{
	int16_t vol;
	int32_t dir;

	if (name != NULL && resolve(0, &vol, &dir) == 0)
		HCreateResFile(vol, dir, name);
}

/* The asynchronous forms of the File Manager's calls (Inside Macintosh: Files, "Using the File Manager": the trap with the async bit set).
   Darling's File Manager has no queue of requests, so the call is made at once, by the synchronous form, and is complete when the trap returns:
   ioResult is set to inProgress (1) on entry, as the book says of a request that is queued, and holds the final result when the call returns (a program
   that polls it for a positive value finds the call finished), and the completion routine in ioCompletion, if there is one, is called before the trap returns, with the result in D0 and
   the parameter block's address in A0 as the book says. Its register-based procedure information is uppIOCompletionProcInfo (Mixed Mode: kRegisterBased, a two byte parameter in D0 and a four byte
   parameter in A0, whose register code is 4 as in classic_vbl.c). */
enum { PB_IOCOMPLETION = 12, IO_COMPLETION_PROC_INFO = 0x131002, IN_PROGRESS = 1 };

void classic_files_bind(const struct classic_glue_env *env, uint8_t *names)
{
	/* the address of a static buffer would be cut in a program over a base */
	assert(env == NULL || (env->base == NULL) == (names == NULL));
	files_env = env;
	files_names = names;
}

static int16_t async(int16_t (*call)(void *), void *block)
{
	uint8_t *pb = block;
	int16_t err;
	uint32_t proc, args[2], result;

	if (pb == NULL)
		return PARAM_ERR;
	proc = classic_get32(pb + PB_IOCOMPLETION);
	classic_put16(pb + PB_IORESULT, IN_PROGRESS);
	err = call(pb);
	if (proc != 0 && files_env != NULL && files_env->call68k != NULL) {
		args[0] = (uint32_t)(uint16_t)err;
		args[1] = cg_guest(files_env, pb);
		files_env->call68k(files_env->call_ctx, proc, IO_COMPLETION_PROC_INFO, args, NULL, 0, &result);
	}
	return err;
}

#define ASYNC(name, sync) int16_t classic_##name##Async(void *pb) { return async(sync, pb); }
ASYNC(PBRead, classic_PBReadSync)
ASYNC(PBClose, classic_PBCloseSync)
int16_t classic_PBWriteAsync(void *pb)
{
	uint8_t *block = pb;
	int16_t ref = block != NULL ? (int16_t)classic_get16(block + PB_IOREFNUM) : 0;

	return classic_sd_is_driver(ref) ? classic_sd_write(pb, 1) : async(classic_PBWriteSync, pb);
}
ASYNC(PBSetFPos, PBSetFPosSync)
ASYNC(PBGetFPos, PBGetFPosSync)
ASYNC(PBGetEOF, PBGetEOFSync)
ASYNC(PBSetEOF, PBSetEOFSync)
ASYNC(PBAllocate, PBAllocateSync)
ASYNC(PBFlushFile, PBFlushFileSync)
ASYNC(PBOpen, classic_PBOpenSync)
ASYNC(PBOpenRF, classic_PBOpenRFSync)
ASYNC(PBCreate, classic_PBCreateSync)
ASYNC(PBDelete, classic_PBDeleteSync)
ASYNC(PBGetFInfo, classic_PBGetFInfoSync)
ASYNC(PBSetFInfo, classic_PBSetFInfoSync)
ASYNC(PBRename, classic_PBRenameSync)
ASYNC(PBHOpen, classic_PBHOpenSync)
ASYNC(PBHOpenRF, classic_PBHOpenRFSync)
ASYNC(PBHOpenDF, classic_PBHOpenDFSync)
ASYNC(PBHGetFInfo, classic_PBHGetFInfoSync)
ASYNC(PBHSetFInfo, classic_PBHSetFInfoSync)
ASYNC(PBHCreate, classic_PBHCreateSync)
ASYNC(PBHDelete, classic_PBHDeleteSync)
ASYNC(PBGetCatInfo, classic_PBGetCatInfoSync)
ASYNC(PBFlushVol, classic_PBFlushVolSync)
ASYNC(PBGetVInfo, classic_PBGetVInfoSync)
ASYNC(PBControl, classic_PBControlSync)
ASYNC(PBStatus, classic_PBStatusSync)
ASYNC(PBKillIO, classic_PBKillIOSync)
ASYNC(PBHGetVInfo, classic_PBHGetVInfoSync)
ASYNC(PBSetVInfo, classic_PBSetVInfoSync)
ASYNC(PBHRename, classic_PBHRenameSync)
ASYNC(PBGetVol, classic_PBGetVolSync)
ASYNC(PBHGetVol, classic_PBHGetVolSync)
ASYNC(PBCatSearch, PBCatSearchSync)
ASYNC(PBSetVol, classic_PBSetVolSync)
ASYNC(PBHSetVol, classic_PBHSetVolSync)
ASYNC(PBSetFLock, classic_PBSetFLockSync)
ASYNC(PBHSetFLock, classic_PBHSetFLockSync)
ASYNC(PBRstFLock, classic_PBRstFLockSync)
ASYNC(PBHRstFLock, classic_PBHRstFLockSync)
ASYNC(PBOpenWD, classic_PBOpenWDSync)
ASYNC(PBCloseWD, classic_PBCloseWDSync)
ASYNC(PBGetWDInfo, classic_PBGetWDInfoSync)
ASYNC(PBCatMove, classic_PBCatMoveSync)
ASYNC(PBDirCreate, classic_PBDirCreateSync)
ASYNC(PBGetFCBInfo, classic_PBGetFCBInfoSync)
ASYNC(PBSetCatInfo, classic_PBSetCatInfoSync)
ASYNC(PBOpenDF, classic_PBOpenDFSync)
ASYNC(PBHGetVolParms, classic_PBHGetVolParmsSync)
ASYNC(PBHOpenDeny, classic_PBHOpenDenySync)
ASYNC(PBExchangeFiles, classic_PBExchangeFilesSync)
ASYNC(PBHCopyFile, classic_PBHCopyFileSync)
ASYNC(PBHMoveRename, classic_PBHMoveRenameSync)
ASYNC(PBLockRange, PBLockRangeSync)
ASYNC(PBUnlockRange, PBUnlockRangeSync)
ASYNC(PBHGetDirAccess, classic_PBHGetDirAccessSync)
ASYNC(PBHSetDirAccess, classic_PBHSetDirAccessSync)
ASYNC(PBHMapID, classic_PBHMapIDSync)
ASYNC(PBHMapName, classic_PBHMapNameSync)
ASYNC(PBCreateFileIDRef, classic_PBCreateFileIDRefSync)
ASYNC(PBResolveFileIDRef, classic_PBResolveFileIDRefSync)
ASYNC(PBDeleteFileIDRef, classic_PBDeleteFileIDRefSync)

/* ---- file specifications ---- */

/* PBMakeFSSpec: FSMakeFSSpec with the arguments of a parameter block (ioVRefNum, ioDirID, ioNamePtr) and the specification at ioMisc */
int16_t classic_PBMakeFSSpecSync(void *block)
{
	enum { PB_IOMISC = 28 };
	uint8_t *pb = block;
	void *spec;

	if (pb == NULL)
		return PARAM_ERR;
	spec = named_by(pb + PB_IOMISC);
	if (spec == NULL)
		return finish(pb, PARAM_ERR);
	return finish(pb, classic_FSMakeFSSpec((int16_t)classic_get16(pb + PB_IOVREFNUM), (int32_t)classic_get32(pb + PB_IODIRID),
		named_by(pb + PB_IONAMEPTR), spec));
}

/* FSMakeFSSpec(vRefNum, dirID, fileName, spec): a working directory reference number with a dirID of 0 stands for the working directory's
   directory (the same rule as an HFS parameter block's). */
int16_t classic_FSMakeFSSpec(int16_t volume, int32_t dir, const void *name, void *spec)
{
	int32_t wd_dir, proc;
	int16_t vol;

	if (classic_tb_is_wd_ref(volume)) {
		if (!classic_tb_wd_lookup(classic_tb_process(), volume, &vol, &wd_dir, &proc))
			return NSV_ERR;
		volume = vol;
		if (dir == 0)
			dir = wd_dir;
	}
	return FSMakeFSSpec(volume, dir, name, spec);
}

/* The specification as Darling's File Manager takes it: a working directory reference number in its volume slot is replaced by the volume,
   and a parent directory ID of 0 by the working directory's directory. Returns the specification to pass on (the argument itself when
   it needs no change, else copy), or NULL with *err set for a working directory that is not open. */
static const uint8_t *spec_of(const void *spec, uint8_t copy[FSSPEC_SIZE], int16_t *err)
{
	const uint8_t *in = spec;
	int16_t vol;
	int32_t dir, proc;

	if (in == NULL || !classic_tb_is_wd_ref((int16_t)classic_get16(in))) {
		*err = in == NULL ? PARAM_ERR : 0;
		return in;
	}
	if (!classic_tb_wd_lookup(classic_tb_process(), (int16_t)classic_get16(in), &vol, &dir, &proc)) {
		*err = NSV_ERR;
		return NULL;
	}
	memcpy(copy, in, FSSPEC_SIZE);
	classic_put16(copy, (uint16_t)vol);
	if (classic_get32(in + 2) == 0)
		classic_put32(copy + 2, (uint32_t)dir);
	*err = 0;
	return copy;
}

#define WITH_SPEC(call) \
	uint8_t copy[FSSPEC_SIZE]; \
	int16_t err; \
	const uint8_t *s = spec_of(spec, copy, &err); \
	if (s == NULL) \
		return err; \
	return call

int16_t classic_FSpOpenDF(const void *spec, int8_t permission, int16_t *ref) { WITH_SPEC(FSpOpenDF(s, permission, ref)); }
int16_t classic_FSpOpenRF(const void *spec, int8_t permission, int16_t *ref) { WITH_SPEC(FSpOpenRF(s, permission, ref)); }
int16_t classic_FSpCreate(const void *spec, uint32_t creator, uint32_t type, int16_t script) { WITH_SPEC(FSpCreate(s, creator, type, script)); }
int16_t classic_FSpDirCreate(const void *spec, int16_t script, int32_t *created) { WITH_SPEC(FSpDirCreate(s, script, created)); }
int16_t classic_FSpDelete(const void *spec) { WITH_SPEC(FSpDelete(s)); }
int16_t classic_FSpGetFInfo(const void *spec, void *info) { WITH_SPEC(FSpGetFInfo(s, info)); }
int16_t classic_FSpSetFInfo(const void *spec, const void *info) { WITH_SPEC(FSpSetFInfo(s, info)); }
int16_t classic_FSpRename(const void *spec, const void *new_name) { WITH_SPEC(FSpRename(s, new_name)); }
int16_t classic_FSpSetFLock(const void *spec) { WITH_SPEC(FSpSetFLock(s)); }
int16_t classic_FSpRstFLock(const void *spec) { WITH_SPEC(FSpRstFLock(s)); }

/* Reads count bytes at offset of the open access path ref: eofErr for a short read, File Manager errors as they are */
static int16_t read_at(int16_t ref, uint32_t offset, void *buf, int32_t count)
{
	int32_t n = count;
	int16_t err;

	if ((err = SetFPos(ref, FS_FROM_START, (int32_t)offset)) != 0 || (err = FSRead(ref, &n, buf)) != 0)
		return err;
	return n == count ? 0 : EOF_ERR;
}

/* TopMapHndl, the handle to the resource map of the most recently opened resource file (Inside Macintosh volume I, "The Resource Manager", and More
   Macintosh Toolbox, "Resource Manager", the resource map). Each map in memory has the handle to the next one, so that the maps form a chain from the
   newest file to the application's own, and each has its file's reference number: a program finds the map of a file it opened by walking the chain.
   The map is the one the file has, after the copy of the resource header it begins with, with those two fields filled in. The blocks are copies that
   Darling's Resource Manager does not use: changes to the resources do not show in them (GUESS RM5). Only for a heap that is the classic layer's
   zone, where the program reaches the handles. */
enum { MAP_NEXT = 16, MAP_REF = 20, MAP_FIXED = 22, MAX_MAPS = 64 };

static struct {
	struct classic_zone *zone;
	const struct classic_glue_env *env;
	struct { int16_t ref; uint32_t handle; int32_t length; } map[MAX_MAPS];
	int n;
} top_maps;

/* The block of a map, or NULL: a program can write the chain's handles and dispose of the blocks, so a handle is followed only if it is one of
   the zone's with room for the map's fixed fields */
static uint8_t *map_block(uint32_t handle)
{
	if (classic_zone_handle_size(top_maps.zone, handle) < MAP_FIXED)
		return NULL;
	return cg_host(top_maps.env, classic_zone_deref(top_maps.zone, handle));
}

/* The low memory global, or NULL */
static uint8_t *top_map_global(void)
{
	struct classic_error err = { 0 };
	uint8_t *low = cg_host(top_maps.env, top_maps.env->lowmem);
	uint32_t at;

	return low != NULL && classic_lowmem_address("TopMapHndl", 4, &at, &err) == CLASSIC_OK ? low + at : NULL;
}

/* Puts the map of a newly opened file at the head of the chain; a file that is open already keeps its place */
static void top_map_opened(int16_t ref)
{
	uint8_t header[16], *block, *top;
	uint32_t map_at, map_len, h;
	int32_t eof = 0;
	int i;

	if (top_maps.zone == NULL || ref <= 0 || top_maps.n == MAX_MAPS || (top = top_map_global()) == NULL)
		return;
	for (i = 0; i < top_maps.n; i++)
		if (top_maps.map[i].ref == ref)
			return;
	if (read_at(ref, 0, header, sizeof header) != 0 || GetEOF(ref, &eof) != 0)
		goto rewind;
	map_at = classic_get32(header + 4);
	map_len = classic_get32(header + 12);
	/* the map's fixed part is 28 bytes, then the type list; all of it inside the fork */
	if (map_len < 28 || map_at > (uint32_t)eof || map_len > (uint32_t)eof - map_at)
		goto rewind;
	if ((h = classic_zone_new_handle(top_maps.zone, (int32_t)map_len, 1)) == 0)
		goto rewind;
	block = map_block(h);
	if (block == NULL || read_at(ref, map_at, block, (int32_t)map_len) != 0) {
		classic_zone_dispose_handle(top_maps.zone, h);
		goto rewind;
	}
	memcpy(block, header, sizeof header);
	memcpy(block + MAP_NEXT, top, 4);
	classic_put16(block + MAP_REF, (uint16_t)ref);
	classic_put32(top, h);
	top_maps.map[top_maps.n].ref = ref;
	top_maps.map[top_maps.n].length = (int32_t)map_len;
	top_maps.map[top_maps.n++].handle = h;
rewind:
	/* the program finds the mark where a newly opened path has it */
	SetFPos(ref, FS_FROM_START, 0);
}

/* Takes the map of a file that is being closed out of the chain */
static void top_map_closed(int16_t ref)
{
	uint8_t *top, *link, *block, *own;
	uint32_t h, at;
	int i, k;

	if (top_maps.zone == NULL || (top = top_map_global()) == NULL)
		return;
	for (i = 0; i < top_maps.n && top_maps.map[i].ref != ref; i++)
		;
	if (i == top_maps.n)
		return;
	h = top_maps.map[i].handle;
	/* still the block made here: the program may have disposed of it, and the handle may serve something else by now */
	own = classic_zone_handle_size(top_maps.zone, h) == top_maps.map[i].length ? map_block(h) : NULL;
	if (own != NULL && classic_get16(own + MAP_REF) != (uint16_t)ref)
		own = NULL;
	if (own != NULL) {
		link = top;
		for (k = 0; k < MAX_MAPS && link != NULL; k++) {
			at = classic_get32(link);
			if (at == h) {
				memcpy(link, own + MAP_NEXT, 4);
				break;
			}
			block = at != 0 ? map_block(at) : NULL;
			link = block != NULL ? block + MAP_NEXT : NULL;
		}
		classic_zone_dispose_handle(top_maps.zone, h);
	}
	top_maps.map[i] = top_maps.map[--top_maps.n];
}

/* Starts the chain with the application's file */
void classic_files_publish_top_map(struct classic_zone *zone, const struct classic_glue_env *env, int16_t ref)
{
	uint8_t *top;

	top_maps.zone = env != NULL ? zone : NULL;
	top_maps.env = env;
	top_maps.n = 0;
	if (top_maps.zone == NULL || (top = top_map_global()) == NULL)
		return;
	classic_put32(top, 0);
	top_map_opened(ref);
}

int16_t classic_HOpenResFile(int16_t volume, int32_t dir, const void *name, int8_t permission)
{
	int16_t ref = HOpenResFile(volume, dir, name, permission);

	top_map_opened(ref);
	return ref;
}

int16_t classic_FSpOpenResFile(const void *spec, int8_t permission)
{
	int16_t ref = FSpOpenResFile(spec, permission);

	top_map_opened(ref);
	return ref;
}

void classic_CloseResFile(int16_t ref)
{
	classic_reshandles_write_back();
	top_map_closed(ref);
	CloseResFile(ref);
}

/* Writes what the program added or changed in every resource file of its chain and never wrote itself, as the quit of an application
   does (Inside Macintosh volume I, "The Resource Manager": the files are closed, which updates them). The files are updated and left
   open: the process ends next, and until then other parts of it may still read them. The bottom file of the chain is the System
   file (SysMap), which is not the program's. */
void classic_update_resource_files(void)
{
	int16_t ref = 0, next;

	if (GetTopResourceFile(&ref) != 0)
		return;
	classic_reshandles_write_back();
	for (; ref > 0; ref = next) {
		next = 0;
		if (GetNextResourceFile(ref, &next) != 0 || next <= 0)
			break;
		UpdateResFile(ref);
	}
}

/* Reads length bytes of the data fork of the file a specification names, from offset (GUESS C153): length 0 is to the end of the fork. A range
   that is not inside the fork, and a short read, are eofErr; an empty range is paramErr; the sum is made in 64 bits and checked before the
   buffer is allocated. The buffer (malloc) is the caller's to free; the fork is closed on every path after it was opened. */
int16_t classic_fork_read(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got)
{
	int16_t ref, err;
	int32_t eof = 0, count;
	uint64_t end;
	uint8_t *data;

	*buf = NULL;
	*got = 0;
	if ((err = classic_FSpOpenDF(spec, 1, &ref)) != 0)   /* fsRdPerm */
		return err;
	if ((err = GetEOF(ref, &eof)) != 0)
		goto done;
	end = length == 0 ? (uint64_t)(uint32_t)eof : (uint64_t)offset + length;
	if (offset > (uint32_t)eof || end > (uint32_t)eof) {
		err = EOF_ERR;
		goto done;
	}
	if (end == offset) {
		err = PARAM_ERR;
		goto done;
	}
	if ((data = malloc((size_t)(end - offset))) == NULL) {
		err = FRAG_NO_MEMORY;
		goto done;
	}
	count = (int32_t)(end - offset);
	if ((err = SetFPos(ref, FS_FROM_START, (int32_t)offset)) == 0 && (err = FSRead(ref, &count, data)) == 0 && count != (int32_t)(end - offset))
		err = EOF_ERR;
	if (err != 0) {
		free(data);
		goto done;
	}
	*buf = data;
	*got = (uint32_t)count;
done:
	FSClose(ref);
	return err;
}

/* The two-specification calls: both specifications are turned into the volume and directory they stand for. */
int16_t classic_FSpCatMove(const void *source, const void *dest)
{
	uint8_t copy1[FSSPEC_SIZE], copy2[FSSPEC_SIZE];
	int16_t err;
	const uint8_t *a = spec_of(source, copy1, &err), *b;

	if (a == NULL)
		return err;
	if ((b = spec_of(dest, copy2, &err)) == NULL)
		return err;
	return FSpCatMove(a, b);
}

int16_t classic_FSpExchangeFiles(const void *source, const void *dest)
{
	uint8_t copy1[FSSPEC_SIZE], copy2[FSSPEC_SIZE];
	int16_t err;
	const uint8_t *a = spec_of(source, copy1, &err), *b;

	if (a == NULL)
		return err;
	if ((b = spec_of(dest, copy2, &err)) == NULL)
		return err;
	return FSpExchangeFiles(a, b);
}
