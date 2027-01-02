/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The File Manager calls of a 68k application that name an item relative to a volume, a working directory or the default directory
   (Inside Macintosh volume IV, "The File Manager"; Inside Macintosh: Files, "Working Directories" and "Specifying a Volume"). Darling's File
   Manager (CarbonCore FileManagerHFS) names an item by volume, directory ID and name; the calls here turn the older addressing into that:

   - an old-style call (PBOpen, PBCreate, PBDelete, PBRename, PBGetFInfo, PBSetFInfo, PBSetFLock, PBRstFLock, PBOpenRF, PBOpenDF, PBGetVol,
     PBSetVol) has no directory ID in its block. Its ioVRefNum is 0 (the default volume and directory), a working directory reference number
     of the classic layer's table (classic_toolbox.h: made by OpenWD, and for the directory of a Standard File reply) or a volume reference
     number (the root directory of the volume). The directory ID is put into the block's ioDirID slot (offset 48, the file number of the old
     records) for the call, and the slot and ioVRefNum are put back after it, except where the call answers there.
   - an HFS call (the PBH calls, PBGetCatInfo, PBSetCatInfo, PBDirCreate, PBCatMove) given a working directory reference number and an ioDirID
     of 0 means the working directory's directory.
   - the calls that name a volume only (PBGetVInfo, PBHGetVInfo, PBFlushVol, PBEject) accept a working directory reference number for its volume.
   - the working directory calls of the HFS dispatch trap (PBOpenWD, PBCloseWD, PBGetWDInfo) act on the table.
   The functions take the parameter block (68k layout, big-endian) whose pointer fields the generated glue has translated; they answer the result
   and store it in ioResult. */
#ifndef CLASSIC_FILES_H
#define CLASSIC_FILES_H

#include <stdint.h>

struct classic_glue_env;

/* old-style calls */
int16_t classic_PBOpenSync(void *pb);
int16_t classic_PBWriteSync(void *pb);
int16_t classic_PBReadSync(void *pb);
int16_t classic_PBCloseSync(void *pb);
int16_t classic_PBOpenRFSync(void *pb);
int16_t classic_PBOpenDFSync(void *pb);
int16_t classic_PBCreateSync(void *pb);
int16_t classic_PBDeleteSync(void *pb);
int16_t classic_PBRenameSync(void *pb);
int16_t classic_PBGetFInfoSync(void *pb);
int16_t classic_PBSetFInfoSync(void *pb);
int16_t classic_PBSetFLockSync(void *pb);
int16_t classic_PBRstFLockSync(void *pb);
int16_t classic_PBSetFVersSync(void *pb);
int16_t classic_PBSetFPosSync(void *pb);
int16_t classic_PBGetFPosSync(void *pb);
int16_t classic_PBGetEOFSync(void *pb);
int16_t classic_PBSetEOFSync(void *pb);
int16_t classic_PBAllocateSync(void *pb);
int16_t classic_PBAllocContigSync(void *pb);
int16_t classic_PBFlushFileSync(void *pb);
int16_t classic_PBLockRangeSync(void *pb);
int16_t classic_PBUnlockRangeSync(void *pb);
int16_t classic_PBMakeFSSpecSync(void *pb);
int16_t classic_PBGetVolSync(void *pb);
int16_t classic_PBHGetVolSync(void *pb);
int16_t classic_PBGetFCBInfoSync(void *pb);
int16_t classic_PBSetVolSync(void *pb);
int16_t classic_PBEject(void *pb);

/* HFS calls */
int16_t classic_PBHOpenSync(void *pb);
int16_t classic_PBHOpenRFSync(void *pb);
int16_t classic_PBHOpenDFSync(void *pb);
int16_t classic_PBHCreateSync(void *pb);
int16_t classic_PBHDeleteSync(void *pb);
int16_t classic_PBHRenameSync(void *pb);
int16_t classic_PBHGetFInfoSync(void *pb);
int16_t classic_PBHSetFInfoSync(void *pb);
int16_t classic_PBHSetFLockSync(void *pb);
int16_t classic_PBHRstFLockSync(void *pb);
int16_t classic_PBHSetVolSync(void *pb);
int16_t classic_PBGetCatInfoSync(void *pb);
int16_t classic_PBSetCatInfoSync(void *pb);
int16_t classic_PBDirCreateSync(void *pb);
int16_t classic_PBCatMoveSync(void *pb);

