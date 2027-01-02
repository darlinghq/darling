/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Navigation Services: the dialogs that ask for a file or folder, and whether to save changes.
//
// A Navigation Services dialog is shown by the Cocoa file panel (the questions about unsaved changes by an alert), which is how the framework is layered on
// macOS: the Carbon framework does not link the application framework, it loads it when a dialog
// is first run. A dialog that is application or system modal runs inside NavDialogRun(). A modeless or window
// modal one is shown from the event loop of the application (it is run as the program's next event is handled) and
// NavDialogRun() returns at once. The panel is not attached to a parent window as a sheet, and takes the place of the
// program's windows while it is open. When the user is done, the event procedure gets the user action and then the
// termination, and the reply holds what was chosen. The dialogs of the first API run to the end in the call.
//
// The program's own controls (the custom area: kNavCBCustomize, then NavCustomControl with kNavCtlAddControlList or
// kNavCtlAddControl) live in a dialog of the Dialog Manager that is never shown, and the panel shows an accessory view
// with a Cocoa view of each of them. A choice made in the view is put into the control and the event procedure
// gets the mouse-down on it (kNavCBEvent), as if it had been made in the control. The panel has no preview, so preview
// procedures are not called.

#ifndef __LP64__

#import <Foundation/Foundation.h>
#include <NavigationServices/Navigation.h>
#include <CoreServices/CoreServices.h>
#include <CarbonCore/MixedModeCallable.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/Dialogs.h>
#include <HIToolbox/MacWindows.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <stdlib.h>
#include <string.h>
#include "darling-ustring.h"

// What of the file panel is used. The class is looked up by name once the application framework is loaded
@interface NSObject (NavigationServicesFilePanel)
+ (id) sharedApplication;
+ (id) savePanel;
- (void) setNameFieldStringValue: (NSString*) name;
- (void) setExtensionHidden: (BOOL) hidden;
- (BOOL) isExtensionHidden;
- (void) setCanSelectHiddenExtension: (BOOL) enabled;
- (BOOL) canSelectHiddenExtension;
- (void) setMessage: (NSString*) message;
- (void) setPrompt: (NSString*) prompt;
- (void) setCanCreateDirectories: (BOOL) flag;
// Darling's AppKit: whether the save panel asks before it takes a name that is in use
- (void) _setConfirmsReplacement: (BOOL) flag;
- (NSInteger) runModal;
- (NSURL*) URL;
@end

@interface NSObject (NavigationServicesAlert)
- (void) setMessageText: (NSString*) text;
- (void) setInformativeText: (NSString*) text;
- (id) addButtonWithTitle: (NSString*) title;
- (void) setKeyEquivalent: (NSString*) key;
@end

// What of the views of the custom area is used
@interface NSObject (NavigationServicesViews)
- (id) initWithFrame: (NSRect) frame;
- (id) initWithFrame: (NSRect) frame pullsDown: (BOOL) flag;
- (void) addSubview: (id) view;
- (void) removeFromSuperview;
- (void) setTarget: (id) target;
- (void) setAction: (SEL) action;
- (void) setTag: (NSInteger) tag;
- (NSInteger) tag;
- (void) setTitle: (NSString*) title;
- (void) setState: (NSInteger) state;
- (void) setEnabled: (BOOL) flag;
- (void) setHidden: (BOOL) flag;
- (void) setButtonType: (NSUInteger) type;
- (void) setBezelStyle: (NSUInteger) style;
- (NSRect) frameForAlignmentRect: (NSRect) rect;
- (void) setFrame: (NSRect) frame;
- (void) setStringValue: (NSString*) value;
- (void) setEditable: (BOOL) flag;
- (void) setSelectable: (BOOL) flag;
- (void) setBezeled: (BOOL) flag;
- (void) setBordered: (BOOL) flag;
- (void) setDrawsBackground: (BOOL) flag;
- (void) addItemWithTitle: (NSString*) title;
- (void) removeAllItems;
- (void) selectItemAtIndex: (NSInteger) index;
- (NSInteger) indexOfSelectedItem;
- (NSInteger) numberOfItems;
- (id) menu;
- (id) lastItem;
- (void) setAccessoryView: (id) view;
- (void) setAccessoryViewDisclosed: (BOOL) flag;
- (NSString*) nameFieldStringValue;
@end

@interface NSObject (NavigationServicesOpenPanel)
+ (id) openPanel;
- (void) setAllowsMultipleSelection: (BOOL) flag;
- (void) setCanChooseFiles: (BOOL) flag;
- (void) setCanChooseDirectories: (BOOL) flag;
- (void) setResolvesAliases: (BOOL) flag;
- (void) setDirectoryURL: (NSURL*) url;
- (void) setDelegate: (id) delegate;
- (NSArray*) URLs;
@end

// The responses of NSModalResponseOK and of the first three buttons of an alert
enum { kPanelOK = 1, kAlertFirstButton = 1000, kAlertSecondButton = 1001, kAlertThirdButton = 1002 };

enum
{
	kNavPutFileKind,
	kNavGetFileKind,
	kNavChooseFolderKind,
	kNavChooseVolumeKind,
	kNavChooseObjectKind,
	kNavNewFolderKind,
	kNavAskSaveChangesKind,
	kNavAskDiscardChangesKind,
	kNavAskReviewDocumentsKind
};

struct __NavDialog
{
	int kind;
	NavEventUPP eventProc;
	void* clientData;
	NavUserAction userAction;
	Boolean running;
	Boolean saveFileExtensionHidden;
	Boolean disposed;	// NavDialogDispose() was called while the dialog was in use: it is freed when that ends
	Boolean onStack;	// a dialog of the first API: its structure belongs to the call that runs it
	int useCount;
	OSType fileType, fileCreator;
	CFStringRef saveFileName;
	CFStringRef windowTitle, message, actionButtonLabel, cancelButtonLabel, clientName;
	NavDialogOptionFlags optionFlags;
	WindowModality modality;
	NavTypeListHandle typeList;	// owned unless onStack
	CFArrayRef typeIdentifiers;
	NavObjectFilterUPP filterProc;
	DescType itemType;	// typeFSRef for the dialogs, typeFSS for the first API
	NavAskSaveChangesAction saveAction;
	ItemCount documentCount;
	NSURL* directory;	// the folder that the panel begins with, owned
	OSStatus error;	// what a call of the first API answers
	NavReplyRecord reply;
	DialogRef custom;	// the hidden dialog of the custom area, NULL for none
	Rect customRect;
	id customView;	// NavigationCustomArea, while the panel is up
	id panel;	// the panel, while it is up
};

OSStatus NavGetDefaultDialogCreationOptions(NavDialogCreationOptions* outOptions)
{
	if (!outOptions)
		return paramErr;
	memset(outOptions, 0, sizeof(*outOptions));
	outOptions->version = kNavDialogCreationOptionsVersion;
	outOptions->optionFlags = kNavDefaultNavDlogOptions;
	outOptions->location.h = -1;
	outOptions->location.v = -1;
	outOptions->modality = kWindowModalityNone;
	return noErr;
}

static CFStringRef copyOrNull(CFStringRef string)
{
	return string ? CFStringCreateCopy(NULL, string) : NULL;
}

static OSStatus createDialog(int kind, const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	void* inClientData, NavDialogRef* outDialog)
{
	if (!outDialog)
		return paramErr;
	*outDialog = NULL;

	struct __NavDialog* dialog = calloc(1, sizeof(*dialog));

	if (!dialog)
		return memFullErr;
	dialog->kind = kind;
	dialog->eventProc = inEventProc;
	dialog->clientData = inClientData;
	dialog->itemType = typeFSRef;
	dialog->optionFlags = kNavDefaultNavDlogOptions;
	dialog->modality = kWindowModalityNone;
	if (inOptions)
	{
		dialog->optionFlags = inOptions->optionFlags;
		dialog->modality = inOptions->modality;
		dialog->saveFileName = copyOrNull(inOptions->saveFileName);
		dialog->windowTitle = copyOrNull(inOptions->windowTitle);
		dialog->message = copyOrNull(inOptions->message);
		dialog->actionButtonLabel = copyOrNull(inOptions->actionButtonLabel);
		dialog->cancelButtonLabel = copyOrNull(inOptions->cancelButtonLabel);
		dialog->clientName = copyOrNull(inOptions->clientName);
	}
	*outDialog = dialog;
	return noErr;
}

OSStatus NavCreatePutFileDialog(const NavDialogCreationOptions* inOptions, OSType inFileType, OSType inFileCreator,
	NavEventUPP inEventProc, void* inClientData, NavDialogRef* outDialog)
{
	OSStatus err = createDialog(kNavPutFileKind, inOptions, inEventProc, inClientData, outDialog);

	if (err == noErr)
	{
		(*outDialog)->fileType = inFileType;
		(*outDialog)->fileCreator = inFileCreator;
	}
	return err;
}

