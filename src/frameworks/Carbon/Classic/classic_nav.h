/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Navigation Services for a CFM-68K program (tools/classic-gen/navigation-10.yaml, `native: classic_nav.h`): classic_nav_<name>(e, ...) serves
   each import, taking the guest's arguments, a pointer or procedure pointer as its guest address (uint32_t), read and written with classic_be.h
   only. Sources: Programming With Navigation Services 1.1 (Mac OS 8 Developer Documentation, Dev.CD Sep 1999), the records page for the
   68k sizes (NavReplyRecord 20 bytes, NavDialogOptions 1554) and the options flags page (default 0xE4); Darling's own Navigation.h for the
   sizes of Darling's records (rung 2), which are larger. The Standard File Package (classic_stdfile.c) shares the offsets and the late-bound
   Navigation calls below. */
#pragma once

#include <stdint.h>

#include "classic_glue.h"
#include "classic_late.h"

/* The structures of Navigation Services that are used, as Navigation.h lays them out (2-byte packing; Darling's sizes) and, where the 68k
   record is smaller, the 68k size (*_GUEST_SIZE). The offsets of the fields they share are equal. */
enum {
	NAVOPT_SIZE = 1570, NAVOPT_GUEST_SIZE = 1554, NAVOPT_VERSION = 0, NAVOPT_FLAGS = 2, NAVOPT_LOCATION = 6, NAVOPT_SAVEDNAME = 1034,
	NAVOPT_MESSAGE = 1290, NAVOPT_POPUP = 1550, NAVOPT_BUFFER = 1600,
	NAVREPLY_VERSION = 0, NAVREPLY_VALID = 2, NAVREPLY_REPLACING = 3, NAVREPLY_SELECTION = 6, NAVREPLY_SCRIPT = 14,
	NAVREPLY_TRANSLATION = 16, NAVREPLY_GUEST_SIZE = 20, NAVREPLY_SAVENAME = 24, NAVREPLY_SIZE = 256, NAVREPLY_BUFFER = 512,
	NAVINFO_ISFOLDER = 2, NAVINFO_CREATED = 4, NAVINFO_MODIFIED = 8, NAVINFO_DATASIZE = 16, NAVINFO_TYPE = 24,
	NAVINFO_CREATOR = 28, NAVINFO_FLAGS = 32,
	NAVTYPELIST_COUNT = 6, NAVTYPELIST_TYPES = 8, NAVTYPELIST_MAX = 64,   /* the most types a dialog is given (GUESS C144) */
	/* NavFileOrFolderInfo: Darling's 266 bytes and the 68k's 268 (Multiversal). The 12-byte head and the file half (to 56) are the same; the folder half
	   moves: two more Booleans (shareable, sharePoint, mounted, readable, writeable, a spare against Darling's shared, readable, writeable, a spare). */
	NAVINFO_SIZE = 266, NAVINFO_GUEST_SIZE = 268, NAVINFO_HEAD = 12, NAVINFO_FILE_END = 56,
	NAVINFO_READABLE = 13, NAVINFO_WRITEABLE = 14, NAVINFO_COUNT = 16, NAVINFO_DINFO = 20, NAVINFO_DXINFO = 36, NAVINFO_FTYPE = 52, NAVINFO_FCREATOR = 56,
	NAVINFO_GUEST_READABLE = 15, NAVINFO_GUEST_WRITEABLE = 16, NAVINFO_GUEST_COUNT = 18, NAVINFO_GUEST_DINFO = 22, NAVINFO_GUEST_DXINFO = 38,
	NAVINFO_GUEST_FTYPE = 54, NAVINFO_GUEST_FCREATOR = 58, NAVINFO_FINDER_INFO = 16,   /* DInfo and DXInfo are 16 bytes each */
	NAVCB_CONTEXT = 2,                /* NavCBRec.context, Darling's NavDialogRef, in the record the event procedure is given */
	NAVCB_START = 2, NAVCB_TERMINATE = 3, NAVCB_ACCEPT = 9, NAVCB_CANCEL = 10, NAVCB_USER_ACTION = 12,
	NAVUSER_CANCEL = 1, NAVUSER_OPEN = 2, NAVUSER_SAVEAS = 3, NAVUSER_CHOOSE = 4,   /* NavUserAction */
	NAVOPT_FLAGS_1_0 = 0x0FFF,        /* the dialog option flags of Navigation Services 1.x: the bits above are Carbon-era (Navigation.h) */
	NAVOPT_DEFAULT_FLAGS = 0xE4,      /* kNavDefaultNavDlogOptions as the options page prints it (Darling's is 0x93E4) */
};