/* the FSSpec calls of the high-level dispatch trap: a file specification names the item by volume, parent directory ID and name; a working
   directory reference number in its volume slot (the one a program got from OpenWD, or from a call that answers one) is turned into
   the volume and directory, as FSMakeFSSpec does for its arguments */
int16_t classic_FSMakeFSSpec(int16_t volume, int32_t dir, const void *name, void *spec);
int16_t classic_FSpOpenDF(const void *spec, int8_t permission, int16_t *ref);
int16_t classic_FSpOpenRF(const void *spec, int8_t permission, int16_t *ref);
int16_t classic_FSpCreate(const void *spec, uint32_t creator, uint32_t type, int16_t script);
int16_t classic_FSpDirCreate(const void *spec, int16_t script, int32_t *created);
int16_t classic_FSpDelete(const void *spec);
int16_t classic_FSpGetFInfo(const void *spec, void *info);
int16_t classic_FSpSetFInfo(const void *spec, const void *info);
int16_t classic_FSpRename(const void *spec, const void *new_name);
/* Reads length bytes (0: to the end) of the data fork of the file the specification names, from offset, into a malloc'd buffer the caller
   frees. eofErr if the range is not inside the fork, paramErr if it is empty, fragNoMem if malloc fails; File Manager errors as they are. */
int16_t classic_fork_read(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got);
/* Publishes TopMapHndl for the application's resource file ref, a handle of the zone (classic_files.c) */
struct classic_zone;
void classic_files_publish_top_map(struct classic_zone *zone, const struct classic_glue_env *env, int16_t ref);

int16_t classic_FSpSetFLock(const void *spec);
int16_t classic_FSpRstFLock(const void *spec);
int16_t classic_FSpCatMove(const void *source, const void *dest);
int16_t classic_FSpExchangeFiles(const void *source, const void *dest);
/* the HFS calls that follow the file-sharing and copy parts of the book */
int16_t classic_PBHOpenDenySync(void *pb);
int16_t classic_PBHOpenRFDenySync(void *pb);
int16_t classic_PBExchangeFilesSync(void *pb);
int16_t classic_PBHMapIDSync(void *pb);
int16_t classic_PBHMapNameSync(void *pb);
int16_t classic_PBCreateFileIDRefSync(void *pb);
int16_t classic_PBResolveFileIDRefSync(void *pb);
int16_t classic_PBDeleteFileIDRefSync(void *pb);
int16_t classic_PBHCopyFileSync(void *pb);
int16_t classic_PBHMoveRenameSync(void *pb);
int16_t classic_PBHGetDirAccessSync(void *pb);
int16_t classic_PBHSetDirAccessSync(void *pb);
/* volumes */
int16_t classic_PBOffLine(void *pb);
int16_t classic_PBMountVol(void *pb);
int16_t classic_PBGetVInfoSync(void *pb);
int16_t classic_PBHGetVInfoSync(void *pb);
int16_t classic_PBSetVInfoSync(void *pb);
int16_t classic_PBFlushVolSync(void *pb);
int16_t classic_PBHGetVolParmsSync(void *pb);

/* the Device Manager: sound, video and open resource drivers */
int16_t classic_PBControlSync(void *pb);
int16_t classic_PBStatusSync(void *pb);
int16_t classic_PBKillIOSync(void *pb);

/* the Resource Manager's calls that name a file relative to the default directory */
int16_t classic_OpenRFPerm(const void *name, int16_t vref, uint8_t permission);
int16_t classic_OpenResFile(const void *name);
void classic_CreateResFile(const void *name);
/* HOpenResFile, FSpOpenResFile and CloseResFile, keeping the chain of resource maps that TopMapHndl heads */
int16_t classic_HOpenResFile(int16_t volume, int32_t dir, const void *name, int8_t permission);
int16_t classic_FSpOpenResFile(const void *spec, int8_t permission);
void classic_CloseResFile(int16_t ref);
void classic_update_resource_files(void);

/* working directories */
int16_t classic_PBOpenWDSync(void *pb);
int16_t classic_PBCloseWDSync(void *pb);
int16_t classic_PBGetWDInfoSync(void *pb);

/* The program's memory, NULL when the launch is over: the asynchronous forms are made at once, with the completion routine called before the
   trap returns. Where env has a base, names is a block of guest memory for the names that these calls put in a record of their own. It is not
   in the program's heap: an allocation there moves blocks, and the program's record and name may be in one. Without a base it is NULL. */
