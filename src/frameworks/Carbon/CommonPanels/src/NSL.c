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
#include <HIToolbox/Dialogs.h>
#include <CoreFoundation/CoreFoundation.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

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

typedef struct PickerEvent {
	NSLEventUPP proc;
	void* context;
} PickerEvent;

static Boolean forwardEvent(DialogRef dialog, EventRecord* event, DialogItemIndex* item)
{
	PickerEvent* callback = (PickerEvent*) (intptr_t) GetWRefCon(GetDialogWindow(dialog));
	if (callback && callback->proc && event->what != nullEvent && !IsDialogEvent(event))
		InvokeNSLEventUPP(event, callback->context, callback->proc);
	return false;
}

static void appendDialogItem(UInt8** next, Rect bounds, UInt8 type, ConstStringPtr text)
{
	UInt8* item = *next;
	memset(item, 0, 4);
	const SInt16 coordinates[] = { bounds.top, bounds.left, bounds.bottom, bounds.right };
	for (unsigned i = 0; i < 4; ++i) {
		item[4 + 2 * i] = (UInt16) coordinates[i] >> 8;
		item[5 + 2 * i] = (UInt16) coordinates[i] & 0xff;
	}
	item[12] = type;
	item[13] = text[0];
	memcpy(item + 14, text + 1, text[0]);
	*next = item + 14 + ((text[0] + 1) & ~1);
}

static Boolean allowsScheme(const char* list, const char* scheme, UInt16 length)
{
	if (!list || !*list)
		return true;
	for (const char* start = list; *start; ) {
		size_t token = strcspn(start, ",");
		if (token == length && strncasecmp(start, scheme, length) == 0)
			return true;
		start += token;
		if (*start)
			++start;
	}
	return false;
}

