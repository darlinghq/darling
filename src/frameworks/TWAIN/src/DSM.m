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

// The Data Source Manager (TWAIN Specification 1.9): it finds the data sources, keeps the application's session
// (states 2 to 4; the enabled and transfer states are the source's) and passes the other operations on.

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <TWAIN/TWAIN.h>
#include <string.h>

static NSString *const kSourceDirectory = @"/Library/Image Capture/TWAIN Data Sources";
static CFStringRef const kPreferences = CFSTR("org.darlinghq.twain");
static CFStringRef const kDefaultSource = CFSTR("DefaultSource");

#define MAX_SOURCES 32

typedef struct {
    CFURLRef url;
    DSENTRYPROC entry;
    TW_IDENTITY identity;
    Boolean open;
    Boolean enabled;
    TWAINCALLBACKPROC callback;
    TW_MEMREF refCon;
} Source;

static Source sources[MAX_SOURCES];
static int sourceCount;
static uintptr_t nextId = 1;
static Boolean dsmOpen;
static TW_UINT16 conditionCode = TWCC_SUCCESS;
static TW_IDENTITY application;
static int enumeration = -1;    // the source MSG_GETNEXT returns next, -1 before MSG_GETFIRST

static TW_UINT16 fail(TW_UINT16 code)
{
    conditionCode = code;
    return TWRC_FAILURE;
}

static TW_UINT16 succeed(void)
{
    conditionCode = TWCC_SUCCESS;
    return TWRC_SUCCESS;
}

static Boolean sameName(const TW_STR32 a, const TW_STR32 b)
{
    return a[0] == b[0] && a[0] < sizeof(TW_STR32) && memcmp(a + 1, b + 1, a[0]) == 0;
}

static NSString *nameString(const TW_STR32 name)
{
    NSUInteger length = MIN(name[0], sizeof(TW_STR32) - 1);
    return [[[NSString alloc] initWithBytes:name + 1 length:length encoding:NSMacOSRomanStringEncoding] autorelease];
}

static void loadSource(NSString *path)
{
    NSURL *url = [NSURL fileURLWithPath:path isDirectory:YES];
    for (int i = 0; i < sourceCount; i++) {
        if (CFEqual(sources[i].url, (CFURLRef)url)) {
            return;
        }
    }
    if (sourceCount == MAX_SOURCES) {
        return;
    }
    // A source stays loaded for the life of the process: its Objective-C classes cannot be unloaded.
    CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, (CFURLRef)url);
    if (!bundle) {
        return;
    }
    DSENTRYPROC entry = NULL;
    if (CFBundleLoadExecutable(bundle)) {
        entry = (DSENTRYPROC)CFBundleGetFunctionPointerForName(bundle, CFSTR("DS_Entry"));
    }
    if (!entry) {
        CFRelease(bundle);
        return;
    }
    Source *source = &sources[sourceCount];
    memset(source, 0, sizeof(*source));
    // A source that cannot work here (no support library, say) fails the identity request and is not listed.
    if (entry(&application, DG_CONTROL, DAT_IDENTITY, MSG_GET, (TW_MEMREF)&source->identity) != TWRC_SUCCESS) {
        CFRelease(bundle);
        return;
    }
    source->identity.Id = (TW_MEMREF)nextId++;
    source->entry = entry;
    source->url = CFRetain((CFURLRef)url);
    sourceCount++;
}

// Sources are bundles with the extension "ds", usually in a vendor's subdirectory.
static void findSources(void)
{
    NSDirectoryEnumerator *files = [[NSFileManager defaultManager] enumeratorAtPath:kSourceDirectory];
    NSMutableArray *found = [NSMutableArray array];
    NSString *file;
    while ((file = [files nextObject]) != nil) {
        if ([[file pathExtension] caseInsensitiveCompare:@"ds"] == NSOrderedSame) {
            [found addObject:file];
            [files skipDescendents];
        }
    }
    NSEnumerator *sorted = [[found sortedArrayUsingSelector:@selector(compare:)] objectEnumerator];
    while ((file = [sorted nextObject]) != nil) {
        loadSource([kSourceDirectory stringByAppendingPathComponent:file]);
    }
}

static Source *sourceWithId(TW_MEMREF sourceId)
{
    for (int i = 0; i < sourceCount; i++) {
        if (sources[i].identity.Id == sourceId) {
            return &sources[i];
        }
    }
    return NULL;
}

static Source *sourceWithName(const TW_STR32 name)
{
    for (int i = 0; i < sourceCount; i++) {
        if (sameName(sources[i].identity.ProductName, name)) {
            return &sources[i];
        }
    }
    return NULL;
}

