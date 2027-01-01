/* Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _CommonPanels_NSL_H_
#define _CommonPanels_NSL_H_

#include <OSServices/NSLCore.h>
#include <HIToolbox/Events.h>

#if !__LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 NSLDialogOptionFlags;
enum {
	kNSLDefaultNSLDlogOptions = 0,
	kNSLNoURLTEField = 1,
	kNSLAddServiceTypes = 2,
	kNSLClientHandlesRecents = 4,
};

#pragma options align=mac68k
typedef struct NSLDialogOptions {
	UInt16 version;
	NSLDialogOptionFlags dialogOptionFlags;
	Str255 windowTitle;
	Str255 actionButtonLabel;
	Str255 cancelButtonLabel;
	Str255 message;
} NSLDialogOptions;
#pragma options align=reset

typedef Boolean (*NSLURLFilterProcPtr)(char* url, Str255 displayString);
typedef void (*NSLEventProcPtr)(EventRecord* newEvent, void* userContext);
typedef NSLURLFilterProcPtr NSLURLFilterUPP;
typedef NSLEventProcPtr NSLEventUPP;

NSLURLFilterUPP NewNSLURLFilterUPP(NSLURLFilterProcPtr userRoutine);
NSLEventUPP NewNSLEventUPP(NSLEventProcPtr userRoutine);
void DisposeNSLURLFilterUPP(NSLURLFilterUPP userUPP);
void DisposeNSLEventUPP(NSLEventUPP userUPP);
Boolean InvokeNSLURLFilterUPP(char* url, Str255 displayString, NSLURLFilterUPP userUPP);
void InvokeNSLEventUPP(EventRecord* newEvent, void* userContext, NSLEventUPP userUPP);
OSStatus NSLStandardGetURL(NSLDialogOptions* dialogOptions, NSLEventUPP eventProc, void* eventProcContextPtr,
	NSLURLFilterUPP filterProc, char* serviceTypeList, char** userSelectedURL);
OSStatus NSLGetDefaultDialogOptions(NSLDialogOptions* dialogOptions);
char* NSLFreeURL(char* url);
OSErr NSLSaveURLAliasToFolder(OSType folderSelectorType, const char* url, const char* userFriendlyName);

#ifdef __cplusplus
}
#endif
#endif

#endif
