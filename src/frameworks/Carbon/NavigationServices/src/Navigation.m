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

// Navigation Services: the dialogs that ask for a file or folder.
//
// A Navigation Services dialog is shown by the Cocoa file panel, which is how the framework is layered on
// macOS: the Carbon framework does not link the application framework, it loads it when a dialog
// is first run. The panel is shown from the event loop of the application (the dialog is run as the
// program's next event is handled, not inside NavDialogRun()), and takes the place of the program's
// windows while it is open, as a modal dialog does. When the user is done, the event procedure gets the user
// action and then the termination, and the reply holds the folder and the name that were chosen.

#ifndef __LP64__

#import <Foundation/Foundation.h>
#include <NavigationServices/Navigation.h>
#include <CoreServices/CoreServices.h>
#include <CarbonCore/MixedModeCallable.h>
#include <HIToolbox/CarbonEvents.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <stdlib.h>
#include <string.h>

// What of the file panel is used. The class is looked up by name once the application framework is loaded
@interface NSObject (NavigationServicesFilePanel)
+ (id) sharedApplication;
+ (id) savePanel;
- (void) setNameFieldStringValue: (NSString*) name;
- (void) setMessage: (NSString*) message;
- (void) setPrompt: (NSString*) prompt;
- (void) setCanCreateDirectories: (BOOL) flag;
- (NSInteger) runModal;
- (NSURL*) URL;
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

enum { kPanelOK = 1 };

struct __NavDialog
{
	NavEventUPP eventProc;
	void* clientData;
	NavUserAction userAction;
	Boolean running;
	OSType fileType, fileCreator;
	CFStringRef saveFileName;
	CFStringRef windowTitle, message, actionButtonLabel;
	NavReplyRecord reply;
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
	return string ? CFRetain(string) : NULL;
}

OSStatus NavCreatePutFileDialog(const NavDialogCreationOptions* inOptions, OSType inFileType, OSType inFileCreator,
	NavEventUPP inEventProc, void* inClientData, NavDialogRef* outDialog)
{
	if (!outDialog)
		return paramErr;
	*outDialog = NULL;

	struct __NavDialog* dialog = calloc(1, sizeof(*dialog));

	if (!dialog)
		return memFullErr;
	dialog->eventProc = inEventProc;
	dialog->clientData = inClientData;
	dialog->fileType = inFileType;
	dialog->fileCreator = inFileCreator;
	if (inOptions)
	{
		dialog->saveFileName = copyOrNull(inOptions->saveFileName);
		dialog->windowTitle = copyOrNull(inOptions->windowTitle);
		dialog->message = copyOrNull(inOptions->message);
		dialog->actionButtonLabel = copyOrNull(inOptions->actionButtonLabel);
	}
	*outDialog = dialog;
	return noErr;
}

// The dialog whose event procedure is being called (per thread: NavCustomControl is valid only from the procedure)
static __thread NavDialogRef g_inCallback;

static void sendEvent(NavDialogRef dialog, NavEventCallbackMessage message)
{
	NavCBRec parameters;
	NavDialogRef outer = g_inCallback;

	if (!dialog->eventProc)
		return;
	memset(&parameters, 0, sizeof(parameters));
	parameters.version = 0;
	parameters.context = dialog;
	g_inCallback = dialog;
	(*_MixedModeCallableProc(dialog->eventProc))(message, &parameters, dialog->clientData);
	g_inCallback = outer;
}

// The dialog is the system's file panel, which has no area for a program's own controls and no way to be driven from
// here: a message of a dialog that is being called back is valid but cannot be carried out
OSErr NavCustomControl(NavDialogRef dialog, NavCustomControlMessage selector, void* parms)
{
	if (!dialog || dialog != g_inCallback)
		return kNavWrongDialogStateErr;
	if (selector < kNavCtlShowDesktop || selector > kNavCtlTerminate)
		return kNavInvalidCustomControlMessageErr;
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
	dialog->reply.replacing = [[NSFileManager defaultManager] fileExistsAtPath: path];
	dialog->reply.selection = list;
	dialog->reply.saveFileName = (CFStringRef) [[path lastPathComponent] retain];
	return YES;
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

static void runDialog(NavDialogRef dialog)
{
	Class panelClass = filePanelClass();
	BOOL saved = NO;

	dialog->userAction = kNavUserActionCancel;
	sendEvent(dialog, kNavCBStart);
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	{
		if (panelClass)
		{
			[NSClassFromString(@"NSApplication") sharedApplication];
			id panel = [panelClass savePanel];
			if (dialog->saveFileName)
				[panel setNameFieldStringValue: (NSString*) dialog->saveFileName];
			if (dialog->message)
				[panel setMessage: (NSString*) dialog->message];
			if (dialog->actionButtonLabel)
				[panel setPrompt: (NSString*) dialog->actionButtonLabel];
			if (dialog->windowTitle && [panel respondsToSelector: @selector(setTitle:)])
				[panel performSelector: @selector(setTitle:) withObject: (NSString*) dialog->windowTitle];
			[panel setCanCreateDirectories: YES];
			if ([panel runModal] == kPanelOK && makeSaveReply(dialog, [panel URL]))
				saved = YES;
		}
	}
	[pool drain];
	if (saved)
		dialog->userAction = kNavUserActionSaveAs;
	dialog->running = false;
	sendEvent(dialog, kNavCBUserAction);
	sendEvent(dialog, kNavCBTerminate);
}

#if !__BLOCKS__
static void runDialogTimer(CFRunLoopTimerRef timer, void* info)
{
	runDialog((NavDialogRef) info);
}
#endif /* __BLOCKS__ */

OSStatus NavDialogRun(NavDialogRef inDialog)
{
	if (!inDialog)
		return paramErr;
	if (inDialog->running)
		return kNavWrongDialogStateErr;
	inDialog->running = true;
#if __BLOCKS__
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		runDialog(inDialog);
	});
	CFRunLoopWakeUp(CFRunLoopGetMain());