// The source last chosen in the selection dialog, else the first one.
static Source *defaultSource(void)
{
    Source *source = NULL;
    CFPropertyListRef saved = CFPreferencesCopyAppValue(kDefaultSource, kPreferences);
    if (saved && CFGetTypeID(saved) == CFStringGetTypeID()) {
        for (int i = 0; i < sourceCount && !source; i++) {
            if ([nameString(sources[i].identity.ProductName) isEqualToString:(NSString *)saved]) {
                source = &sources[i];
            }
        }
    }
    if (saved) {
        CFRelease(saved);
    }
    return source ? source : (sourceCount ? &sources[0] : NULL);
}

static TW_UINT16 selectSource(pTW_IDENTITY result)
{
    findSources();
    if (!sourceCount) {
        return fail(TWCC_NODS);
    }
    [NSApplication sharedApplication];
    NSPopUpButton *popup = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 260, 26) pullsDown:NO] autorelease];
    [[popup menu] setAutoenablesItems:NO];    // the items have no action of their own
    for (int i = 0; i < sourceCount; i++) {
        // Added through the menu: addItemWithTitle: would merge sources with the same name.
        NSMenuItem *item = [[[NSMenuItem alloc] initWithTitle:nameString(sources[i].identity.ProductName) action:NULL
                                                keyEquivalent:@""] autorelease];
        [[popup menu] addItem:item];
    }
    [popup selectItemAtIndex:defaultSource() - sources];

    NSAlert *alert = [[[NSAlert alloc] init] autorelease];
    [alert setMessageText:@"Select Source"];
    [alert setAccessoryView:popup];
    [alert addButtonWithTitle:@"Select"];
    [alert addButtonWithTitle:@"Cancel"];
    if ([alert runModal] != NSAlertFirstButtonReturn) {
        conditionCode = TWCC_SUCCESS;
        return TWRC_CANCEL;
    }
    NSInteger index = [popup indexOfSelectedItem];
    if (index < 0 || index >= sourceCount) {
        return fail(TWCC_BUMMER);
    }
    CFPreferencesSetAppValue(kDefaultSource, (CFStringRef)nameString(sources[index].identity.ProductName), kPreferences);
    CFPreferencesAppSynchronize(kPreferences);
    *result = sources[index].identity;
    return succeed();
}

static TW_UINT16 openSource(pTW_IDENTITY identity)
{
    findSources();
    Source *source;
    if (identity->ProductName[0]) {
        source = sourceWithName(identity->ProductName);
    } else if (identity->Id) {
        source = sourceWithId(identity->Id);
    } else {
        source = defaultSource();
    }
    if (!source) {
        return fail(TWCC_NODS);
    }
    if (source->open) {
        return fail(TWCC_MAXCONNECTIONS);
    }
    TW_IDENTITY opened = source->identity;
    TW_UINT16 result = source->entry(&application, DG_CONTROL, DAT_IDENTITY, MSG_OPENDS, (TW_MEMREF)&opened);
    if (result != TWRC_SUCCESS) {
        TW_STATUS status = { TWCC_BUMMER, 0 };
        source->entry(&application, DG_CONTROL, DAT_STATUS, MSG_GET, (TW_MEMREF)&status);
        conditionCode = status.ConditionCode;
        return result;
    }
    opened.Id = source->identity.Id;
    source->identity = opened;
    source->open = true;
    source->enabled = false;
    source->callback = NULL;
    *identity = opened;
    return succeed();
}

static TW_UINT16 closeSource(pTW_IDENTITY identity)
{
    Source *source = sourceWithId(identity->Id);
    if (!source || !source->open) {
        return fail(TWCC_SEQERROR);
    }
    TW_UINT16 result = source->entry(&application, DG_CONTROL, DAT_IDENTITY, MSG_CLOSEDS, (TW_MEMREF)identity);
    if (result != TWRC_SUCCESS) {
        TW_STATUS status = { TWCC_BUMMER, 0 };
        source->entry(&application, DG_CONTROL, DAT_STATUS, MSG_GET, (TW_MEMREF)&status);
        conditionCode = status.ConditionCode;
        return result;
    }
    source->open = false;
    source->enabled = false;
    source->callback = NULL;
    return succeed();
}

static TW_UINT16 identityOperation(TW_UINT16 MSG, pTW_IDENTITY identity)
{
    if (!identity) {
        return fail(TWCC_BADVALUE);
    }
    switch (MSG) {
        case MSG_GETFIRST:
            findSources();
            enumeration = 0;
            if (!sourceCount) {
                return fail(TWCC_NODS);
            }
            *identity = sources[enumeration++].identity;
            return succeed();
        case MSG_GETNEXT:
            if (enumeration < 0 || enumeration >= sourceCount) {
                conditionCode = TWCC_SUCCESS;
                return TWRC_ENDOFLIST;
            }
            *identity = sources[enumeration++].identity;
            return succeed();
        case MSG_GETDEFAULT: {
            findSources();
            Source *source = defaultSource();
            if (!source) {
                return fail(TWCC_NODS);
            }
            *identity = source->identity;
            return succeed();
        }
        case MSG_USERSELECT:
            return selectSource(identity);
        case MSG_OPENDS:
            return openSource(identity);
        case MSG_CLOSEDS:
            return closeSource(identity);
        default:
            return fail(TWCC_BADPROTOCOL);
    }
}

