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

#include <CommonPanels/NSL.h>

#if !__LP64__
#include <CarbonCore/MixedModeCallable.h>
#include <stdlib.h>
#include <string.h>

NSLURLFilterUPP NewNSLURLFilterUPP(NSLURLFilterProcPtr userRoutine) { return userRoutine; }
NSLEventUPP NewNSLEventUPP(NSLEventProcPtr userRoutine) { return userRoutine; }
void DisposeNSLURLFilterUPP(NSLURLFilterUPP userUPP) {}
void DisposeNSLEventUPP(NSLEventUPP userUPP) {}

Boolean InvokeNSLURLFilterUPP(char* url, Str255 displayString, NSLURLFilterUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(url, displayString);
}

void InvokeNSLEventUPP(EventRecord* newEvent, void* userContext, NSLEventUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(newEvent, userContext);
}

OSStatus NSLStandardGetURL(NSLDialogOptions* dialogOptions, NSLEventUPP eventProc, void* eventProcContextPtr,
	NSLURLFilterUPP filterProc, char* serviceTypeList, char** userSelectedURL)
{
	if (!userSelectedURL)
		return kNSLErrNullPtrError;
	*userSelectedURL = NULL;
	// Darling has no Network Services Location browser.
	return kNSLUILibraryNotAvailable;
}

OSStatus NSLGetDefaultDialogOptions(NSLDialogOptions* dialogOptions)
{
	if (!dialogOptions)
		return kNSLErrNullPtrError;
	// GUESS: Blank strings select the browser's defaults, and version zero is the first record format.
	memset(dialogOptions, 0, sizeof(*dialogOptions));
	dialogOptions->dialogOptionFlags = kNSLDefaultNSLDlogOptions;
	return noErr;
}

char* NSLFreeURL(char* url)
{
	free(url);
	return NULL;
}

OSErr NSLSaveURLAliasToFolder(OSType folderSelectorType, const char* url, const char* userFriendlyName)
{
	// Writing Network Services Location URL aliases is unavailable.
	return url ? kNSLNotImplementedYet : kNSLErrNullPtrError;
}

#endif
