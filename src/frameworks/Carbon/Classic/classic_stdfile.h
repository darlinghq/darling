/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Standard File Package of a classic application (Inside Macintosh volume I, "The Standard File Package"; volume IV and VI, the
   System 7 additions; Inside Macintosh: Files, "Standard File Package"): SFGetFile, SFPutFile, SFPGetFile, SFPPutFile,
   StandardGetFile, StandardPutFile, CustomGetFile and CustomPutFile. The dialog is Navigation Services' (NavGetFile and NavPutFile
   of Carbon's NavigationServices, which show the file panel of the window system), as the Standard File dialog of a later System is
   the Navigation Services one: this layer turns the package's records into the arguments of that dialog and its reply into
   the package's records.

   - SFReply (74 bytes) and StandardFileReply (88 bytes) are laid out as the 68K records of the books (2-byte packing), in the
     guest's byte order. The vRefNum of an SFReply is a working directory reference number of the classic layer's table
     (classic_toolbox.h), whose directory is the one holding the file; SFSaveDisk and CurDirStore are left on that directory.
   - The file filter is called for each file the dialog offers, with a CInfoPBRec in guest memory; its result TRUE hides the
     file (Navigation Services' object filter, which the panel's delegate runs), after the type list: numTypes -1 offers every
     type, numTypes of 0 or more offers the files of the first numTypes types (the files that Navigation Services' type list
     matches).
   - A call that gives a dialog hook, a modal filter or a dialog ID gets a Dialog Manager dialog (the built-in one, or the program's DLOG),
     run with ModalDialog: the hook is called with the dialog and each item hit, and the item it returns is acted on (GUESS SF1). A call
     with none of them keeps Navigation Services' panel, which needs no Dialog Manager items.
   The functions take native procedure pointers: the thunks of classic_callback.h (68K routines) and, for a PowerPC program,
   the reverse thunks of its procedure pointers. A user who cancels, or a dialog that cannot be shown, gives good = FALSE
   with the rest of the record zero. */
#ifndef CLASSIC_STDFILE_H
#define CLASSIC_STDFILE_H

#include <stdint.h>

/* StandardGetFile(fileFilter, numTypes, typeList, *reply); the type list is the address of 4 OSTypes (SFTypeList) */
void classic_sf_StandardGetFile(void *filter, int16_t num_types, void *type_list, void *reply);
/* StandardPutFile(prompt, defaultName, *reply) */
void classic_sf_StandardPutFile(void *prompt, void *default_name, void *reply);
/* SFGetFile(where, prompt, fileFilter, numTypes, typeList, dlgHook, *reply) */
void classic_sf_SFGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply);
/* SFPutFile(where, prompt, origName, dlgHook, *reply) */
void classic_sf_SFPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply);
/* SFPGetFile(where, prompt, fileFilter, numTypes, typeList, dlgHook, *reply, dialogID, filterProc): the dialog ID and the
   modal filter procedure make it a Dialog Manager dialog (GUESS SF2) */
void classic_sf_SFPGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply,
	int16_t dialog_id, void *modal_filter);
/* SFPPutFile(where, prompt, origName, dlgHook, *reply, dialogID, filterProc) */
void classic_sf_SFPPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply, int16_t dialog_id, void *modal_filter);
/* CustomGetFile(fileFilter, numTypes, typeList, *reply, dlgID, where, dlgHook, filterProc, activeList, activateProc, yourDataPtr):
   the filter and the hook take yourDataPtr as their last argument. The custom dialog, its modal filter and its activate procedure
   make it a Dialog Manager dialog (GUESS SF2) */
void classic_sf_CustomGetFile(void *filter, int16_t num_types, void *type_list, void *reply, int16_t dialog_id, uint32_t where,
	void *hook, void *modal_filter, void *active_list, void *activate, void *your_data);
/* CustomPutFile(prompt, defaultName, *reply, dlgID, where, dlgHook, filterProc, activeList, activateProc, yourDataPtr) */
void classic_sf_CustomPutFile(void *prompt, void *default_name, void *reply, int16_t dialog_id, uint32_t where, void *hook,
	void *modal_filter, void *active_list, void *activate, void *your_data);

#endif