// The program may dispose of its type list as soon as the dialog is made
OSStatus NavCreateGetFileDialog(const NavDialogCreationOptions* inOptions, NavTypeListHandle inTypeList,
	NavEventUPP inEventProc, NavPreviewUPP inPreviewProc, NavObjectFilterUPP inFilterProc, void* inClientData,
	NavDialogRef* outDialog)
{
	OSStatus err = createDialog(kNavGetFileKind, inOptions, inEventProc, inClientData, outDialog);

	if (err != noErr)
		return err;
	(*outDialog)->filterProc = inFilterProc;
	if (inTypeList)
	{
		Handle copy = (Handle) inTypeList;

		if (HandToHand(&copy) != noErr)
		{
			NavDialogDispose(*outDialog);
			*outDialog = NULL;
			return memFullErr;
		}
		(*outDialog)->typeList = (NavTypeListHandle) copy;
	}
	return noErr;
}

OSStatus NavCreateChooseFileDialog(const NavDialogCreationOptions* inOptions, NavTypeListHandle inTypeList,
	NavEventUPP inEventProc, NavPreviewUPP inPreviewProc, NavObjectFilterUPP inFilterProc, void* inClientData,
	NavDialogRef* outDialog)
{
	return NavCreateGetFileDialog(inOptions, inTypeList, inEventProc, inPreviewProc, inFilterProc, inClientData, outDialog);
}

static OSStatus createChooser(int kind, const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	NavObjectFilterUPP inFilterProc, void* inClientData, NavDialogRef* outDialog)
{
	OSStatus err = createDialog(kind, inOptions, inEventProc, inClientData, outDialog);

	if (err == noErr)
		(*outDialog)->filterProc = inFilterProc;
	return err;
}

OSStatus NavCreateChooseFolderDialog(const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	NavObjectFilterUPP inFilterProc, void* inClientData, NavDialogRef* outDialog)
{
	return createChooser(kNavChooseFolderKind, inOptions, inEventProc, inFilterProc, inClientData, outDialog);
}

OSStatus NavCreateChooseVolumeDialog(const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	NavObjectFilterUPP inFilterProc, void* inClientData, NavDialogRef* outDialog)
{
	return createChooser(kNavChooseVolumeKind, inOptions, inEventProc, inFilterProc, inClientData, outDialog);
}

OSStatus NavCreateChooseObjectDialog(const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	NavPreviewUPP inPreviewProc, NavObjectFilterUPP inFilterProc, void* inClientData, NavDialogRef* outDialog)
{
	return createChooser(kNavChooseObjectKind, inOptions, inEventProc, inFilterProc, inClientData, outDialog);
}

OSStatus NavCreateNewFolderDialog(const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	void* inClientData, NavDialogRef* outDialog)
{
	return createDialog(kNavNewFolderKind, inOptions, inEventProc, inClientData, outDialog);
}

OSStatus NavCreateAskSaveChangesDialog(const NavDialogCreationOptions* inOptions, NavAskSaveChangesAction inAction,
	NavEventUPP inEventProc, void* inClientData, NavDialogRef* outDialog)
{
	OSStatus err = createDialog(kNavAskSaveChangesKind, inOptions, inEventProc, inClientData, outDialog);

	if (err == noErr)
		(*outDialog)->saveAction = inAction;
	return err;
}

OSStatus NavCreateAskDiscardChangesDialog(const NavDialogCreationOptions* inOptions, NavEventUPP inEventProc,
	void* inClientData, NavDialogRef* outDialog)
{
	return createDialog(kNavAskDiscardChangesKind, inOptions, inEventProc, inClientData, outDialog);
}

OSStatus NavCreateAskReviewDocumentsDialog(const NavDialogCreationOptions* inOptions, ItemCount inDocumentCount,
	NavEventUPP inEventProc, void* inClientData, NavDialogRef* outDialog)
{
	OSStatus err = createDialog(kNavAskReviewDocumentsKind, inOptions, inEventProc, inClientData, outDialog);

	if (err == noErr)
		(*outDialog)->documentCount = inDocumentCount;
	return err;
}

// The dialog whose event procedure is being called (per thread: NavCustomControl is valid only from the procedure)
static __thread NavDialogRef g_inCallback;

static void sendEventRecord(NavDialogRef dialog, NavEventCallbackMessage message, EventRecord* event, SInt16 itemHit)
{
	NavCBRec parameters;
	NavDialogRef outer = g_inCallback;

	if (!dialog->eventProc)
		return;
	memset(&parameters, 0, sizeof(parameters));
	parameters.version = 0;
	parameters.context = dialog;
	parameters.customRect = dialog->customRect;
	parameters.eventData.eventDataParms.event = event;
	parameters.eventData.itemHit = itemHit;
	GrafPtr port = NULL;
	if (dialog->custom)
	{
		parameters.window = GetDialogWindow(dialog->custom);
		GetPort(&port);
		SetPortDialogPort(dialog->custom);
	}
	g_inCallback = dialog;
	(*_MixedModeCallableProc(dialog->eventProc))(message, &parameters, dialog->clientData);
	g_inCallback = outer;
	if (message == kNavCBCustomize)
		dialog->customRect = parameters.customRect;
	if (port)
		SetPort(port);
}

static void sendEvent(NavDialogRef dialog, NavEventCallbackMessage message)
{
	sendEventRecord(dialog, message, NULL, 0);
}

static BOOL resolveDefaultLocation(const AEDesc* location, NSURL** url);

static void setDirectory(NavDialogRef dialog, NSURL* directory)
{
	[directory retain];
	[dialog->directory release];
	dialog->directory = directory;
}

// The controls of the custom area are added to its dialog, and the name field and the folder are the panel's. The other
// messages that would drive the file browser cannot be carried out.
OSErr NavCustomControl(NavDialogRef dialog, NavCustomControlMessage selector, void* parms)
{
	if (!dialog || dialog != g_inCallback)
		return kNavWrongDialogStateErr;
	if (selector < kNavCtlShowDesktop || selector > kNavCtlTerminate)
		return kNavInvalidCustomControlMessageErr;
	switch (selector)
	{
		case kNavCtlAddControlList:
			if (!dialog->custom || !parms)
				break;
			AppendDITL(dialog->custom, (Handle) parms, overlayDITL);
			return noErr;
		case kNavCtlAddControl:
		{
			ControlRef root = NULL;
			ControlRef control = (ControlRef) parms;

			if (!dialog->custom || !control || GetRootControl(GetDialogWindow(dialog->custom), &root) != noErr)
				break;
			// a control made in the dialog's window is already in it
			if (GetControlOwner(control) != GetDialogWindow(dialog->custom) && EmbedControl(control, root) != noErr)
				break;
			return noErr;
		}
		case kNavCtlGetFirstControlID:
			// the number of items before the program's own: the program adds its item numbers to it
			if (!dialog->custom || !parms)
				break;
			*(UInt16*) parms = 0;
			return noErr;
		case kNavCtlSetLocation:
		{
			// a program sends it when the dialog starts, since the later API has no other way to name the first folder
			NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
			NSURL* directory = nil;
			BOOL found = resolveDefaultLocation((const AEDesc*) parms, &directory);

			if (found)
			{
				setDirectory(dialog, directory);
				[dialog->panel setDirectoryURL: directory];
			}
			[pool drain];
			if (!found)
				break;
			return noErr;
		}
		case kNavCtlGetEditFileName:
		case kNavCtlSetEditFileName:
		{
			StringPtr name = (StringPtr) parms;

			if (!parms || !dialog->panel || dialog->kind != kNavPutFileKind)
				break;
			if (selector == kNavCtlSetEditFileName)
			{
				CFStringRef string = CFStringCreateWithPascalString(NULL, name, kCFStringEncodingMacRoman);

				[dialog->panel setNameFieldStringValue: (NSString*) string];
				CFRelease(string);
			}
			else if (!CFStringGetPascalString((CFStringRef) [dialog->panel nameFieldStringValue], name, 256, kCFStringEncodingMacRoman))
				break;
			return noErr;
		}
		default:
			break;
	}
	return kNavCustomControlMessageFailedErr;
}

static void clearReply(NavDialogRef dialog)
{
	AEDisposeDesc(&dialog->reply.selection);
	if (dialog->reply.saveFileName)
		CFRelease(dialog->reply.saveFileName);
	memset(&dialog->reply, 0, sizeof(dialog->reply));
}

