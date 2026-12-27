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

// IconRef: shared, reference counted icon objects (Icon Services). This layer owns the objects, the registry of
// registered icons, the reference counts and the reading of icon files; drawing and conversion to other formats
// live in HIServices, which asks for the content through _LSIconRefCopyContent.
//
// The behaviour follows the documented contract and the black-box observations on macOS 10.14.4 that the QUIRK
// comments name (probes: vd-upstream/mac-probes/rl1207-host6/ir*.c).

#include <LaunchServices/IconsCore.h>
#include <LaunchServices/IconsCorePriv.h>
#include <CoreServices/CoreServices.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

struct OpaqueIconRef {
	SInt32 owners;
	OSType standardType; // built-in artwork of a standard icon
	CFDataRef family; // icns data, or NULL
	IconRef override; // the icon that replaces this one, or NULL
	IconRef background, foreground; // the parts of a composite icon
};

enum Kind { kKindType, kKindExtension, kKindMIMEType, kKindDirectory, kKindUnknown, kKindFile, kKindData, kKindComposite, kKindFileExtension };

struct Entry {
	enum Kind kind;
	OSType type;
	CFStringRef string;
	CFDataRef data;
	IconRef a, b;
	IconRef ref;
};

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static struct Entry *gEntries;
static size_t gEntryCount, gEntryCapacity;

static IconRef newRef(void)
{
	// Icons are never freed: a released icon stays valid and keeps its data, as on macOS
	return (IconRef) calloc(1, sizeof(struct OpaqueIconRef));
}

static struct Entry *addEntry(enum Kind kind)
{
	if (gEntryCount == gEntryCapacity) {
		size_t cap = gEntryCapacity ? gEntryCapacity * 2 : 64;
		struct Entry *n = (struct Entry *) realloc(gEntries, cap * sizeof(struct Entry));
		if (!n)
			return NULL;
		gEntries = n;
		gEntryCapacity = cap;
	}
	struct Entry *e = &gEntries[gEntryCount++];
	memset(e, 0, sizeof(*e));
	e->kind = kind;
	return e;
}

static IconRef findEntry(enum Kind kind, OSType type, CFStringRef string, CFDataRef data, IconRef a, IconRef b)
{
	for (size_t i = 0; i < gEntryCount; i++) {
		struct Entry *e = &gEntries[i];
		if (e->kind != kind || e->type != type || e->a != a || e->b != b)
			continue;
		if ((e->string != NULL) != (string != NULL) || (e->string && !CFEqual(e->string, string)))
			continue;
		if ((e->data != NULL) != (data != NULL) || (e->data && !CFEqual(e->data, data)))
			continue;
		return e->ref;
	}
	return NULL;
}

// The icon of the kind, created on first use. The caller holds the lock.
static IconRef kindRef(enum Kind kind, OSType type, CFStringRef string, CFDataRef data, IconRef a, IconRef b, OSType standardType, int *created)
{
	IconRef r = findEntry(kind, type, string, data, a, b);
	if (created)
		*created = (r == NULL);
	if (r)
		return r;
	r = newRef();
	struct Entry *e = r ? addEntry(kind) : NULL;
	if (!e) {
		free(r);
		return NULL;
	}
	e->type = type;
	e->string = string ? CFRetain(string) : NULL;
	e->data = data ? CFRetain(data) : NULL;
	e->a = a;
	e->b = b;
	e->ref = r;
	r->standardType = standardType;
	if (kind == kKindData || kind == kKindFile)
		r->family = data ? CFRetain(data) : NULL;
	r->background = a;
	r->foreground = b;
	if (kind != kKindComposite) {
		r->background = NULL;
		r->foreground = NULL;
	}
	return r;
}

static IconRef dataRef(CFDataRef data);

static IconRef typeRef(OSType type)
{
	return kindRef(kKindType, type, NULL, NULL, NULL, NULL, type, NULL);
}

