/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The check of classic_nav.h's sizes against Darling's own Navigation.h: it compiles only if Darling's records are the size the constants say
   (nothing in it runs). Compiled into LaunchCFMApp's build as classic_nav_check, like the generated check of the glue. */
/* Navigation.h declares what classic_nav.h declares late bound, so the late-bound lines are left out here. */
#undef CLASSIC_LATE_BIND
#include <NavigationServices/Navigation.h>

#include "classic_nav.h"

_Static_assert(sizeof(NavReplyRecord) == NAVREPLY_SIZE, "NavReplyRecord is not the size classic_nav.h says");
_Static_assert(sizeof(NavDialogOptions) == NAVOPT_SIZE, "NavDialogOptions is not the size classic_nav.h says");
_Static_assert(__builtin_offsetof(NavReplyRecord, validRecord) == NAVREPLY_VALID, "NavReplyRecord.validRecord");
_Static_assert(__builtin_offsetof(NavReplyRecord, replacing) == NAVREPLY_REPLACING, "NavReplyRecord.replacing");
_Static_assert(__builtin_offsetof(NavReplyRecord, selection) == NAVREPLY_SELECTION, "NavReplyRecord.selection");
_Static_assert(__builtin_offsetof(NavReplyRecord, keyScript) == NAVREPLY_SCRIPT, "NavReplyRecord.keyScript");
_Static_assert(__builtin_offsetof(NavReplyRecord, fileTranslation) == NAVREPLY_TRANSLATION, "NavReplyRecord.fileTranslation");
_Static_assert(__builtin_offsetof(NavReplyRecord, saveFileName) == NAVREPLY_SAVENAME, "NavReplyRecord.saveFileName");
_Static_assert(__builtin_offsetof(NavDialogOptions, dialogOptionFlags) == NAVOPT_FLAGS, "NavDialogOptions.dialogOptionFlags");
_Static_assert(__builtin_offsetof(NavDialogOptions, location) == NAVOPT_LOCATION, "NavDialogOptions.location");
_Static_assert(__builtin_offsetof(NavDialogOptions, savedFileName) == NAVOPT_SAVEDNAME, "NavDialogOptions.savedFileName");
_Static_assert(__builtin_offsetof(NavDialogOptions, message) == NAVOPT_MESSAGE, "NavDialogOptions.message");
_Static_assert(__builtin_offsetof(NavDialogOptions, popupExtension) == NAVOPT_POPUP, "NavDialogOptions.popupExtension");
_Static_assert(__builtin_offsetof(NavDialogOptions, reserved) == NAVOPT_GUEST_SIZE, "the 16 bytes Darling adds follow the 68k record");
_Static_assert(__builtin_offsetof(NavCBRec, context) == NAVCB_CONTEXT, "NavCBRec.context");
_Static_assert(kNavCBUserAction == NAVCB_USER_ACTION && kNavCBCancel == NAVCB_CANCEL && kNavCBAccept == NAVCB_ACCEPT, "the event messages");
_Static_assert(kNavUserActionCancel == NAVUSER_CANCEL && kNavUserActionOpen == NAVUSER_OPEN && kNavUserActionSaveAs == NAVUSER_SAVEAS
	&& kNavUserActionChoose == NAVUSER_CHOOSE, "the user actions");
_Static_assert(sizeof(NavFileOrFolderInfo) == NAVINFO_SIZE, "NavFileOrFolderInfo is not the size classic_nav.h says");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, isFolder) == NAVINFO_ISFOLDER, "NavFileOrFolderInfo.isFolder");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.fileInfo.finderXInfo) + sizeof(FXInfo) == NAVINFO_FILE_END,
	"the file half of NavFileOrFolderInfo ends where classic_nav.h says");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.readable) == NAVINFO_READABLE, "folderInfo.readable");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.writeable) == NAVINFO_WRITEABLE, "folderInfo.writeable");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.numberOfFiles) == NAVINFO_COUNT, "folderInfo.numberOfFiles");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.finderDInfo) == NAVINFO_DINFO, "folderInfo.finderDInfo");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.finderDXInfo) == NAVINFO_DXINFO, "folderInfo.finderDXInfo");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.folderType) == NAVINFO_FTYPE, "folderInfo.folderType");
_Static_assert(__builtin_offsetof(NavFileOrFolderInfo, fileAndFolder.folderInfo.folderCreator) == NAVINFO_FCREATOR, "folderInfo.folderCreator");
_Static_assert(sizeof(DInfo) == NAVINFO_FINDER_INFO && sizeof(DXInfo) == NAVINFO_FINDER_INFO, "DInfo and DXInfo are 16 bytes");
_Static_assert(__builtin_offsetof(NavTypeList, osTypeCount) == NAVTYPELIST_COUNT && __builtin_offsetof(NavTypeList, osType) == NAVTYPELIST_TYPES,
	"NavTypeList");