// DG_CONTROL / DAT_CALLBACK / MSG_INVOKE_CALLBACK, sent by a source to tell the application that it has data
// or wants to be closed. Without a registered callback the source has to report it with the application's events.
static TW_UINT16 invokeCallback(pTW_IDENTITY origin, TW_CALLBACK *notice)
{
    Source *source = sourceWithId(origin->Id);
    if (!notice || !source || !source->open) {
        return fail(TWCC_BADVALUE);
    }
    if (!source->callback) {
        return fail(TWCC_OPERATIONERROR);
    }
    source->callback(&source->identity, &application, DG_CONTROL, DAT_NULL, (TW_UINT16)notice->Message,
        source->refCon);
    return succeed();
}

static TW_UINT16 sourceOperation(pTW_IDENTITY origin, pTW_IDENTITY destination, TW_UINT32 DG, TW_UINT16 DAT,
    TW_UINT16 MSG, TW_MEMREF data)
{
    Source *source = sourceWithId(destination->Id);
    if (!source) {
        return fail(dsmOpen ? TWCC_BADDEST : TWCC_SEQERROR);
    }
    if (!source->open) {
        return fail(TWCC_SEQERROR);
    }
    if (DG == DG_CONTROL && DAT == DAT_CALLBACK) {
        TW_CALLBACK *registration = (TW_CALLBACK *)data;
        if (MSG != MSG_REGISTER_CALLBACK) {
            return fail(TWCC_BADPROTOCOL);
        }
        if (source->enabled) {
            return fail(TWCC_SEQERROR);
        }
        if (!registration) {
            return fail(TWCC_BADVALUE);
        }
        source->callback = (TWAINCALLBACKPROC)registration->CallBackProc;
        source->refCon = registration->RefCon;
        return succeed();
    }
    // The source keeps its own condition code, which DAT_STATUS reads.
    TW_UINT16 result = source->entry(origin, DG, DAT, MSG, data);
    if (DG == DG_CONTROL && DAT == DAT_USERINTERFACE && (result == TWRC_SUCCESS || result == TWRC_CHECKSTATUS)) {
        source->enabled = MSG != MSG_DISABLEDS;
    }
    return result;
}

static TW_UINT16 dsmEntryImpl(pTW_IDENTITY pOrigin, pTW_IDENTITY pDest, TW_UINT32 DG, TW_UINT16 DAT, TW_UINT16 MSG,
    TW_MEMREF pData)
{
    if (!pOrigin) {
        return fail(TWCC_BADVALUE);
    }
    if (pDest && DG == DG_CONTROL && DAT == DAT_CALLBACK && MSG == MSG_INVOKE_CALLBACK) {
        return invokeCallback(pOrigin, (TW_CALLBACK *)pData);
    }
    if (pDest) {
        return sourceOperation(pOrigin, pDest, DG, DAT, MSG, pData);
    }
    if (DG == DG_CONTROL && DAT == DAT_STATUS) {
        TW_STATUS *status = (TW_STATUS *)pData;
        if (MSG != MSG_GET) {
            return fail(TWCC_BADPROTOCOL);
        }
        if (!status) {
            return fail(TWCC_BADVALUE);
        }
        status->ConditionCode = conditionCode;
        status->Reserved = 0;
        conditionCode = TWCC_SUCCESS;
        return TWRC_SUCCESS;
    }
    if (DG == DG_CONTROL && DAT == DAT_PARENT && MSG == MSG_OPENDSM) {
        if (dsmOpen) {
            return fail(TWCC_SEQERROR);
        }
        if (!pOrigin->Id) {
            pOrigin->Id = (TW_MEMREF)nextId++;
        }
        application = *pOrigin;
        dsmOpen = true;
        enumeration = -1;
        return succeed();
    }
    if (!dsmOpen) {
        return fail(TWCC_SEQERROR);
    }
    if (DG == DG_CONTROL && DAT == DAT_PARENT && MSG == MSG_CLOSEDSM) {
        for (int i = 0; i < sourceCount; i++) {
            if (sources[i].open) {
                return fail(TWCC_SEQERROR);
            }
        }
        dsmOpen = false;
        return succeed();
    }
    if (DG == DG_CONTROL && DAT == DAT_IDENTITY) {
        return identityOperation(MSG, (pTW_IDENTITY)pData);
    }
    return fail(TWCC_BADPROTOCOL);
}

TW_UINT16 DSM_Entry(pTW_IDENTITY pOrigin, pTW_IDENTITY pDest, TW_UINT32 DG, TW_UINT16 DAT, TW_UINT16 MSG,
    TW_MEMREF pData)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    TW_UINT16 result = dsmEntryImpl(pOrigin, pDest, DG, DAT, MSG, pData);
    [pool drain];
    return result;
}