// ------------------------------------------------------------------------------------------------- icns data

// The icns data of at most the size, or NULL when it is not a valid icon family
static CFDataRef familyData(const void *p, size_t available)
{
	if (!p || available < 8)
		return NULL;
	const uint8_t *b = (const uint8_t *) p;
	if (memcmp(b, "icns", 4) != 0)
		return NULL;
	uint32_t total = ((uint32_t) b[4] << 24) | ((uint32_t) b[5] << 16) | ((uint32_t) b[6] << 8) | b[7];
	if (total < 8 || total > available)
		return NULL;
	return CFDataCreate(NULL, b, total);
}

static CFDataRef familyOfHandle(IconFamilyHandle h)
{
	if (!h || !*h)
		return NULL;
	long size = GetHandleSize((Handle) h);
	if (size < 8)
		return NULL;
	return familyData(*h, (size_t) size);
}

static CFDataRef familyOfFile(const char *path)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0)
		return NULL;
	struct stat st;
	CFDataRef d = NULL;
	if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size >= 8 && st.st_size < (1 << 28)) {
		uint8_t *buf = (uint8_t *) malloc((size_t) st.st_size);
		if (buf && read(fd, buf, (size_t) st.st_size) == st.st_size)
			d = familyData(buf, (size_t) st.st_size);
		free(buf);
	}
	close(fd);
	return d;
}

static IconFamilyHandle handleOfData(CFDataRef d)
{
	IconFamilyHandle h = (IconFamilyHandle) NewHandle((Size) CFDataGetLength(d));
	if (h)
		memcpy(*h, CFDataGetBytePtr(d), (size_t) CFDataGetLength(d));
	return h;
}

static int pathOfRef(const FSRef *ref, char *path, size_t size)
{
	return FSRefMakePath(ref, (UInt8 *) path, (UInt32) size) == noErr;
}

// ------------------------------------------------------------------------------------------------- reference counts