// The reply for the file the user chose to save as: the folder it is in, and its name
static BOOL makeSaveReply(NavDialogRef dialog, NSURL* url)
{
	NSString* path = [url path];
	NSString* folder = [path stringByDeletingLastPathComponent];
	FSRef folderRef;
	AEDescList list;

	if (!path || FSPathMakeRef((const UInt8*) [folder fileSystemRepresentation], &folderRef, NULL) != noErr)
		return NO;
	if (AECreateList(NULL, 0, false, &list) != noErr)
		return NO;
	if (AEPutPtr(&list, 1, typeFSRef, &folderRef, sizeof(folderRef)) != noErr)
	{
		AEDisposeDesc(&list);
		return NO;
	}
	clearReply(dialog);
	dialog->reply.version = kNavReplyRecordVersion;
	dialog->reply.validRecord = true;
	// the panel asked the user before it took a name that is in use, so a file of that name is replaced
	dialog->reply.saveFileExtensionHidden = dialog->saveFileExtensionHidden;
	dialog->reply.replacing = [[NSFileManager defaultManager] fileExistsAtPath: path];
	dialog->reply.selection = list;
	dialog->reply.saveFileName = (CFStringRef) [[[path lastPathComponent] stringByReplacingOccurrencesOfString: @":" withString: @"/"] retain];
	return YES;
}

OSErr NavDisposeReply(NavReplyRecord* reply)
{
	if (!reply)
		return paramErr;
	AEDisposeDesc(&reply->selection);
	if (reply->saveFileName)
		CFRelease(reply->saveFileName);
	reply->saveFileName = NULL;
	reply->validRecord = false;
	return noErr;
}

OSStatus NavCompleteSave(const NavReplyRecord* reply, NavTranslationOptions howToTranslate)
{
	if (!reply)
		return paramErr;
	return noErr;
}

// ---- The first Navigation Services API: dialogs that return when the user is done ----------------------------------

OSErr NavGetDefaultDialogOptions(NavDialogOptions* dialogOptions)
{
	if (!dialogOptions)
		return paramErr;
	memset(dialogOptions, 0, sizeof(*dialogOptions));
	dialogOptions->version = kNavDialogOptionsVersion;
	dialogOptions->dialogOptionFlags = kNavDefaultNavDlogOptions;
	dialogOptions->location.h = -1;
	dialogOptions->location.v = -1;
	return noErr;
}

Boolean NavServicesAvailable(void)
{
	return true;
}

// The version of the library as a NumVersion word: 3.1.0, final, the value Mac OS X 10.14.4 answers (observed by calling it).
UInt32 NavLibraryVersion(void)
{
	return 0x03108000;
}

Boolean NavServicesCanRun(void)
{
	return true;
}

OSErr NavLoad(void)
{
	return noErr;
}

OSErr NavUnload(void)
{
	return noErr;
}

static NSString* stringOfPascal(ConstStr255Param string)
{
	if (!string || !string[0])
		return nil;
	return [(NSString*) CFStringCreateWithPascalString(NULL, string, kCFStringEncodingMacRoman) autorelease];
}

// The Finder type of a file: the first four bytes of its Finder information
static OSType finderTypeOfFile(const char* path)
{
	unsigned char info[32];

	if (getxattr(path, "com.apple.FinderInfo", info, sizeof(info), 0, 0) < 4)
		return 0;
	return ((OSType) info[0] << 24) | (info[1] << 16) | (info[2] << 8) | info[3];
}

static BOOL makeSpecOfPath(NSString* path, FSSpec* spec);
static BOOL offeredByObjectFilter(NSURL* url, BOOL directory, NavObjectFilterUPP filter, void* userData, DescType itemType);

// Which files of a chooser are offered: those of the types of the list. A file is of a type when its Finder type is
// the type or its file name extension is one of that type's (as the type conforms to the Uniform Type
// Identifier made from the OS type). A list that holds '????' or no types offers every file; folders are always
// offered so that the user can look into them.
//
// The object filter of the call (NavObjectFilterUPP) decides next: it is called with the file or folder (a file
// specification) and what Navigation Services knows of it, and the item is offered when it answers true. The panel
// offers the items the delegate enables, so an item the filter refuses cannot be chosen. An item whose name has no
// file specification (a name of more than 31 characters, which the first API cannot name) is not offered when there is
// an object filter, as the filter could not be shown it.
@interface NavigationTypeFilter : NSObject
{
	NSMutableArray* types;
	BOOL anyType;
	NavObjectFilterUPP objectFilter;
	void* objectFilterData;
	DescType objectType;
	NSArray* identifiers;
}
- (id) initWithDialog: (struct __NavDialog*) dialog;
@end

@implementation NavigationTypeFilter

- (id) initWithDialog: (struct __NavDialog*) dialog
{
	if ((self = [super init]))
	{
		NavTypeListHandle list = dialog->kind == kNavGetFileKind ? dialog->typeList : NULL;

		objectFilter = dialog->filterProc;
		objectFilterData = dialog->clientData;
		objectType = dialog->itemType;
		if (dialog->typeIdentifiers && CFArrayGetCount(dialog->typeIdentifiers) > 0)
			identifiers = [(NSArray*) dialog->typeIdentifiers retain];
		types = [[NSMutableArray alloc] init];
		anyType = !list || !*list || (**list).osTypeCount <= 0;
		for (int i = 0; !anyType && i < (**list).osTypeCount; i++)
		{
			OSType type = (**list).osType[i];

			if (type == '????')
				anyType = YES;
			[types addObject: [NSNumber numberWithUnsignedInt: type]];
		}
	}
	return self;
}

- (void) dealloc
{
	[types release];
	[identifiers release];
	[super dealloc];
}

- (BOOL) fileAtPath: (const char*) path hasType: (OSType) type
{
	CFStringRef extension;
	CFStringRef extensionUTI, typeUTI;
	char tag[5] = { (char) (type >> 24), (char) (type >> 16), (char) (type >> 8), (char) type, 0 };
	BOOL matches = NO;
	const char* dot = strrchr(path, '.');

	if (finderTypeOfFile(path) == type)
		return YES;
	if (!dot || dot[1] == 0)
		return NO;
	extension = CFStringCreateWithCString(NULL, dot + 1, kCFStringEncodingUTF8);
	extensionUTI = extension ? UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, extension, NULL) : NULL;
	CFStringRef tagString = CFStringCreateWithCString(NULL, tag, kCFStringEncodingMacRoman);
	typeUTI = tagString ? UTTypeCreatePreferredIdentifierForTag(kUTTagClassOSType, tagString, NULL) : NULL;
	if (extensionUTI && typeUTI)
		matches = UTTypeConformsTo(extensionUTI, typeUTI);
	if (typeUTI)
		CFRelease(typeUTI);
	if (tagString)
		CFRelease(tagString);
	if (extensionUTI)
		CFRelease(extensionUTI);
	if (extension)
		CFRelease(extension);
	return matches;
}

// The identifiers of NavDialogSetFilterTypeIdentifiers() take the place of the type list
- (BOOL) identifiersAllowPath: (const char*) path
{
	const char* dot = strrchr(path, '.');
	CFStringRef extension = dot && dot[1] ? CFStringCreateWithCString(NULL, dot + 1, kCFStringEncodingUTF8) : NULL;
	CFStringRef type = extension ? UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, extension, NULL) : NULL;
	BOOL matches = NO;

	for (NSString* identifier in identifiers)
		if (UTTypeConformsTo(type ? type : CFSTR("public.data"), (CFStringRef) identifier))
			matches = YES;
	if (type)
		CFRelease(type);
	if (extension)
		CFRelease(extension);
	return matches;
}

- (BOOL) typeAllowsURL: (NSURL*) url isDirectory: (BOOL) directory
{
	const char* path = [url fileSystemRepresentation];

	if (!path || directory)
		return YES;
	if (identifiers)
		return [self identifiersAllowPath: path];
	if (anyType)
		return YES;
	for (NSNumber* type in types)
		if ([self fileAtPath: path hasType: [type unsignedIntValue]])
			return YES;
	return NO;
}

- (BOOL) panel: (id) sender shouldEnableURL: (NSURL*) url
{
	NSNumber* isDirectory = nil;
	BOOL directory;

	[url getResourceValue: &isDirectory forKey: NSURLIsDirectoryKey error: NULL];
	directory = [isDirectory boolValue];
	if (![self typeAllowsURL: url isDirectory: directory])
		return NO;
	return objectFilter ? offeredByObjectFilter(url, directory, objectFilter, objectFilterData, objectType) : YES;
}

@end