#else
	// without Blocks: a timer that fires at once, on the main run loop in the common modes
	CFRunLoopTimerContext context = { 0, inDialog, NULL, NULL, NULL };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent(), 0, 0, 0, runDialogTimer, &context);
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	CFRelease(timer);
	CFRunLoopWakeUp(CFRunLoopGetMain());
#endif /* __BLOCKS__ */
	return noErr;
}

void NavDialogDispose(NavDialogRef inDialog)
{
	if (!inDialog)
		return;
	clearReply(inDialog);
	if (inDialog->saveFileName)
		CFRelease(inDialog->saveFileName);
	if (inDialog->windowTitle)
		CFRelease(inDialog->windowTitle);
	if (inDialog->message)
		CFRelease(inDialog->message);
	if (inDialog->actionButtonLabel)
		CFRelease(inDialog->actionButtonLabel);
	free(inDialog);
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
static BOOL offeredByObjectFilter(NSURL* url, BOOL directory, NavObjectFilterUPP filter, void* userData);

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
}
- (id) initWithTypeList: (NavTypeListHandle) list objectFilter: (NavObjectFilterUPP) filter userData: (void*) userData;
@end

@implementation NavigationTypeFilter

- (id) initWithTypeList: (NavTypeListHandle) list objectFilter: (NavObjectFilterUPP) filter userData: (void*) userData
{
	if ((self = [super init]))
	{
		objectFilter = filter;
		objectFilterData = userData;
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

- (BOOL) typeAllowsURL: (NSURL*) url isDirectory: (BOOL) directory
{
	const char* path = [url fileSystemRepresentation];

	if (anyType || !path || directory)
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
	return objectFilter ? offeredByObjectFilter(url, directory, objectFilter, objectFilterData) : YES;
}

@end

// The file specification of a path (of a file that need not exist: the folder and the name)
static BOOL makeSpecOfPath(NSString* path, FSSpec* spec)
{
	FSRef folderRef;
	FSCatalogInfo info;
	const char* name = [[path lastPathComponent] fileSystemRepresentation];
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
static BOOL offeredByObjectFilter(NSURL* url, BOOL directory, NavObjectFilterUPP filter, void* userData)
{
	NavFileOrFolderInfo info;
	AEDesc item;
	FSSpec spec;
	struct stat st;
	const char* path = [url fileSystemRepresentation];
	unsigned char finderInfo[32];
	BOOL offered;

	if (!path || stat(path, &st) != 0 || !(directory ? makeSpecOfFolder([url path], &spec) : makeSpecOfPath([url path], &spec)))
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
	if (AECreateDesc(typeFSS, &spec, sizeof(spec), &item) != noErr)
		return NO;
	offered = (*_MixedModeCallableProc(filter))(&item, &info, userData, kNavFilteringBrowserList) != 0;
	AEDisposeDesc(&item);
	return offered;
}

// The reply for the files that the user chose: a list of file specifications
static BOOL fillReply(NavReplyRecord* reply, NSArray* urls, Boolean replacing, NSString* saveName)
{
	AEDescList list;

	if (AECreateList(NULL, 0, false, &list) != noErr)
		return NO;
	for (NSURL* url in urls)
	{
		FSSpec spec;

		if (!makeSpecOfPath([url path], &spec) || AEPutPtr(&list, 0, typeFSS, &spec, sizeof(spec)) != noErr)
		{
			AEDisposeDesc(&list);
			return NO;
		}
	}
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

enum { kNavChooseFiles, kNavChooseFolders, kNavChooseSave };

// Runs a file panel of the kind and fills the reply
static OSErr runChooser(int kind, const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* options,
	NavEventUPP eventProc, NavObjectFilterUPP objectFilter, NavTypeListHandle typeList, void* callBackUD)
{
	struct __NavDialog dialog;
	OSErr result = userCanceledErr;
	NavDialogOptions defaults;

	if (!reply)
		return paramErr;
	if (!options)
	{
		NavGetDefaultDialogOptions(&defaults);
		options = &defaults;
	}
	memset(&dialog, 0, sizeof(dialog));
	dialog.eventProc = eventProc;
	dialog.clientData = callBackUD;
	memset(reply, 0, sizeof(*reply));
	reply->version = kNavReplyRecordVersion;
	AECreateDesc(typeNull, NULL, 0, &reply->selection);
	dialog.userAction = kNavUserActionCancel;
	sendEvent(&dialog, kNavCBStart);
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	{
		Class panelClass = appKitClass(kind == kNavChooseSave ? @"NSSavePanel" : @"NSOpenPanel");

		if (!panelClass)
		{
			result = unimpErr;
		}
		else
		{
			NSURL* directory = nil;
			NavigationTypeFilter* filter = nil;
			NSString* title = stringOfPascal(options->windowTitle);
			NSString* message = stringOfPascal(options->message);
			NSString* prompt = stringOfPascal(options->actionButtonLabel);
			id panel;

			[NSClassFromString(@"NSApplication") sharedApplication];
			panel = kind == kNavChooseSave ? [panelClass savePanel] : [panelClass openPanel];
			if (kind != kNavChooseSave)
			{
				[panel setCanChooseFiles: kind == kNavChooseFiles];
				[panel setCanChooseDirectories: kind == kNavChooseFolders];
				[panel setAllowsMultipleSelection: (options->dialogOptionFlags & kNavAllowMultipleFiles) != 0 && kind == kNavChooseFiles];
				[panel setResolvesAliases: (options->dialogOptionFlags & kNavDontResolveAliases) == 0];
				if (kind == kNavChooseFiles || objectFilter)
				{
					filter = [[[NavigationTypeFilter alloc] initWithTypeList: kind == kNavChooseFiles ? typeList : NULL
						objectFilter: objectFilter userData: callBackUD] autorelease];
					[panel setDelegate: filter];
				}
			}
			if (resolveDefaultLocation(defaultLocation, &directory))
				[panel setDirectoryURL: directory];
			if (message)
				[panel setMessage: message];
			if (prompt)
				[panel setPrompt: prompt];
			if (title && [panel respondsToSelector: @selector(setTitle:)])
				[panel performSelector: @selector(setTitle:) withObject: title];
			if (kind == kNavChooseSave)
			{
				NSString* name = stringOfPascal(options->savedFileName);

				if (name)
					[panel setNameFieldStringValue: name];
				[panel setCanCreateDirectories: YES];
			}
			if ([panel runModal] == kPanelOK)
			{
				NSArray* urls = kind == kNavChooseSave ? [NSArray arrayWithObject: [panel URL]] : [panel URLs];
				NSString* saveName = kind == kNavChooseSave ? [[[panel URL] path] lastPathComponent] : nil;
				Boolean replacing = kind == kNavChooseSave && [[NSFileManager defaultManager] fileExistsAtPath: [[panel URL] path]];

				AEDisposeDesc(&reply->selection);
				if (fillReply(reply, urls, replacing, saveName))
				{
					result = noErr;
					dialog.userAction = kind == kNavChooseSave ? kNavUserActionSaveAs : (kind == kNavChooseFolders ? kNavUserActionChoose : kNavUserActionOpen);
				}
				else
				{
					AECreateDesc(typeNull, NULL, 0, &reply->selection);
					result = fnfErr;
				}
			}
		}
	}
	[pool drain];
	sendEvent(&dialog, kNavCBUserAction);
	sendEvent(&dialog, kNavCBTerminate);
	return result;
}

OSErr NavGetFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavPreviewUPP previewProc, NavObjectFilterUPP filterProc, NavTypeListHandle typeList,
	void* callBackUD)
{
	return runChooser(kNavChooseFiles, defaultLocation, reply, dialogOptions, eventProc, filterProc, typeList, callBackUD);
}

OSErr NavChooseFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavPreviewUPP previewProc, NavObjectFilterUPP filterProc, NavTypeListHandle typeList,
	void* callBackUD)
{
	return runChooser(kNavChooseFiles, defaultLocation, reply, dialogOptions, eventProc, filterProc, typeList, callBackUD);
}

OSErr NavChooseFolder(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, NavObjectFilterUPP filterProc, void* callBackUD)
{
	return runChooser(kNavChooseFolders, defaultLocation, reply, dialogOptions, eventProc, filterProc, NULL, callBackUD);
}

OSErr NavPutFile(const AEDesc* defaultLocation, NavReplyRecord* reply, const NavDialogOptions* dialogOptions,
	NavEventUPP eventProc, OSType fileType, OSType fileCreator, void* callBackUD)
{
	return runChooser(kNavChooseSave, defaultLocation, reply, dialogOptions, eventProc, NULL, NULL, callBackUD);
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
