/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The bridge routines of the File Manager calls of InterfaceLib that Darling's Carbon does not export (Inside Macintosh: Files, "Summary of
   the File Manager"): the old-style and asynchronous parameter block calls and a few high-level ones. They are served by the classic layer's
   calls (Classic/classic_files.h), which a PowerPC parameter block fits as it is (the 68k record layout, big-endian, 32-bit pointers).
   cfm_classic_files_stub.c stands in for them in a build without the classic layer's files. */
#ifndef CFM_CLASSIC_FILES_H
#define CFM_CLASSIC_FILES_H

#include "cfm_toolbox.h"

/* PBxxxSync and PBxxxAsync are both bridged */
#define CFM_CLASSIC_PB_BOTH(X) \
	X(PBOpenRF) X(PBOpenDF) X(PBCreate) X(PBRename) X(PBGetFInfo) X(PBSetFInfo) \
	X(PBSetFLock) X(PBRstFLock) X(PBSetFVers) X(PBGetVol) X(PBSetVol) X(PBOpenWD) \
	X(PBCloseWD) X(PBGetVInfo) X(PBSetVInfo) X(PBMakeFSSpec) \
	CFM_CLASSIC_PB_VOLUME(X)
/* the HFS calls that name a file, a directory or a volume: Darling's Carbon exports the Sync form, but it does not know the working directory
   reference numbers that a classic program may have in ioVRefNum */
#define CFM_CLASSIC_PB_VOLUME(X) \
	X(PBFlushVol) X(PBHGetVInfo) X(PBHSetVol) X(PBHGetVolParms) X(PBHOpen) X(PBHOpenRF) X(PBHOpenDF) \
	X(PBHCreate) X(PBHDelete) X(PBHRename) X(PBHGetFInfo) X(PBHSetFInfo) X(PBHSetFLock) \
	X(PBHRstFLock) X(PBCatMove) X(PBDirCreate) X(PBHOpenDeny) X(PBHOpenRFDeny) X(PBGetCatInfo) X(PBSetCatInfo)
/* only PBxxxAsync is bridged: PBxxxSync is Carbon's or has a bridge routine of its own */
#define CFM_CLASSIC_PB_ASYNC(X) \
	X(PBClose) X(PBRead) X(PBWrite) X(PBGetFPos) X(PBSetFPos) X(PBGetEOF) \
	X(PBSetEOF) X(PBAllocate) X(PBAllocContig) X(PBFlushFile) \
	X(PBHGetVol) X(PBDelete) X(PBGetWDInfo) X(PBExchangeFiles) X(PBHCopyFile) X(PBHMoveRename) X(PBLockRange) X(PBUnlockRange) \
	X(PBHGetDirAccess) X(PBHSetDirAccess) X(PBHMapID) X(PBHMapName) X(PBCreateFileIDRef) X(PBResolveFileIDRef) \
	X(PBDeleteFileIDRef)
/* calls with no Sync or Async form of their own name */
#define CFM_CLASSIC_PB_PLAIN(X) \
	X(PBMountVol) X(PBOffLine) X(PBEject)
/* calls documented without a Sync or Async form, which InterfaceLib has under those names too; PBUnmountVol is PBEject's */
#define CFM_CLASSIC_PB_FORMS(X) \
	X(PBMountVol) X(PBOffLine) X(PBEject)
/* high-level calls */
#define CFM_CLASSIC_FILE_CALLS(X) \
	X(OpenRF, cfm_tb_open_rf) \
	X(OpenDF, cfm_tb_open_df) \
	X(GetVInfo, cfm_tb_get_vinfo) \
	X(GetWDInfo, cfm_tb_get_wd_info_fields) \
	X(AllocContig, cfm_tb_alloc_contig) \
	X(UnmountVol, cfm_tb_unmount_vol) \
	X(Eject, cfm_tb_eject) \
	X(OpenRFPerm, cfm_tb_open_rf_perm)

/* The high-level calls whose first two parameters are vRefNum and dirID, and those whose first one is an FSSpec, whose first two fields these are.
   They are Darling's Carbon's, given the volume and the directory that a working directory reference number stands for. */
#define CFM_CLASSIC_DIR_CALLS(X) \
	X(FSMakeFSSpec) X(HOpen) X(HOpenDF) X(HOpenRF) X(HCreate) X(HDelete) \
	X(HRename) X(HGetFInfo) X(HSetFInfo) X(HSetFLock) X(HRstFLock) X(HOpenResFile) \
	X(HCreateResFile) X(DirCreate) X(CatMove)
#define CFM_CLASSIC_SPEC_CALLS(X) \
	X(FSpOpenDF) X(FSpOpenRF) X(FSpCreate) X(FSpDirCreate) X(FSpDelete) X(FSpGetFInfo) \
	X(FSpSetFInfo) X(FSpRename) X(FSpSetFLock) X(FSpRstFLock) X(FSpOpenResFile) X(FSpCreateResFile)

#define CFM_DECLARE_BOTH(name) CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Sync); CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Async);
#define CFM_DECLARE_ASYNC(name) CFM_TOOLBOX_ROUTINE(cfm_tb_##name##Async);
#define CFM_DECLARE_PLAIN(name) CFM_TOOLBOX_ROUTINE(cfm_tb_##name);
#define CFM_DECLARE_HIGH(name, fn) CFM_TOOLBOX_ROUTINE(fn);
CFM_CLASSIC_PB_FORMS(CFM_DECLARE_BOTH)
CFM_CLASSIC_PB_BOTH(CFM_DECLARE_BOTH)
CFM_CLASSIC_PB_ASYNC(CFM_DECLARE_ASYNC)
CFM_CLASSIC_PB_PLAIN(CFM_DECLARE_PLAIN)
CFM_CLASSIC_FILE_CALLS(CFM_DECLARE_HIGH)
CFM_CLASSIC_DIR_CALLS(CFM_DECLARE_PLAIN)
CFM_CLASSIC_SPEC_CALLS(CFM_DECLARE_PLAIN)
CFM_TOOLBOX_ROUTINE(cfm_tb_HSetVol);
CFM_TOOLBOX_ROUTINE(cfm_tb_PBOpenAsync);

#endif