// The file specification of a path (of a file that need not exist: the folder and the name)
static BOOL makeSpecOfPath(NSString* path, FSSpec* spec)
{
	FSRef folderRef;
	FSCatalogInfo info;
	// the HFS name of the file: FSMakeFSSpec takes a colon for a separator of folders
	const char* name = [[[path lastPathComponent] stringByReplacingOccurrencesOfString: @":" withString: @"/"] fileSystemRepresentation];
	Str255 pascalName;
	OSErr err;

	if (!name || strlen(name) > 31)
		return NO;
	if (FSPathMakeRef((const UInt8*) [[path stringByDeletingLastPathComponent] fileSystemRepresentation], &folderRef, NULL) != noErr
		|| FSGetCatalogInfo(&folderRef, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) != noErr)
		return NO;
	pascalName[0] = (unsigned char) strlen(name);
	memcpy(pascalName + 1, name, pascalName[0]);
	err = FSMakeFSSpec(info.volume, (SInt32) info.nodeID, pascalName, spec);
	return err == noErr || err == fnfErr;
}

// The specification that the object filter gets for a folder: the folder's own directory ID as the parent and no name. The version
// of the information record that goes with it is 1. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), the filter of
// vd-upstream/mac-probes/pp598c/nav_filter_folders.c saw both for every folder of a listing. Test: tests/src/carbon_navigation_filter_items.c
static BOOL makeSpecOfFolder(NSString* path, FSSpec* spec)
{
	FSRef folderRef;
	FSCatalogInfo info;

	if (FSPathMakeRef((const UInt8*) [path fileSystemRepresentation], &folderRef, NULL) != noErr
		|| FSGetCatalogInfo(&folderRef, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) != noErr)
		return NO;
	memset(spec, 0, sizeof(*spec));
	spec->vRefNum = info.volume;
	spec->parID = (SInt32) info.nodeID;
	spec->name[0] = 0;
	return YES;
}

// Seconds from 1904 to 1970, which Macintosh dates count from
enum { kSecondsFrom1904To1970 = 2082844800U };

static UInt32 macDateOfTime(time_t seconds)
{
	return seconds > 0 ? (UInt32) (seconds + kSecondsFrom1904To1970) : 0;
}

// Asks the object filter about a file or folder, with a specification of it and what is known of it
static BOOL offeredByObjectFilter(NSURL* url, BOOL directory, NavObjectFilterUPP filter, void* userData, DescType itemType)
{
	NavFileOrFolderInfo info;
	AEDesc item;
	FSSpec spec;
	FSRef ref;
	struct stat st;
	const char* path = [url fileSystemRepresentation];
	unsigned char finderInfo[32];
	BOOL offered;

	if (!path || stat(path, &st) != 0)
		return NO;
	if (itemType == typeFSRef)
	{
		if (FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr)
			return NO;
	}
	else if (!(directory ? makeSpecOfFolder([url path], &spec) : makeSpecOfPath([url path], &spec)))
		return NO;
	memset(&info, 0, sizeof(info));
	info.version = 1;
	info.isFolder = directory;
	info.visible = [[[url path] lastPathComponent] hasPrefix: @"."] ? false : true;
	info.creationDate = macDateOfTime(st.st_birthtimespec.tv_sec ? st.st_birthtimespec.tv_sec : st.st_ctime);
	info.modificationDate = macDateOfTime(st.st_mtime);
	if (directory)
	{
		info.fileAndFolder.folderInfo.writeable = (st.st_mode & S_IWUSR) != 0;
		info.fileAndFolder.folderInfo.readable = (st.st_mode & S_IRUSR) != 0;
	}
	else
	{
		info.fileAndFolder.fileInfo.locked = (st.st_mode & S_IWUSR) == 0;
		info.fileAndFolder.fileInfo.dataSize = (UInt32) st.st_size;
		if (getxattr(path, "com.apple.FinderInfo", finderInfo, sizeof(finderInfo), 0, 0) >= 10)
		{
			// the Finder information is big-endian whatever the byte order of the host
			info.fileAndFolder.fileInfo.finderInfo.fdType = ((OSType) finderInfo[0] << 24) | (finderInfo[1] << 16) | (finderInfo[2] << 8) | finderInfo[3];
			info.fileAndFolder.fileInfo.finderInfo.fdCreator = ((OSType) finderInfo[4] << 24) | (finderInfo[5] << 16) | (finderInfo[6] << 8) | finderInfo[7];
			info.fileAndFolder.fileInfo.finderInfo.fdFlags = (UInt16) ((finderInfo[8] << 8) | finderInfo[9]);
		}
	}
	if (AECreateDesc(itemType, itemType == typeFSRef ? (const void*) &ref : (const void*) &spec,
		itemType == typeFSRef ? sizeof(ref) : sizeof(spec), &item) != noErr)
		return NO;
	offered = (*_MixedModeCallableProc(filter))(&item, &info, userData, kNavFilteringBrowserList) != 0;
	AEDisposeDesc(&item);
	return offered;
}

// The reply for the items that the user chose: a list of file references or specifications
static BOOL fillReply(NavReplyRecord* reply, NSArray* urls, DescType itemType, Boolean volumes, Boolean replacing, NSString* saveName)
{
	AEDescList list;

	if (AECreateList(NULL, 0, false, &list) != noErr)
		return NO;
	for (NSURL* url in urls)
	{
		FSRef ref;
		FSSpec spec;
		OSErr err = fnfErr;

		if (volumes)
		{
			// the volume that holds the folder that was chosen in the panel
			FSCatalogInfo info;
			FSRef chosen;

			if (FSPathMakeRef((const UInt8*) [url fileSystemRepresentation], &chosen, NULL) == noErr
				&& FSGetCatalogInfo(&chosen, kFSCatInfoVolume, &info, NULL, NULL, NULL) == noErr
				&& FSGetVolumeInfo(info.volume, 0, NULL, kFSVolInfoNone, NULL, NULL, &ref) == noErr
				&& (itemType == typeFSRef || FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL) == noErr))
				err = noErr;
		}
		else if (itemType == typeFSRef)
			err = FSPathMakeRef((const UInt8*) [url fileSystemRepresentation], &ref, NULL);
		else if (makeSpecOfPath([url path], &spec))
			err = noErr;
		if (err == noErr)
			err = itemType == typeFSRef ? AEPutPtr(&list, 0, typeFSRef, &ref, sizeof(ref))
				: AEPutPtr(&list, 0, typeFSS, &spec, sizeof(spec));
		if (err != noErr)
		{
			AEDisposeDesc(&list);
			return NO;
		}
	}
	AEDisposeDesc(&reply->selection);
	memset(reply, 0, sizeof(*reply));
	reply->version = kNavReplyRecordVersion;
	reply->validRecord = true;
	reply->replacing = replacing;
	reply->selection = list;
	reply->saveFileName = saveName ? (CFStringRef) [saveName retain] : NULL;
	return YES;
}

static BOOL resolveDefaultLocation(const AEDesc* location, NSURL** url)
{
	FSRef ref;
	AEDesc coerced;
	UInt8 path[1024];

	*url = nil;
	if (!location || location->descriptorType == typeNull)
		return NO;
	if (AECoerceDesc(location, typeFSRef, &coerced) != noErr)
		return NO;
	if (AEGetDescData(&coerced, &ref, sizeof(ref)) == noErr && FSRefMakePath(&ref, path, sizeof(path)) == noErr)
		*url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: (const char*) path]];
	AEDisposeDesc(&coerced);
	return *url != nil;
}

// The panel class, once the application framework is loaded (it is not linked: see the top of the file)
static BOOL appKitLoaded;
static pthread_once_t appKitOnce = PTHREAD_ONCE_INIT;

static void loadAppKit(void)
{
	appKitLoaded = dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_LAZY | RTLD_GLOBAL) != NULL;
}

static Class appKitClass(NSString* name)
{
	pthread_once(&appKitOnce, loadAppKit);
	return appKitLoaded ? NSClassFromString(name) : Nil;
}

static Class filePanelClass(void)
{
	return appKitClass(@"NSSavePanel");
}

// ---- The custom area -------------------------------------------------------------------------------------------------

enum { kMaxCustomControls = 64 };

// The view of the custom area in the panel: one Cocoa view for each control of the hidden dialog
@interface NavigationCustomArea : NSObject
{
	struct __NavDialog* dialog;
	id container;
	int count;
	ControlRef controls[kMaxCustomControls];
	id views[kMaxCustomControls];
}
- (id) initWithDialog: (struct __NavDialog*) theDialog;
- (id) view;
- (void) update;
- (void) controlUsed: (id) sender;
@end

static void collectControls(ControlRef parent, ControlRef* list, int* count)
{
	UInt16 children = 0;

	if (CountSubControls(parent, &children) != noErr)
		return;
	for (UInt16 i = 1; i <= children && *count < kMaxCustomControls; i++)
	{
		ControlRef child = NULL;

		if (GetIndexedSubControl(parent, i, &child) != noErr)
			continue;
		list[(*count)++] = child;
		collectControls(child, list, count);
	}
}