enum { CLASSIC_FILES_NAMES_SIZE = 512 };
void classic_files_bind(const struct classic_glue_env *env, uint8_t *names);
/* Publishes FCBSPtr, VCBQHdr and DefVCBPtr in low memory (classic_files.c) */
void classic_files_publish_tables(const struct classic_glue_env *env);
int16_t classic_PBReadAsync(void *pb);
int16_t classic_PBWriteAsync(void *pb);
int16_t classic_PBCloseAsync(void *pb);
int16_t classic_PBSetFPosAsync(void *pb);
int16_t classic_PBGetFPosAsync(void *pb);
int16_t classic_PBGetEOFAsync(void *pb);
int16_t classic_PBSetEOFAsync(void *pb);
int16_t classic_PBAllocateAsync(void *pb);
int16_t classic_PBFlushFileAsync(void *pb);
int16_t classic_PBOpenAsync(void *pb);
int16_t classic_PBOpenRFAsync(void *pb);
int16_t classic_PBCreateAsync(void *pb);
int16_t classic_PBDeleteAsync(void *pb);
int16_t classic_PBGetFInfoAsync(void *pb);
int16_t classic_PBSetFInfoAsync(void *pb);
int16_t classic_PBRenameAsync(void *pb);
int16_t classic_PBHOpenAsync(void *pb);
int16_t classic_PBHOpenRFAsync(void *pb);
int16_t classic_PBHOpenDFAsync(void *pb);
int16_t classic_PBHGetFInfoAsync(void *pb);
int16_t classic_PBHSetFInfoAsync(void *pb);
int16_t classic_PBHCreateAsync(void *pb);
int16_t classic_PBHDeleteAsync(void *pb);
int16_t classic_PBGetCatInfoAsync(void *pb);
int16_t classic_PBFlushVolAsync(void *pb);
int16_t classic_PBGetVInfoAsync(void *pb);
int16_t classic_PBControlAsync(void *pb);
int16_t classic_PBStatusAsync(void *pb);
int16_t classic_PBKillIOAsync(void *pb);
int16_t classic_PBHGetVInfoAsync(void *pb);
int16_t classic_PBSetVInfoAsync(void *pb);
int16_t classic_PBHRenameAsync(void *pb);
int16_t classic_PBGetVolAsync(void *pb);
int16_t classic_PBHGetVolAsync(void *pb);
int16_t classic_PBCatSearchAsync(void *pb);
int16_t classic_PBSetVolAsync(void *pb);
int16_t classic_PBHSetVolAsync(void *pb);
int16_t classic_PBSetFLockAsync(void *pb);
int16_t classic_PBHSetFLockAsync(void *pb);
int16_t classic_PBRstFLockAsync(void *pb);
int16_t classic_PBHRstFLockAsync(void *pb);
int16_t classic_PBOpenWDAsync(void *pb);
int16_t classic_PBCloseWDAsync(void *pb);
int16_t classic_PBGetWDInfoAsync(void *pb);
int16_t classic_PBCatMoveAsync(void *pb);
int16_t classic_PBDirCreateAsync(void *pb);
int16_t classic_PBGetFCBInfoAsync(void *pb);
int16_t classic_PBSetCatInfoAsync(void *pb);
int16_t classic_PBOpenDFAsync(void *pb);
int16_t classic_PBHGetVolParmsAsync(void *pb);
int16_t classic_PBHOpenDenyAsync(void *pb);
int16_t classic_PBExchangeFilesAsync(void *pb);
int16_t classic_PBHCopyFileAsync(void *pb);
int16_t classic_PBHMoveRenameAsync(void *pb);
int16_t classic_PBLockRangeAsync(void *pb);
int16_t classic_PBUnlockRangeAsync(void *pb);
int16_t classic_PBHGetDirAccessAsync(void *pb);
int16_t classic_PBHSetDirAccessAsync(void *pb);
int16_t classic_PBHMapIDAsync(void *pb);
int16_t classic_PBHMapNameAsync(void *pb);
int16_t classic_PBCreateFileIDRefAsync(void *pb);
int16_t classic_PBResolveFileIDRefAsync(void *pb);
int16_t classic_PBDeleteFileIDRefAsync(void *pb);

#endif