#ifdef CLASSIC_LATE_BIND
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
CLASSIC_LATE(int16_t, NavGetFile, (const void *location, void *reply, const void *options, void *event, void *preview, void *filter,
	void *types, void *user_data), (location, reply, options, event, preview, filter, types, user_data))
CLASSIC_LATE(int16_t, NavPutFile, (const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator,
	void *user_data), (location, reply, options, event, type, creator, user_data))
CLASSIC_LATE(int16_t, NavChooseFile, (const void *location, void *reply, const void *options, void *event, void *preview, void *filter,
	void *types, void *user_data), (location, reply, options, event, preview, filter, types, user_data))
CLASSIC_LATE(int16_t, NavChooseFolder, (const void *location, void *reply, const void *options, void *event, void *filter, void *user_data),
	(location, reply, options, event, filter, user_data))
CLASSIC_LATE(int16_t, NavDisposeReply, (void *reply), (reply))
CLASSIC_LATE(int32_t, NavCompleteSave, (const void *reply, uint32_t translate), (reply, translate))
CLASSIC_LATE(int16_t, NavGetDefaultDialogOptions, (void *options), (options))
CLASSIC_LATE(uint32_t, NavDialogGetUserAction, (void *dialog), (dialog))
#pragma GCC diagnostic pop
#endif

/* The 68k options (NAVOPT_GUEST_SIZE bytes) into a zeroed Darling-sized record: flags above the 1.x ones are dropped, popupExtension is NULL. */
void classic_nav_options_in(uint8_t *darling, const uint8_t *guest);
/* The documented prefix of a Darling reply (NAVREPLY_GUEST_SIZE bytes, version 0, fileTranslation 0) into the guest's record, and Darling's
   own fields (saveFileName) released at once; the selection's storage is handed over, to be disposed by NavDisposeReply. */
void classic_nav_reply_out(uint8_t *guest, uint8_t *darling);

int16_t classic_nav_NavGetDefaultDialogOptions(const struct classic_glue_env *e, uint32_t options);
/* NavPutFile(defaultLocation, reply, options, eventProc, fileType, fileCreator, callBackUD): the 68k options copied in, the 20-byte reply copied out
   (also on an error: userCanceledErr, and unimpErr when no panel can be shown, GUESS C138), the event procedure called through a context on this call's
   stack (the Pascal frame: selector, NavCBRec pointer, the program's callBackUD) with kNavCBUserAction turned into kNavCBAccept or kNavCBCancel. */
int16_t classic_nav_NavPutFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t type,
	uint32_t creator, uint32_t user_data);
/* NavGetFile, NavChooseFile (the preview procedure is accepted and never called, GUESS C135) and NavChooseFolder: as NavPutFile, and the object filter
   is called through the same kind of context with a 268-byte NavFileOrFolderInfo built from Darling's 266 (classic_nav_info_out) and its filterMode as a
   long; a type list is copied into a native handle of at most NAVTYPELIST_MAX types. */
int16_t classic_nav_NavGetFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t preview,
	uint32_t filter, uint32_t types, uint32_t user_data);
int16_t classic_nav_NavChooseFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event,
	uint32_t preview, uint32_t filter, uint32_t types, uint32_t user_data);
int16_t classic_nav_NavChooseFolder(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t filter,
	uint32_t user_data);
/* Darling's NavFileOrFolderInfo (NAVINFO_SIZE bytes) into the 68k's (NAVINFO_GUEST_SIZE, written whole): the file half as it is, the folder half moved,
   readable and writeable kept, the other Booleans false (GUESS C145). */
void classic_nav_info_out(uint8_t *guest, const uint8_t *darling);
int16_t classic_nav_NavDisposeReply(const struct classic_glue_env *e, uint32_t reply);
/* NavCompleteSave(reply, howToTranslate): Darling's routine is given a zeroed Darling-sized reply holding the 68k record's bytes up to fileTranslation
   (which is left NIL) and the program's long as it is. Darling takes the reply const, so nothing is copied back. */
int16_t classic_nav_NavCompleteSave(const struct classic_glue_env *e, uint32_t reply, uint32_t translate);
int16_t classic_nav_NavLoad(const struct classic_glue_env *e);
int16_t classic_nav_NavUnload(const struct classic_glue_env *e);
uint32_t classic_nav_NavLibraryVersion(const struct classic_glue_env *e);
uint8_t classic_nav_NavServicesCanRun(const struct classic_glue_env *e);