static int customControls(struct __NavDialog* dialog, ControlRef* list)
{
	ControlRef root = NULL;
	int count = 0;

	if (dialog->custom && GetRootControl(GetDialogWindow(dialog->custom), &root) == noErr)
		collectControls(root, list, &count);
	return count;
}

static OSType kindOfControl(ControlRef control)
{
	ControlKind kind = { 0, 0 };

	return GetControlKind(control, &kind) == noErr ? kind.kind : 0;
}

static NSString* titleOfControl(ControlRef control)
{
	CFStringRef title = NULL;

	if (CopyControlTitleAsCFString(control, &title) != noErr || !title)
		return @"";
	return [(NSString*) title autorelease];
}

@implementation NavigationCustomArea

// The area is as large as the program asked for, and holds all of its controls
- (NSSize) areaSize
{
	CGFloat width = dialog->customRect.right - dialog->customRect.left;
	CGFloat height = dialog->customRect.bottom - dialog->customRect.top;

	for (int i = 0; i < count; i++)
	{
		Rect bounds;

		GetControlBounds(controls[i], &bounds);
		if (IsControlVisible(controls[i]))
		{
			width = MAX(width, bounds.right);
			height = MAX(height, bounds.bottom);
		}
	}
	return NSMakeSize(width, height);
}

- (id) makeViewOf: (ControlRef) control frame: (NSRect) frame
{
	OSType kind = kindOfControl(control);
	id view = nil;

	if (kind == kControlKindPopupButton)
	{
		view = [[appKitClass(@"NSPopUpButton") alloc] initWithFrame: frame pullsDown: NO];
		[view setTarget: self];
		[view setAction: @selector(controlUsed:)];
	}
	else if (kind == kControlKindPushButton || kind == kControlKindCheckBox || kind == kControlKindRadioButton)
	{
		view = [[appKitClass(@"NSButton") alloc] initWithFrame: frame];
		// NSMomentaryPushInButton, NSSwitchButton, NSRadioButton; NSRoundedBezelStyle
		[view setButtonType: kind == kControlKindPushButton ? 7 : (kind == kControlKindCheckBox ? 3 : 4)];
		if (kind == kControlKindPushButton)
		{
			[view setBezelStyle: 1];
			// a Carbon button's rectangle is the button as seen; the Cocoa button draws its bezel inside its frame
			[view setFrame: [view frameForAlignmentRect: frame]];
		}
		[view setTarget: self];
		[view setAction: @selector(controlUsed:)];
	}
	else if (kind == kControlKindStaticText || kind == kControlKindEditText || kind == kControlKindEditUnicodeText)
	{
		BOOL editable = kind != kControlKindStaticText;

		view = [[appKitClass(@"NSTextField") alloc] initWithFrame: frame];
		[view setEditable: editable];
		[view setSelectable: editable];
		[view setBezeled: editable];
		[view setBordered: editable];
		[view setDrawsBackground: editable];
		if (editable)
		{
			[view setTarget: self];
			[view setAction: @selector(controlUsed:)];
		}
	}
	return [view autorelease];
}

- (void) showControl: (int) index
{
	ControlRef control = controls[index];
	id view = views[index];
	OSType kind = kindOfControl(control);

	if (!view)
		return;
	[view setHidden: !IsControlVisible(control)];
	if (kind != kControlKindStaticText)
		[view setEnabled: IsControlEnabled(control)];
	if (kind == kControlKindPopupButton)
	{
		MenuRef menu = GetControlPopupMenuHandle(control);

		[view removeAllItems];
		for (int i = 1; menu && i <= CountMenuItems(menu); i++)
		{
			CFStringRef text = NULL;

			// added to the menu itself: a pop-up button would move an item of the same title
			CopyMenuItemTextAsCFString(menu, i, &text);
			[view addItemWithTitle: [NSString stringWithFormat: DARLING_USTR("\u2063%d"), i]];
			[[view lastItem] setTitle: text ? (NSString*) text : @""];
			if (text)
				CFRelease(text);
		}
		[view selectItemAtIndex: GetControl32BitValue(control) - 1];
	}
	else if (kind == kControlKindPushButton || kind == kControlKindCheckBox || kind == kControlKindRadioButton)
	{
		[view setTitle: titleOfControl(control)];
		if (kind != kControlKindPushButton)
			[view setState: GetControl32BitValue(control) != 0];
	}
	else
	{
		CFStringRef text = NULL;
		ResType tag = kind == kControlKindStaticText ? kControlStaticTextCFStringTag : kControlEditTextCFStringTag;

		if (GetControlData(control, kControlEntireControl, tag, sizeof(text), &text, NULL) == noErr && text)
		{
			[view setStringValue: (NSString*) text];
			CFRelease(text);
		}
		else
			[view setStringValue: titleOfControl(control)];
	}
}

- (void) update
{
	ControlRef list[kMaxCustomControls];
	int newCount = customControls(dialog, list);

	if (newCount != count || memcmp(list, controls, newCount * sizeof(ControlRef)) != 0)
	{
		for (int i = 0; i < count; i++)
		{
			[views[i] removeFromSuperview];
			views[i] = nil;
		}
		count = newCount;
		memcpy(controls, list, count * sizeof(ControlRef));

		CGFloat height = [self areaSize].height;

		for (int i = 0; i < count; i++)
		{
			Rect bounds;

			GetControlBounds(controls[i], &bounds);
			// the view's coordinates start at the bottom
			views[i] = [self makeViewOf: controls[i] frame: NSMakeRect(bounds.left, height - bounds.bottom,
				bounds.right - bounds.left, bounds.bottom - bounds.top)];
			[views[i] setTag: i];
			if (views[i])
				[container addSubview: views[i]];
		}
	}
	for (int i = 0; i < count; i++)
		[self showControl: i];
}

- (id) initWithDialog: (struct __NavDialog*) theDialog
{
	if ((self = [super init]))
	{
		dialog = theDialog;

		ControlRef list[kMaxCustomControls];
		count = customControls(dialog, list);
		memcpy(controls, list, count * sizeof(ControlRef));

		NSSize size = [self areaSize];

		count = 0;	// -update makes the views
		container = [[appKitClass(@"NSView") alloc] initWithFrame: NSMakeRect(0, 0, size.width, size.height)];
		[self update];
	}
	return self;
}

- (id) view
{
	return container;
}

- (void) dealloc
{
	[container release];
	[super dealloc];
}

- (void) controlUsed: (id) sender
{
	int index = (int) [sender tag];

	if (index < 0 || index >= count || views[index] != sender)
		return;

	ControlRef control = controls[index];
	OSType kind = kindOfControl(control);
	Rect bounds, content;
	EventRecord event = { mouseDown, 0, TickCount(), { 0, 0 }, 0 };
	SInt16 item = 0;

	if (kind == kControlKindPopupButton)
		SetControl32BitValue(control, (SInt32) [sender indexOfSelectedItem] + 1);
	else if (kind == kControlKindEditText || kind == kControlKindEditUnicodeText)
	{
		CFStringRef text = (CFStringRef) [sender stringValue];

		SetControlData(control, kControlEntireControl, kControlEditTextCFStringTag, sizeof(text), &text);
	}
	// Check boxes and radio buttons keep their value: the program sets it, as for a click in a dialog
	GetControlBounds(control, &bounds);
	GetWindowBounds(GetDialogWindow(dialog->custom), kWindowContentRgn, &content);
	event.where.h = content.left + (bounds.left + bounds.right) / 2;
	event.where.v = content.top + (bounds.top + bounds.bottom) / 2;
	for (DialogItemIndex i = 1; i <= CountDITL(dialog->custom); i++)
	{
		ControlRef itemControl = NULL;

		if (GetDialogItemAsControl(dialog->custom, i, &itemControl) == noErr && itemControl == control)
			item = i;
	}
	// The program may close the dialog from the procedure
	[self retain];
	sendEventRecord(dialog, kNavCBEvent, &event, item);
	[self update];
	[self release];
}

@end