OSStatus NSLStandardGetURL(NSLDialogOptions* dialogOptions, NSLEventUPP eventProc, void* eventProcContextPtr,
	NSLURLFilterUPP filterProc, char* serviceTypeList, char** userSelectedURL)
{
	if (!userSelectedURL)
		return kNSLErrNullPtrError;
	*userSelectedURL = NULL;
	NSLDialogOptions defaults;
	if (!dialogOptions) {
		NSLGetDefaultDialogOptions(&defaults);
		dialogOptions = &defaults;
	}
	if (dialogOptions->dialogOptionFlags & kNSLNoURLTEField)
		return kNSLNoPluginsFound;

	// Use a regular Carbon dialog for manual entry while discovery has no plug-ins.
	const UInt8 title[] = "\020Network Services";
	const UInt8 intro[] = "\014Enter a URL:";
	const UInt8 connect[] = "\007Connect";
	const UInt8 cancel[] = "\006Cancel";
	const UInt8 empty[] = { 0 };
	UInt8 list[2 + 4 * (14 + 256)] = { 0, 3 };
	UInt8* end = list + 2;
	appendDialogItem(&end, (Rect) { 97, 273, 119, 359 }, kButtonDialogItem,
		dialogOptions->actionButtonLabel[0] ? dialogOptions->actionButtonLabel : connect);
	appendDialogItem(&end, (Rect) { 97, 181, 119, 267 }, kButtonDialogItem,
		dialogOptions->cancelButtonLabel[0] ? dialogOptions->cancelButtonLabel : cancel);
	appendDialogItem(&end, (Rect) { 50, 16, 75, 359 }, kEditTextDialogItem, empty);
	appendDialogItem(&end, (Rect) { 15, 16, 42, 359 }, kStaticTextDialogItem | itemDisable,
		dialogOptions->message[0] ? dialogOptions->message : intro);
	Handle items;
	OSStatus status = PtrToHand(list, &items, end - list);
	if (status != noErr)
		return status;

	PickerEvent callback = { eventProc, eventProcContextPtr };
	DialogRef dialog = NewDialog(NULL, &(Rect) { 100, 100, 231, 475 },
		dialogOptions->windowTitle[0] ? dialogOptions->windowTitle : title, true, movableDBoxProc,
		(WindowRef) -1, false, (SInt32) (intptr_t) &callback, items);
	if (!dialog) {
		DisposeHandle(items);
		return kNSLUILibraryNotAvailable;
	}

	SetDialogDefaultItem(dialog, 1);
	SetDialogCancelItem(dialog, 2);
	SelectDialogItemText(dialog, 3, 0, 32767);
	Handle text = NULL;
	GetDialogItem(dialog, 3, NULL, &text, NULL);
	ModalFilterUPP filter = NewModalFilterUPP(forwardEvent);
	status = userCanceledErr;
	while (text) {
		DialogItemIndex item = 0;
		ModalDialog(filter, &item);
		if (item != 1)
			break;
		Str255 value = { 0 };
		GetDialogItemText(text, value);
		char url[256] = { 0 };
		memcpy(url, value + 1, value[0]);
		url[value[0]] = '\0';
		char* scheme;
		UInt16 length;
		// GUESS: Apply the service list and the URL filter to manual entries.
		if (NSLGetServiceFromURL(url, &scheme, &length) != noErr ||
			!allowsScheme(serviceTypeList, scheme, length) || !url[length + 1] ||
			(filterProc && !InvokeNSLURLFilterUPP(url, value, filterProc))) {
			SelectDialogItemText(dialog, 3, 0, 32767);
			continue;
		}
		url[sizeof(url) - 1] = 0;
		*userSelectedURL = strdup(url);
		status = *userSelectedURL ? noErr : memFullErr;
		break;
	}
	DisposeModalFilterUPP(filter);
	DisposeDialog(dialog);
	return status;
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
	if (!url || !userFriendlyName)
		return kNSLErrNullPtrError;
	char* scheme;
	UInt16 schemeLength;
	OSStatus status = NSLGetServiceFromURL((char*) url, &scheme, &schemeLength);
	if (status != noErr || !url[schemeLength + 1])
		return kNSLBadURLSyntax;
	if (!*userFriendlyName || strpbrk(userFriendlyName, "/:"))
		return bdNamErr;

	FSRef folder;
	status = FSFindFolder(kUserDomain, folderSelectorType, false, &folder);
	if (status != noErr)
		return status;
	UInt8 directory[PATH_MAX];
	status = FSRefMakePath(&folder, directory, sizeof(directory));
	if (status != noErr)
		return status;

	CFStringRef string = CFStringCreateWithCString(NULL, url, kCFStringEncodingUTF8);
	if (!string)
		return kNSLBadURLSyntax;
	const void* key = CFSTR("URL");
	const void* value = string;
	CFDictionaryRef location = CFDictionaryCreate(NULL, &key, &value, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(string);
	if (!location)
		return memFullErr;
	// GUESS: Save an internet location as an XML .webloc with a URL key.
	CFDataRef data = CFPropertyListCreateXMLData(NULL, location);
	CFRelease(location);
	if (!data)
		return memFullErr;

	char path[PATH_MAX];
	int length = snprintf(path, sizeof(path), "%s/%s.webloc", (const char*) directory, userFriendlyName);
	if (length < 0 || (size_t) length >= sizeof(path)) {
		CFRelease(data);
		return bdNamErr;
	}
	int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
	if (fd < 0) {
		CFRelease(data);
		return errno == EEXIST ? dupFNErr : permErr;
	}
	const UInt8* bytes = CFDataGetBytePtr(data);
	CFIndex left = CFDataGetLength(data);
	while (left) {
		ssize_t written = write(fd, bytes, left);
		if (written < 0 && errno == EINTR)
			continue;
		if (written <= 0) {
			status = ioErr;
			break;
		}
		bytes += written;
		left -= written;
	}
	if (close(fd) < 0)
		status = ioErr;
	if (status != noErr)
		unlink(path);
	CFRelease(data);
	return status;
}

#endif