OSErr GetIconRefOwners(IconRef theIconRef, UInt16 *owners)
{
	if (!owners)
		return paramErr;
	pthread_mutex_lock(&gLock);
	*owners = theIconRef ? (UInt16) (theIconRef->owners > 0xffff ? 0xffff : theIconRef->owners) : 0;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

OSErr AcquireIconRef(IconRef theIconRef)
{
	if (!theIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	theIconRef->owners++;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

OSErr ReleaseIconRef(IconRef theIconRef)
{
	// QUIRK: releasing never fails and the count stops at zero: a NULL icon is accepted and an icon released down to
	// zero owners (or further) stays valid with its data. Not documented. Evidence: black-box observation on macOS
	// 10.14.4, i386 and x86_64 (tier 2), probes ir1.c, ir3.c.
	// Test: iconref (test_quirk_release_keeps_icon_valid).
	if (!theIconRef)
		return noErr;
	pthread_mutex_lock(&gLock);
	if (theIconRef->owners > 0)
		theIconRef->owners--;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

Boolean IsValidIconRef(IconRef theIconRef)
{
	// QUIRK: every non-NULL value is reported valid, whether or not it was ever returned by Icon Services.
	// Evidence: black-box observation on macOS 10.14.4 (tier 2), probe ir1.c (A12: 1 and 0x1000 are valid).
	// Test: iconref (test_quirk_valid_iconref).
	return theIconRef != NULL;
}

Boolean IsDataAvailableInIconRef(OSType inIconKind, IconRef inIconRef)
{
	// QUIRK: any kind of data is reported available for a non-NULL icon, also kinds that do not exist. Evidence:
	// black-box observation on macOS 10.14.4 (tier 2), probe ir2.c/ir3.c (Y dataAvail rows).
	// Test: iconref (test_quirk_data_available_always).
	(void) inIconKind;
	return inIconRef != NULL;
}

// ------------------------------------------------------------------------------------------------- lookup

OSErr GetIconRef(SInt16 vRefNum, OSType creator, OSType iconType, IconRef *theIconRef)
{
	(void) creator;
	if (!theIconRef)
		return paramErr;
	// Volume reference numbers of volumes are negative, 0 is the default volume.
	// QUIRK: any positive volume reference number is rejected with paramErr, any other value is accepted whether or
	// not such a volume exists. Evidence: black-box observation on macOS 10.14.4 (tier 2), probe ir2.c (R2/R3 rows).
	// Test: iconref (test_quirk_get_iconref_volume).
	if (vRefNum > 0)
		return paramErr;
	// QUIRK: the icon is found by its type alone; the creator takes no part (a type that is not a standard one gets
	// an icon of its own per type, shared by every creator), and an icon registered under a creator and type is not
	// what this call returns for them. Evidence: black-box observation on macOS 10.14.4 (tier 2), probes ir1.c (B rows),
	// ir4.c (T, U and V rows).
	// Test: iconref (test_quirk_get_iconref_by_type).
	pthread_mutex_lock(&gLock);
	IconRef r = typeRef(iconType);
	if (r)
		r->owners++;
	pthread_mutex_unlock(&gLock);
	*theIconRef = r;
	return r ? noErr : memFullErr;
}

OSErr GetIconRefFromTypeInfo(OSType inCreator, OSType inType, CFStringRef inExtension, CFStringRef inMIMEType, IconServicesUsageFlags inUsageFlags, IconRef *outIconRef)
{
	(void) inCreator;
	(void) inUsageFlags;
	if (!outIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	IconRef r;
	if (inType != 0)
		r = typeRef(inType);
	else if (inExtension)
		r = kindRef(kKindExtension, 0, inExtension, NULL, NULL, NULL, 0, NULL);
	else if (inMIMEType)
		r = kindRef(kKindMIMEType, 0, inMIMEType, NULL, NULL, NULL, 0, NULL);
	else
		r = kindRef(kKindUnknown, 0, NULL, NULL, NULL, NULL, 0, NULL);
	if (r)
		r->owners++;
	pthread_mutex_unlock(&gLock);
	*outIconRef = r;
	return r ? noErr : memFullErr;
}

OSStatus GetIconRefFromFileInfo(const FSRef *inRef, UniCharCount inFileNameLength, const UniChar *inFileName, FSCatalogInfoBitmap inWhichInfo, const FSCatalogInfo *inCatalogInfo, IconServicesUsageFlags inUsageFlags, IconRef *outIconRef, SInt16 *outLabel)
{
	(void) inFileNameLength;
	(void) inFileName;
	(void) inWhichInfo;
	(void) inCatalogInfo;
	(void) inUsageFlags;
	if (outLabel)
		*outLabel = 0;
	if (!outIconRef)
		return paramErr;
	*outIconRef = NULL;
	// QUIRK: a NULL file reference is not an error (nothing is returned). Evidence: black-box observation on macOS
	// 10.14.4 (tier 2), probe ir5.c (F10). Test: iconref (test_quirk_file_info_null_ref).
	if (!inRef)
		return noErr;
	char path[PATH_MAX];
	if (!pathOfRef(inRef, path, sizeof(path)))
		return fnfErr;
	struct stat st;
	if (stat(path, &st) != 0)
		return fnfErr;
	CFDataRef classic = S_ISREG(st.st_mode) ? _LSCopyClassicIconData(path) : NULL;
	pthread_mutex_lock(&gLock);
	IconRef r;
	if (classic) {
		r = dataRef(classic);
		CFRelease(classic);
	} else if (S_ISDIR(st.st_mode)) {
		// A folder: the folder icon, but an object of its own, not the one GetIconRef returns for 'fldr'
		r = kindRef(kKindDirectory, 0, NULL, NULL, NULL, NULL, kGenericFolderIcon, NULL);
	} else {
		// The icon of a file kind is not the one that GetIconRefFromTypeInfo gives for the same extension
		// (probe ir4.c / ir5.c, F8/G rows; test: iconref test_type_info_and_files).
		const char *dot = strrchr(path, '.');
		const char *slash = strrchr(path, '/');
		if (dot && dot > slash + 1 && dot[1]) {
			CFStringRef ext = CFStringCreateWithCString(NULL, dot + 1, kCFStringEncodingUTF8);
			r = ext ? kindRef(kKindFileExtension, 0, ext, NULL, NULL, NULL, 0, NULL) : NULL;
			if (ext)
				CFRelease(ext);
		} else {
			r = kindRef(kKindUnknown, 0, NULL, NULL, NULL, NULL, 0, NULL);
		}
	}
	if (r)
		r->owners++;
	pthread_mutex_unlock(&gLock);
	*outIconRef = r;
	return r ? noErr : memFullErr;
}

OSErr GetIconRefFromFolder(SInt16 vRefNum, SInt32 parentFolderID, SInt32 folderID, SInt8 attributes, SInt8 accessPrivileges, IconRef *theIconRef)
{
	(void) attributes;
	(void) accessPrivileges;
	if (!theIconRef || vRefNum > 0 || folderID <= 0 || parentFolderID < 0)
		return paramErr;
	pthread_mutex_lock(&gLock);
	IconRef r = typeRef(kGenericFolderIcon);
	if (r)
		r->owners++;
	pthread_mutex_unlock(&gLock);
	*theIconRef = r;
	return r ? noErr : memFullErr;
}

// ------------------------------------------------------------------------------------------------- families

// The icon of the data; equal data gives the same icon. The caller holds the lock.
static IconRef dataRef(CFDataRef data)
{
	return kindRef(kKindData, 0, NULL, data, NULL, NULL, 0, NULL);
}

OSStatus GetIconRefFromIconFamilyPtr(const IconFamilyResource *inIconFamilyPtr, Size inSize, IconRef *outIconRef)
{
	if (!outIconRef || !inIconFamilyPtr || inSize < 8)
		return paramErr;
	CFDataRef d = familyData(inIconFamilyPtr, (size_t) inSize);
	if (!d)
		return paramErr;
	pthread_mutex_lock(&gLock);
	// QUIRK: the icon is not counted as owned by the caller, a new one has no owners and an existing one keeps its
	// count. Evidence: black-box observation on macOS 10.14.4 (tier 2), probes ir1.c (F1) and ir3.c (R9..R13).
	// Test: iconref (test_quirk_family_ptr_owners).
	IconRef r = dataRef(d);
	pthread_mutex_unlock(&gLock);
	CFRelease(d);
	*outIconRef = r;
	return r ? noErr : memFullErr;
}

static OSErr registerData(OSType creator, OSType iconType, CFDataRef d, IconRef *theIconRef)
{
	(void) creator;
	pthread_mutex_lock(&gLock);
	IconRef r = dataRef(d);
	if (r) {
		r->owners++;
		// The registration is also counted on the icon of the type (see GetIconRef)
		IconRef t = typeRef(iconType);
		if (t)
			t->owners++;
	}
	pthread_mutex_unlock(&gLock);
	if (theIconRef)
		*theIconRef = r;
	return r ? noErr : memFullErr;
}

OSErr RegisterIconRefFromIconFamily(OSType creator, OSType iconType, IconFamilyHandle iconFamily, IconRef *theIconRef)
{
	CFDataRef d = familyOfHandle(iconFamily);
	if (!d)
		return paramErr;
	OSErr err = registerData(creator, iconType, d, theIconRef);
	CFRelease(d);
	return err;
}

OSStatus RegisterIconRefFromFSRef(OSType creator, OSType iconType, const FSRef *iconFile, IconRef *theIconRef)
{
	char path[PATH_MAX];
	if (!iconFile || !pathOfRef(iconFile, path, sizeof(path)))
		return paramErr;
	CFDataRef d = familyOfFile(path);
	if (!d) {
		// QUIRK: a file that holds no icon family is accepted; the icon has no data. Evidence: black-box observation
		// on macOS 10.14.4 (tier 2), probe ir5.c (F16). Test: iconref (test_quirk_register_non_icon_file).
		d = CFDataCreate(NULL, (const UInt8 *) "icns\0\0\0\10", 8);
	}
	CFStringRef key = CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8);
	pthread_mutex_lock(&gLock);
	// The icon of a file is identified by the file, so the same file gives the same icon and equal data in another
	// file or in a family does not
	IconRef r = key ? kindRef(kKindFile, 0, key, d, NULL, NULL, 0, NULL) : NULL;
	if (r) {
		r->owners++;
		IconRef t = typeRef(iconType);
		if (t)
			t->owners++;
	}
	pthread_mutex_unlock(&gLock);
	if (key)
		CFRelease(key);
	CFRelease(d);
	(void) creator;
	if (theIconRef)
		*theIconRef = r;
	return r ? noErr : memFullErr;
}

OSErr UnregisterIconRef(OSType creator, OSType iconType)
{
	(void) creator;
	// QUIRK: unregistering something that is not registered succeeds. Evidence: black-box observation on macOS
	// 10.14.4 (tier 2), probe ir1.c (D5, D6). Test: iconref (test_quirk_unregister_unknown).
	pthread_mutex_lock(&gLock);
	IconRef t = findEntry(kKindType, iconType, NULL, NULL, NULL, NULL);
	if (t && t->owners > 0)
		t->owners--;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

OSStatus ReadIconFromFSRef(const FSRef *ref, IconFamilyHandle *iconFamily)
{
	char path[PATH_MAX];
	if (!ref || !iconFamily || !pathOfRef(ref, path, sizeof(path)))
		return paramErr;
	struct stat st;
	if (stat(path, &st) != 0)
		return fnfErr;
	if (S_ISDIR(st.st_mode))
		return ioErr;
	CFDataRef d = familyOfFile(path);
	if (!d) {
		// QUIRK: a file that holds no icon family still succeeds; the family is empty. Evidence: black-box
		// observation on macOS 10.14.4 (tier 2), probe ir5.c (F14: rc 0). Test: iconref (test_quirk_register_non_icon_file).
		d = CFDataCreate(NULL, (const UInt8 *) "icns\0\0\0\10", 8);
	}
	IconFamilyHandle h = handleOfData(d);
	CFRelease(d);
	if (!h)
		return memFullErr;
	*iconFamily = h;
	return noErr;
}

// ------------------------------------------------------------------------------------------------- overrides, composites

OSErr OverrideIconRef(IconRef oldIconRef, IconRef newIconRef)
{
	if (!oldIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	if (newIconRef && newIconRef != oldIconRef) {
		// An override that would lead back to the icon is ignored
		IconRef p = newIconRef;
		int cycle = 0;
		for (int i = 0; p && i < 64; i++, p = p->override)
			if (p == oldIconRef)
				cycle = 1;
		if (!cycle) {
			oldIconRef->override = newIconRef;
			newIconRef->owners++;
		}
	}
	pthread_mutex_unlock(&gLock);
	return noErr;
}

OSErr RemoveIconRefOverride(IconRef theIconRef)
{
	if (!theIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	theIconRef->override = NULL;
	pthread_mutex_unlock(&gLock);
	return noErr;
}

OSErr UpdateIconRef(IconRef theIconRef)
{
	// QUIRK: not implemented by the system: always unimpErr (also for NULL). Evidence: black-box observation on
	// macOS 10.14.4 (tier 2), probe ir5.c (O2, O8). Test: iconref (test_quirk_unimplemented_calls).
	(void) theIconRef;
	return unimpErr;
}

OSErr CompositeIconRef(IconRef backgroundIconRef, IconRef foregroundIconRef, IconRef *compositeIconRef)
{
	if (!backgroundIconRef || !foregroundIconRef || !compositeIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	int created = 0;
	IconRef r = kindRef(kKindComposite, 0, NULL, NULL, backgroundIconRef, foregroundIconRef, 0, &created);
	if (r) {
		r->owners++;
		if (created)
			backgroundIconRef->owners++;
	}
	pthread_mutex_unlock(&gLock);
	*compositeIconRef = r;
	return r ? noErr : memFullErr;
}

OSErr IsIconRefComposite(IconRef compositeIconRef, IconRef *backgroundIconRef, IconRef *foregroundIconRef)
{
	if (!compositeIconRef)
		return paramErr;
	pthread_mutex_lock(&gLock);
	IconRef bg = compositeIconRef->background, fg = compositeIconRef->foreground;
	OSErr err = (bg && fg) ? noErr : paramErr;
	if (err == noErr) {
		bg->owners++;
		fg->owners++;
		if (backgroundIconRef)
			*backgroundIconRef = bg;
		if (foregroundIconRef)
			*foregroundIconRef = fg;
	}
	pthread_mutex_unlock(&gLock);
	return err;
}

// QUIRK: the volume-wide switch for custom icons and the flushing of the icon cache are not implemented by the
// system: they return unimpErr and leave the outputs alone. Evidence: black-box observation on macOS 10.14.4
// (tier 2), probe ir5.c (E and L rows). Test: iconref (test_quirk_unimplemented_calls).
OSErr SetCustomIconsEnabled(SInt16 vRefNum, Boolean enableCustomIcons)
{
	(void) vRefNum;
	(void) enableCustomIcons;
	return unimpErr;
}

OSErr GetCustomIconsEnabled(SInt16 vRefNum, Boolean *customIconsEnabled)
{
	(void) vRefNum;
	(void) customIconsEnabled;
	return unimpErr;
}

#ifndef __LP64__

OSErr FlushIconRefs(OSType creator, OSType iconType)
{
	(void) creator;
	(void) iconType;
	return unimpErr;
}

OSErr FlushIconRefsByVolume(SInt16 vRefNum)
{
	(void) vRefNum;
	return unimpErr;
}

// ------------------------------------------------------------------------------------------------- 32-bit FSSpec calls

OSErr GetIconRefFromFile(const FSSpec *theFile, IconRef *theIconRef, SInt16 *theLabel)
{
	FSRef ref;
	if (!theFile || !theIconRef)
		return paramErr;
	OSErr err = FSpMakeFSRef(theFile, &ref);
	if (err != noErr)
		return err;
	return (OSErr) GetIconRefFromFileInfo(&ref, 0, NULL, 0, NULL, 0, theIconRef, theLabel);
}

// The icns resource of a resource file, as icon family data
static CFDataRef familyOfResource(const FSSpec *file, SInt16 resourceID)
{
	SInt16 saved = CurResFile();
	SInt16 refNum = FSpOpenResFile(file, fsRdPerm);
	CFDataRef d = NULL;
	if (refNum >= 0) {
		UseResFile(refNum);
		Handle h = Get1Resource('icns', resourceID);
		if (h) {
			d = familyData(*h, (size_t) GetHandleSize(h));
			ReleaseResource(h);
		}
		CloseResFile(refNum);
		UseResFile(saved);
	}
	// QUIRK: a file without a resource file, a missing resource and an invalid one are not errors: the icon is made
	// without data. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), probe ir9.c (X3, X4, X6 rc 0).
	// Test: iconref (test_register_from_resource).
	if (!d)
		d = CFDataCreate(NULL, (const UInt8 *) "icns\0\0\0\10", 8);
	return d;
}

OSErr RegisterIconRefFromResource(OSType creator, OSType iconType, const FSSpec *resourceFile, SInt16 resourceID, IconRef *theIconRef)
{
	if (!resourceFile)
		return paramErr;
	CFDataRef d = familyOfResource(resourceFile, resourceID);
	if (!d)
		return memFullErr;
	OSErr err = registerData(creator, iconType, d, theIconRef);
	CFRelease(d);
	return err;
}

OSErr RegisterIconRefFromIconFile(OSType creator, OSType iconType, const FSSpec *iconFile, IconRef *theIconRef)
{
	FSRef ref;
	if (!iconFile)
		return paramErr;
	// QUIRK: a missing file is paramErr. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2), probe ir9.c (W9).
	// Test: iconref (test_icon_files).
	if (FSpMakeFSRef(iconFile, &ref) != noErr)
		return paramErr;
	return (OSErr) RegisterIconRefFromFSRef(creator, iconType, &ref, theIconRef);
}

OSErr OverrideIconRefFromResource(IconRef theIconRef, const FSSpec *resourceFile, SInt16 resourceID)
{
	if (!theIconRef || !resourceFile)
		return paramErr;
	CFDataRef d = familyOfResource(resourceFile, resourceID);
	if (!d)
		return memFullErr;
	pthread_mutex_lock(&gLock);
	IconRef r = dataRef(d);
	pthread_mutex_unlock(&gLock);
	CFRelease(d);
	return r ? OverrideIconRef(theIconRef, r) : memFullErr;
}

OSErr ReadIconFile(const FSSpec *iconFile, IconFamilyHandle *iconFamily)
{
	FSRef ref;
	if (!iconFile || !iconFamily)
		return paramErr;
	OSErr err = FSpMakeFSRef(iconFile, &ref);
	if (err != noErr)
		return err;
	return (OSErr) ReadIconFromFSRef(&ref, iconFamily);
}

OSErr WriteIconFile(IconFamilyHandle iconFamily, const FSSpec *iconFile)
{
	char path[PATH_MAX];
	FSRef ref;
	if (!iconFile)
		return paramErr;
	CFDataRef d = familyOfHandle(iconFamily);
	// QUIRK: an invalid or NULL family is noIconDataAvailableErr, not paramErr. Evidence: black-box observation on macOS
	// 10.14.4 i386 (tier 2), probe ir9.c (W5, W6). Test: iconref (test_icon_files).
	if (!d)
		return noIconDataAvailableErr;
	OSErr err = FSpMakeFSRef(iconFile, &ref);
	if (err == fnfErr) {
		err = FSpCreate(iconFile, 'icns', 'icns', smSystemScript);
		if (err == noErr)
			err = FSpMakeFSRef(iconFile, &ref);
	}
	if (err == noErr && !pathOfRef(&ref, path, sizeof(path)))
		err = paramErr;
	if (err == noErr) {
		int fd = open(path, O_WRONLY | O_TRUNC);
		if (fd < 0 || write(fd, CFDataGetBytePtr(d), (size_t) CFDataGetLength(d)) != CFDataGetLength(d))
			err = ioErr;
		if (fd >= 0)
			close(fd);
	}
	CFRelease(d);
	return err;
}

#endif /* !__LP64__ */

// ------------------------------------------------------------------------------------------------- SPI

OSStatus _LSIconRefCopyContent(IconRef icon, CFDataRef *family, OSType *standardType, IconRef *background, IconRef *foreground)
{
	if (family)
		*family = NULL;
	if (standardType)
		*standardType = 0;
	if (background)
		*background = NULL;
	if (foreground)
		*foreground = NULL;
	if (!icon)
		return noErr;
	pthread_mutex_lock(&gLock);
	IconRef r = icon;
	for (int i = 0; r->override && i < 64; i++)
		r = r->override;
	if (r->background && r->foreground) {
		if (background)
			*background = r->background;
		if (foreground)
			*foreground = r->foreground;
	} else if (r->family) {
		if (family)
			*family = CFRetain(r->family);
	} else if (standardType) {
		*standardType = r->standardType;
	}
	pthread_mutex_unlock(&gLock);
	return noErr;
}