// The custom area: the program says how large it is (kNavCBCustomize) before the dialog starts
static void makeCustomArea(struct __NavDialog* dialog)
{
	Rect bounds = { 50, 50, 450, 650 };
	Handle items;

	if (!dialog->eventProc || dialog->kind >= kNavAskSaveChangesKind || !appKitClass(@"NSView"))
		return;
	[NSClassFromString(@"NSApplication") sharedApplication];
	items = NewHandle(sizeof(SInt16));
	if (!items)
		return;
	**(SInt16**) items = -1;	// a dialog item list of no items
	dialog->custom = NewColorDialog(NULL, &bounds, (ConstStr255Param) "\0", false, plainDBox, (WindowRef) -1, false, 0, items);
	if (!dialog->custom)
		return;
	// the program and the toolbox agree on the size when the procedure leaves it as it is
	for (int i = 0; i < 4; i++)
	{
		Rect before = dialog->customRect;

		sendEvent(dialog, kNavCBCustomize);
		if (dialog->disposed || memcmp(&before, &dialog->customRect, sizeof(before)) == 0)
			break;
	}
	if (!dialog->disposed && (dialog->customRect.right > dialog->customRect.left || dialog->customRect.bottom > dialog->customRect.top))
		sendEvent(dialog, kNavCBAdjustRect);
}

static void disposeCustomArea(struct __NavDialog* dialog)
{
	if (dialog->custom)
		DisposeDialog(dialog->custom);
	dialog->custom = NULL;
	memset(&dialog->customRect, 0, sizeof(dialog->customRect));
}

// The dialogs that ask for a file, folder, volume or name
static void performPanel(struct __NavDialog* dialog)
{
	BOOL save = dialog->kind == kNavPutFileKind || dialog->kind == kNavNewFolderKind;
	Class panelClass = appKitClass(save ? @"NSSavePanel" : @"NSOpenPanel");
	id panel;

	if (!panelClass)
	{
		dialog->error = unimpErr;
		return;
	}
	[NSClassFromString(@"NSApplication") sharedApplication];
	panel = save ? [panelClass savePanel] : [panelClass openPanel];
	if (!save)
	{
		BOOL files = dialog->kind == kNavGetFileKind || dialog->kind == kNavChooseObjectKind;

		[panel setCanChooseFiles: files];
		[panel setCanChooseDirectories: dialog->kind != kNavGetFileKind];
		[panel setAllowsMultipleSelection: (dialog->optionFlags & kNavAllowMultipleFiles) != 0 && dialog->kind == kNavGetFileKind];
		[panel setResolvesAliases: (dialog->optionFlags & kNavDontResolveAliases) == 0];
		if (dialog->kind == kNavGetFileKind || dialog->filterProc)
			[panel setDelegate: [[[NavigationTypeFilter alloc] initWithDialog: dialog] autorelease]];
		if (dialog->kind == kNavChooseVolumeKind)
			[panel setDirectoryURL: [NSURL fileURLWithPath: @"/Volumes"]];
	}
	else
	{
		if (dialog->saveFileName)
			[panel setNameFieldStringValue: (NSString*) dialog->saveFileName];
		else if (dialog->kind == kNavNewFolderKind)
			[panel setNameFieldStringValue: @"untitled folder"];
		[panel setCanCreateDirectories: YES];
		if (dialog->kind == kNavPutFileKind && [panel respondsToSelector: @selector(setExtensionHidden:)])
		{
			[panel setCanSelectHiddenExtension: YES];
			[panel setExtensionHidden: dialog->saveFileExtensionHidden];
		}
		// a new folder cannot replace anything: making it fails with dupFNErr
		if ([panel respondsToSelector: @selector(_setConfirmsReplacement:)])
			[panel _setConfirmsReplacement: dialog->kind == kNavPutFileKind
				&& (dialog->optionFlags & kNavDontConfirmReplacement) == 0];
	}
	if (dialog->directory)
		[panel setDirectoryURL: dialog->directory];
	if (dialog->message)
		[panel setMessage: (NSString*) dialog->message];
	if (dialog->actionButtonLabel)
		[panel setPrompt: (NSString*) dialog->actionButtonLabel];
	if (dialog->windowTitle && [panel respondsToSelector: @selector(setTitle:)])
		[panel performSelector: @selector(setTitle:) withObject: (NSString*) dialog->windowTitle];

	ControlRef controls[kMaxCustomControls];

	dialog->panel = panel;
	if (customControls(dialog, controls) > 0)
	{
		dialog->customView = [[[NavigationCustomArea alloc] initWithDialog: dialog] autorelease];
		[panel setAccessoryView: [dialog->customView view]];
		if (!save && [panel respondsToSelector: @selector(setAccessoryViewDisclosed:)])
			[panel setAccessoryViewDisclosed: YES];
	}

	NSInteger chosen = [panel runModal];
	if (dialog->kind == kNavPutFileKind && [panel respondsToSelector: @selector(canSelectHiddenExtension)] &&
		[panel canSelectHiddenExtension])
		dialog->saveFileExtensionHidden = [panel isExtensionHidden];

	// the panel object is reused by the next dialog
	if (dialog->customView)
		[panel setAccessoryView: nil];
	dialog->customView = nil;
	dialog->panel = nil;
	if (chosen != kPanelOK)
		return;

	NSURL* url = save ? [panel URL] : nil;

	// the HFS name of the file: a colon in the BSD name is a slash there
	NSString* name = [[[url path] lastPathComponent] stringByReplacingOccurrencesOfString: @":" withString: @"/"];

	if (dialog->kind == kNavPutFileKind)
	{
		Boolean replacing = [[NSFileManager defaultManager] fileExistsAtPath: [url path]];

		if (dialog->itemType == typeFSRef ? !makeSaveReply(dialog, url)
			: !fillReply(&dialog->reply, [NSArray arrayWithObject: url], typeFSS, false, replacing, name))
		{
			dialog->error = fnfErr;
			return;
		}
		if (dialog->saveFileName)
			CFRelease(dialog->saveFileName);
		dialog->saveFileName = (CFStringRef) [name retain];
		dialog->reply.saveFileExtensionHidden = dialog->saveFileExtensionHidden;
		dialog->userAction = kNavUserActionSaveAs;
	}
	else
	{
		NSArray* urls = save ? [NSArray arrayWithObject: url] : [panel URLs];

		if (dialog->kind == kNavNewFolderKind && mkdir([url fileSystemRepresentation], 0777) != 0)
		{
			dialog->error = errno == EEXIST ? dupFNErr : ioErr;
			return;
		}
		if (!fillReply(&dialog->reply, urls, dialog->itemType, dialog->kind == kNavChooseVolumeKind, false, nil))
		{
			dialog->error = fnfErr;
			return;
		}
		dialog->userAction = dialog->kind == kNavGetFileKind ? kNavUserActionOpen
			: (dialog->kind == kNavNewFolderKind ? kNavUserActionNewFolder : kNavUserActionChoose);
	}
	dialog->error = noErr;
}

// The questions about unsaved documents
static void performAlert(struct __NavDialog* dialog)
{
	Class alertClass = appKitClass(@"NSAlert");
	NSString* action = (NSString*) dialog->actionButtonLabel;
	NSString* cancel = dialog->cancelButtonLabel ? (NSString*) dialog->cancelButtonLabel : @"Cancel";
	NSString* text;
	NSString* detail = nil;
	NSString* third = nil;
	NavUserAction first, last = kNavUserActionNone;
	id alert;
	NSInteger response;

	if (!alertClass)
	{
		dialog->error = unimpErr;
		return;
	}
	if (dialog->kind == kNavAskSaveChangesKind)
	{
		NSString* before = dialog->saveAction == kNavSaveChangesQuittingApplication ? @"quitting"
			: (dialog->saveAction == kNavSaveChangesClosingDocument ? @"closing" : nil);
		NSString* document = dialog->saveFileName
			? [NSString stringWithFormat: DARLING_USTR("the document \u201c%@\u201d"), (NSString*) dialog->saveFileName] : @"this document";

		text = [NSString stringWithFormat: @"Do you want to save the changes to %@%@?", document,
			before ? [@" before " stringByAppendingString: before] : @""];
		detail = DARLING_USTR("Your changes will be lost if you don\u2019t save them.");
		if (!action)
			action = @"Save";
		first = kNavUserActionSaveChanges;
		third = DARLING_USTR("Don\u2019t Save");
		last = kNavUserActionDontSaveChanges;
	}
	else if (dialog->kind == kNavAskDiscardChangesKind)
	{
		text = dialog->saveFileName
			? [NSString stringWithFormat: DARLING_USTR("Discard the changes to \u201c%@\u201d?"), (NSString*) dialog->saveFileName]
			: @"Discard your changes?";
		if (!action)
			action = @"Discard Changes";
		first = kNavUserActionDiscardChanges;
	}
	else
	{
		text = [NSString stringWithFormat: @"You have %lu documents with unsaved changes. Do you want to review them?",
			(unsigned long) dialog->documentCount];
		if (!action)
			action = DARLING_USTR("Review Changes\u2026");
		first = kNavUserActionReviewDocuments;
		third = @"Discard Changes";
		last = kNavUserActionDiscardDocuments;
	}
	if (dialog->message)
		text = (NSString*) dialog->message;

	[NSClassFromString(@"NSApplication") sharedApplication];
	alert = [[[alertClass alloc] init] autorelease];
	[alert setMessageText: text];
	if (detail)
		[alert setInformativeText: detail];
	[alert addButtonWithTitle: action];
	[[alert addButtonWithTitle: cancel] setKeyEquivalent: @"\033"];
	if (third)
		[alert addButtonWithTitle: third];
	response = [alert runModal];
	if (response == kAlertFirstButton)
		dialog->userAction = first;
	else if (response == kAlertThirdButton)
		dialog->userAction = last;
	dialog->error = dialog->userAction == kNavUserActionCancel ? userCanceledErr : noErr;
}

static void destroyDialog(NavDialogRef dialog)
{
	clearReply(dialog);
	setDirectory(dialog, nil);
	if (dialog->saveFileName)
		CFRelease(dialog->saveFileName);
	if (dialog->windowTitle)
		CFRelease(dialog->windowTitle);
	if (dialog->message)
		CFRelease(dialog->message);
	if (dialog->actionButtonLabel)
		CFRelease(dialog->actionButtonLabel);
	if (dialog->cancelButtonLabel)
		CFRelease(dialog->cancelButtonLabel);
	if (dialog->clientName)
		CFRelease(dialog->clientName);
	if (dialog->typeIdentifiers)
		CFRelease(dialog->typeIdentifiers);
	if (dialog->typeList)
		DisposeHandle((Handle) dialog->typeList);
	free(dialog);
}

static void releaseDialog(NavDialogRef dialog)
{
	if (--dialog->useCount == 0 && dialog->disposed)
		destroyDialog(dialog);
}

// Shows a dialog that is marked as running and used, and tells the event procedure what became of it. The event
// procedure may dispose of the dialog at any of its calls.
static void runDialog(NavDialogRef dialog)
{
	dialog->userAction = kNavUserActionCancel;
	dialog->error = userCanceledErr;
	NSAutoreleasePool* areaPool = [[NSAutoreleasePool alloc] init];

	makeCustomArea(dialog);
	[areaPool drain];
	sendEvent(dialog, kNavCBStart);
	if (!dialog->disposed)
	{
		NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];

		if (dialog->kind >= kNavAskSaveChangesKind)
			performAlert(dialog);
		else
			performPanel(dialog);
		[pool drain];
	}
	dialog->running = false;
	sendEvent(dialog, kNavCBUserAction);
	sendEvent(dialog, kNavCBTerminate);
	disposeCustomArea(dialog);
}

static void runQueuedDialog(NavDialogRef dialog)
{
	// disposed of before it could be shown: there is no one to tell
	if (!dialog->disposed)
		runDialog(dialog);
	releaseDialog(dialog);
}

#if !__BLOCKS__
static void runDialogTimer(CFRunLoopTimerRef timer, void* info)
{
	runQueuedDialog((NavDialogRef) info);
}
#endif /* __BLOCKS__ */

OSStatus NavDialogRun(NavDialogRef inDialog)
{
	if (!inDialog)
		return paramErr;
	if (inDialog->running)
		return kNavWrongDialogStateErr;
	inDialog->running = true;
	inDialog->useCount++;
	clearReply(inDialog);
	if (inDialog->modality == kWindowModalityAppModal || inDialog->modality == kWindowModalitySystemModal)
	{
		runDialog(inDialog);
		releaseDialog(inDialog);
		return noErr;
	}
#if __BLOCKS__
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		runQueuedDialog(inDialog);
	});
#else
	// without Blocks: a timer that fires at once, on the main run loop in the common modes
	CFRunLoopTimerContext context = { 0, inDialog, NULL, NULL, NULL };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent(), 0, 0, 0, runDialogTimer, &context);
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	CFRelease(timer);
#endif /* __BLOCKS__ */
	CFRunLoopWakeUp(CFRunLoopGetMain());
	return noErr;
}

void NavDialogDispose(NavDialogRef inDialog)
{
	if (!inDialog || inDialog->onStack)
		return;
	if (inDialog->useCount > 0)
		inDialog->disposed = true;
	else
		destroyDialog(inDialog);
}

// The panels and alerts are not Carbon windows: the window is the one that holds the controls of the custom area,
// while the dialog runs
WindowRef NavDialogGetWindow(NavDialogRef inDialog)
{
	return inDialog && inDialog->custom ? GetDialogWindow(inDialog->custom) : NULL;
}

static BOOL hasFileName(NavDialogRef dialog)
{
	return dialog->kind == kNavPutFileKind || dialog->kind == kNavNewFolderKind;
}

// The string stays the dialog's: the caller does not release it
CFStringRef NavDialogGetSaveFileName(NavDialogRef inPutFileDialog)
{
	return inPutFileDialog && hasFileName(inPutFileDialog) ? inPutFileDialog->saveFileName : NULL;
}

OSStatus NavDialogSetSaveFileName(NavDialogRef inPutFileDialog, CFStringRef inFileName)
{
	CFStringRef name;

	if (!inPutFileDialog || !inFileName)
		return paramErr;
	if (!hasFileName(inPutFileDialog))
		return kNavWrongDialogClassErr;
	name = copyOrNull(inFileName);
	if (inPutFileDialog->saveFileName)
		CFRelease(inPutFileDialog->saveFileName);
	inPutFileDialog->saveFileName = name;
	if (inPutFileDialog->panel && inPutFileDialog->kind == kNavPutFileKind)
		[inPutFileDialog->panel setNameFieldStringValue: (NSString*) name];
	return noErr;
}

Boolean NavDialogGetSaveFileExtensionHidden(NavDialogRef inPutFileDialog)
{
	if (!inPutFileDialog || inPutFileDialog->kind != kNavPutFileKind)
		return false;
	if (inPutFileDialog->panel && [inPutFileDialog->panel respondsToSelector: @selector(canSelectHiddenExtension)] &&
		[inPutFileDialog->panel canSelectHiddenExtension])
		return [inPutFileDialog->panel isExtensionHidden];
	// GUESS: Until a save panel applies a selection, the extension starts visible.
	return inPutFileDialog->saveFileExtensionHidden;
}

OSStatus NavDialogSetSaveFileExtensionHidden(NavDialogRef inPutFileDialog, Boolean inHidden)
{
	if (!inPutFileDialog)
		return paramErr;
	if (inPutFileDialog->kind != kNavPutFileKind)
		return kNavWrongDialogClassErr;
	inPutFileDialog->saveFileExtensionHidden = inHidden != 0;
	if (inPutFileDialog->panel && [inPutFileDialog->panel respondsToSelector: @selector(setExtensionHidden:)])
		[inPutFileDialog->panel setExtensionHidden: inPutFileDialog->saveFileExtensionHidden];
	return noErr;
}

OSStatus NavDialogSetFilterTypeIdentifiers(NavDialogRef inGetFileDialog, CFArrayRef inTypeIdentifiers)
{
	CFArrayRef copy;

	if (!inGetFileDialog)
		return paramErr;
	if (inGetFileDialog->kind != kNavGetFileKind)
		return kNavWrongDialogClassErr;
	copy = inTypeIdentifiers ? CFArrayCreateCopy(NULL, inTypeIdentifiers) : NULL;
	if (inGetFileDialog->typeIdentifiers)
		CFRelease(inGetFileDialog->typeIdentifiers);
	inGetFileDialog->typeIdentifiers = copy;
	return noErr;
}

NavUserAction NavDialogGetUserAction(NavDialogRef inDialog)
{
	return inDialog ? inDialog->userAction : kNavUserActionNone;
}

OSStatus NavDialogGetReply(NavDialogRef inDialog, NavReplyRecord* outReply)
{
	if (!inDialog || !outReply)
		return paramErr;
	memset(outReply, 0, sizeof(*outReply));
	outReply->version = kNavReplyRecordVersion;
	outReply->validRecord = false;
	AECreateDesc(typeNull, NULL, 0, &outReply->selection);
	if (!inDialog->reply.validRecord)
		return noErr;
	outReply->validRecord = true;
	outReply->replacing = inDialog->reply.replacing;
	AEDisposeDesc(&outReply->selection);
	AEDuplicateDesc(&inDialog->reply.selection, &outReply->selection);
	outReply->saveFileName = copyOrNull(inDialog->reply.saveFileName);
	return noErr;
}

// The first API: a dialog on the stack that is run to the end. Its strings are Pascal strings of the options.
static void setUpCall(struct __NavDialog* dialog, int kind, const NavDialogOptions* options, NavEventUPP eventProc,
	void* callBackUD)
{
	NavDialogOptions defaults;

	if (!options)
	{
		NavGetDefaultDialogOptions(&defaults);
		options = &defaults;
	}
	memset(dialog, 0, sizeof(*dialog));
	dialog->kind = kind;
	dialog->onStack = true;
	dialog->eventProc = eventProc;
	dialog->clientData = callBackUD;
	dialog->itemType = typeFSS;
	dialog->optionFlags = options->dialogOptionFlags;
	dialog->saveFileName = copyOrNull((CFStringRef) stringOfPascal(options->savedFileName));
	dialog->windowTitle = copyOrNull((CFStringRef) stringOfPascal(options->windowTitle));
	dialog->message = copyOrNull((CFStringRef) stringOfPascal(options->message));
	dialog->actionButtonLabel = copyOrNull((CFStringRef) stringOfPascal(options->actionButtonLabel));
	dialog->cancelButtonLabel = copyOrNull((CFStringRef) stringOfPascal(options->cancelButtonLabel));
	dialog->clientName = copyOrNull((CFStringRef) stringOfPascal(options->clientName));
}

static OSErr runCall(struct __NavDialog* dialog, NavReplyRecord* reply)
{
	OSErr result;

	dialog->running = true;
	dialog->useCount = 1;
	runDialog(dialog);
	result = dialog->error;
	if (reply)
	{
		if (dialog->reply.validRecord)
		{
			*reply = dialog->reply;
			memset(&dialog->reply, 0, sizeof(dialog->reply));
		}
		else
		{
			memset(reply, 0, sizeof(*reply));
			reply->version = kNavReplyRecordVersion;
			AECreateDesc(typeNull, NULL, 0, &reply->selection);
		}
	}
	clearReply(dialog);
	setDirectory(dialog, nil);
	if (dialog->saveFileName)
		CFRelease(dialog->saveFileName);
	if (dialog->windowTitle)
		CFRelease(dialog->windowTitle);
	if (dialog->message)
		CFRelease(dialog->message);
	if (dialog->actionButtonLabel)
		CFRelease(dialog->actionButtonLabel);
	if (dialog->cancelButtonLabel)
		CFRelease(dialog->cancelButtonLabel);
	if (dialog->clientName)
		CFRelease(dialog->clientName);
	return result;
}

static OSErr runChooser(int kind, const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* options,
	NavEventUPP eventProc, NavObjectFilterUPP objectFilter, NavTypeListHandle typeList, void* callBackUD)
{
	struct __NavDialog dialog;
	OSErr result;

	if (!reply)
		return paramErr;

	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	{
		NSURL* directory = nil;

		setUpCall(&dialog, kind, options, eventProc, callBackUD);
		dialog.filterProc = objectFilter;
		dialog.typeList = typeList;
		if (resolveDefaultLocation(defaultLocation, &directory))
			setDirectory(&dialog, directory);
		result = runCall(&dialog, reply);
	}
	[pool drain];
	return result;
}

OSErr NavGetFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavPreviewUPP previewProc, NavObjectFilterUPP filterProc, NavTypeListHandle typeList,
	void* callBackUD)
{
	return runChooser(kNavGetFileKind, defaultLocation, reply, dialogOptions, eventProc, filterProc, typeList, callBackUD);
}

OSErr NavChooseFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavPreviewUPP previewProc, NavObjectFilterUPP filterProc, NavTypeListHandle typeList,
	void* callBackUD)
{
	return runChooser(kNavGetFileKind, defaultLocation, reply, dialogOptions, eventProc, filterProc, typeList, callBackUD);
}

OSErr NavChooseFolder(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavObjectFilterUPP filterProc, void* callBackUD)
{
	return runChooser(kNavChooseFolderKind, defaultLocation, reply, dialogOptions, eventProc, filterProc, NULL, callBackUD);
}

OSErr NavPutFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, OSType fileType, OSType fileCreator, void* callBackUD)
{
	return runChooser(kNavPutFileKind, defaultLocation, reply, dialogOptions, eventProc, NULL, NULL, callBackUD);
}


OSErr NavChooseVolume(const AEDesc* defaultSelection, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavObjectFilterUPP filterProc, void* callBackUD)
{
	return runChooser(kNavChooseVolumeKind, defaultSelection, reply, dialogOptions, eventProc, filterProc, NULL, callBackUD);
}

OSErr NavChooseObject(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavObjectFilterUPP filterProc, void* callBackUD)
{
	return runChooser(kNavChooseObjectKind, defaultLocation, reply, dialogOptions, eventProc, filterProc, NULL, callBackUD);
}

OSErr NavNewFolder(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, void* callBackUD)
{
	return runChooser(kNavNewFolderKind, defaultLocation, reply, dialogOptions, eventProc, NULL, NULL, callBackUD);
}

static OSErr askSaveChanges(const NavDialogOptions* dialogOptions, NavAskSaveChangesAction action,
	NavAskSaveChangesResult* reply, NavEventUPP eventProc, void* callBackUD)
{
	struct __NavDialog dialog;
	OSErr result;

	if (!reply)
		return paramErr;

	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	setUpCall(&dialog, kNavAskSaveChangesKind, dialogOptions, eventProc, callBackUD);
	dialog.saveAction = action;
	result = runCall(&dialog, NULL);
	[pool drain];
	*reply = dialog.userAction == kNavUserActionSaveChanges ? kNavAskSaveChangesSave
		: (dialog.userAction == kNavUserActionDontSaveChanges ? kNavAskSaveChangesDontSave : kNavAskSaveChangesCancel);
	// Cancel is an answer of the question, not a failure of the call
	return result == userCanceledErr ? noErr : result;
}

OSErr NavAskSaveChanges(const NavDialogOptions* dialogOptions, NavAskSaveChangesAction action,
	NavAskSaveChangesResult* reply, NavEventUPP eventProc, void* callBackUD)
{
	return askSaveChanges(dialogOptions, action, reply, eventProc, callBackUD);
}

// The program words the question with the message of the options
OSErr NavCustomAskSaveChanges(const NavDialogOptions* dialogOptions, NavAskSaveChangesResult* reply,
	NavEventUPP eventProc, void* callBackUD)
{
	return askSaveChanges(dialogOptions, kNavSaveChangesOther, reply, eventProc, callBackUD);
}

OSErr NavAskDiscardChanges(const NavDialogOptions* dialogOptions, NavAskDiscardChangesResult* reply,
	NavEventUPP eventProc, void* callBackUD)
{
	struct __NavDialog dialog;
	OSErr result;

	if (!reply)
		return paramErr;

	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	setUpCall(&dialog, kNavAskDiscardChangesKind, dialogOptions, eventProc, callBackUD);
	result = runCall(&dialog, NULL);
	[pool drain];
	*reply = dialog.userAction == kNavUserActionDiscardChanges ? kNavAskDiscardChanges : kNavAskDiscardChangesCancel;
	return result == userCanceledErr ? noErr : result;
}

// Files are saved in the format the program writes: there is nothing to translate
OSErr NavTranslateFile(const NavReplyRecord* reply, NavTranslationOptions howToTranslate)
{
	return reply ? noErr : paramErr;
}

// Previews are resources that the file panel does not show: writing one is not supported
OSErr NavCreatePreview(const AEDesc* theObject, OSType previewDataType, const void* previewData, Size previewDataSize)
{
	if (!theObject || !previewData)
		return paramErr;
	return unimpErr;
}

// The routines of the UPP macros of Navigation.h, for programs that call them as functions
#undef NewNavEventUPP
#undef DisposeNavEventUPP
#undef NewNavPreviewUPP
#undef DisposeNavPreviewUPP
#undef NewNavObjectFilterUPP
#undef DisposeNavObjectFilterUPP
NavEventUPP NewNavEventUPP(NavEventProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeNavEventUPP(NavEventUPP userUPP)
{
}

void InvokeNavEventUPP(NavEventCallbackMessage callBackSelector, NavCBRecPtr callBackParms, void* callBackUD, NavEventUPP userUPP)
{
	(*_MixedModeCallableProc(userUPP))(callBackSelector, callBackParms, callBackUD);
}

NavPreviewUPP NewNavPreviewUPP(NavPreviewProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeNavPreviewUPP(NavPreviewUPP userUPP)
{
}

Boolean InvokeNavPreviewUPP(NavCBRecPtr callBackParms, void* callBackUD, NavPreviewUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(callBackParms, callBackUD);
}

NavObjectFilterUPP NewNavObjectFilterUPP(NavObjectFilterProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeNavObjectFilterUPP(NavObjectFilterUPP userUPP)
{
}

Boolean InvokeNavObjectFilterUPP(AEDesc* theItem, void* info, void* callBackUD, NavFilterModes filterMode, NavObjectFilterUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(theItem, info, callBackUD, filterMode);
}

#endif
