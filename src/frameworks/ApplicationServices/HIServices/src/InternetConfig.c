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

/*
 * Internet Config (InternetConfig.h). Preferences are kept in the user's com.apple.internetconfig domain; URL
 * helpers come from Launch Services and URLs are opened through it.
 *
 * "Observed" below means: black-box calls of the public API on macOS 26.7.3 and Mac OS X 10.14.4.
 */

#include <HIServices/InternetConfig.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/MacErrors.h>
#include <LaunchServices/LaunchServices.h>
#include <ctype.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define IC_DOMAIN CFSTR("com.apple.internetconfig")
#define IC_PREFS CFSTR("Preferences")
#define IC_SEED CFSTR("Seed")
#define IC_MAGIC 0x49436E73 /* 'ICns' */

struct OpaqueICInstance {
	UInt32 magic;
	OSType signature;
	ICPerm perm;
	Boolean begun;
};

static int valid(ICInstance inst)
{
	return inst != NULL && inst->magic == IC_MAGIC;
}

OSStatus ICStart(ICInstance *inst, OSType signature)
{
	if (inst == NULL)
		return paramErr;
	*inst = calloc(1, sizeof(**inst));
	if (*inst == NULL)
		return memFullErr;
	(*inst)->magic = IC_MAGIC;
	(*inst)->signature = signature;
	return noErr;
}

OSStatus ICStop(ICInstance inst)
{
	if (!valid(inst))
		return paramErr;
	inst->magic = 0;
	free(inst);
	return noErr;
}

OSStatus ICGetVersion(ICInstance inst, long whichVersion, UInt32 *version)
{
	if (!valid(inst) || version == NULL)
		return paramErr;
	if (whichVersion == 0)
		*version = kICComponentInterfaceVersion;
	else if (whichVersion == 1) {
		/* a NumVersion record, 2.5 final release, the value observed: its bytes are the same for either byte order */
		static const UInt8 numVersion[4] = { 0x02, 0x50, 0x80, 0x00 };
		memcpy(version, numVersion, sizeof numVersion);
	} else
		return paramErr;
	return noErr;
}

static void copyPascal(Str255 to, const char *from)
{
	size_t n = strlen(from);
	if (n > 255)
		n = 255;
	to[0] = (UInt8)n;
	memcpy(to + 1, from, n);
}

OSStatus ICGetConfigName(ICInstance inst, Boolean longname, Str255 name)
{
	(void)longname;
	if (!valid(inst) || name == NULL)
		return paramErr;
	copyPascal(name, "Internet Preferences");
	return noErr;
}

/* Byte order. The values a program passes hold native integers, and the same preferences are read by programs of both
   byte orders (the ppc slice of this library is big-endian), so the structured values are stored big-endian. */

static void swapBytes(UInt8 *p, int n)
{
	for (int i = 0; i < n / 2; i++) {
		UInt8 t = p[i];
		p[i] = p[n - 1 - i];
		p[n - 1 - i] = t;
	}
}

static int hasPrefix(ConstStr255Param key, const char *prefix)
{
	size_t n = strlen(prefix);
	return key[0] >= n && memcmp(key + 1, prefix, n) == 0;
}

static int isKey(ConstStr255Param key, const char *name)
{
	return key[0] == strlen(name) && hasPrefix(key, name);
}

/* Converts a value between the byte order of this process and the stored one; toStored says which way */
static void convertValue(ConstStr255Param key, UInt8 *buf, long len, int toStored)
{
#if __LITTLE_ENDIAN__
	if (isKey(key, "Mapping")) {
		long off = 0;
		while (off + kICMapFixedLength <= len) {
			SInt16 total;
			memcpy(&total, buf + off, 2);
			if (!toStored)
				swapBytes((UInt8 *)&total, 2);
			for (int i = 0; i < 6; i += 2)
				swapBytes(buf + off + i, 2);
			for (int i = 6; i < kICMapFixedLength; i += 4)
				swapBytes(buf + off + i, 4);
			if (total < kICMapFixedLength)
				break;
			off += total;
		}
	} else if (hasPrefix(key, "Helper\245")) {
		if (len >= 4)
			swapBytes(buf, 4);
	} else if (hasPrefix(key, "HelperList\245")) {
		if (len >= 2) {
			swapBytes(buf, 2);
			for (long off = 2; off + 4 <= len; off += sizeof(ICAppSpec))
				swapBytes(buf + off, 4);
		}
	}
#else
	(void)key;
	(void)buf;
	(void)len;
	(void)toStored;
#endif
}

/* The default file mappings: common types, each with the program macOS conventionally uses for it */
static const struct mapping {
	OSType type, creator, post;
	SInt32 flags;
	const char *extension, *application, *mime, *name;
} defaultMappings[] = {
	{ 'TEXT', 'ttxt', '????', 4, ".txt", "TextEdit", "text/plain", "ASCII Text" },
	{ 'TEXT', 'ttxt', '????', 4, ".html", "TextEdit", "text/html", "HyperText" },
	{ 'TEXT', 'ttxt', '????', 4, ".htm", "TextEdit", "text/html", "HyperText" },
	{ 'RTF ', 'ttxt', '????', 4, ".rtf", "TextEdit", "application/rtf", "Rich Text" },
	{ 'JPEG', 'prvw', '????', 5, ".jpg", "Preview", "image/jpeg", "JPEG Picture" },
	{ 'JPEG', 'prvw', '????', 5, ".jpeg", "Preview", "image/jpeg", "JPEG Picture" },
	{ 'GIFf', 'prvw', '????', 5, ".gif", "Preview", "image/gif", "GIF Picture" },
	{ 'PNGf', 'prvw', '????', 5, ".png", "Preview", "image/png", "Portable Network Graphic" },
	{ 'TIFF', 'prvw', '????', 5, ".tif", "Preview", "image/tiff", "TIFF Picture" },
	{ 'PDF ', 'prvw', 'prvw', 13, ".pdf", "Preview", "application/pdf", "Portable Document Format" },
	{ 'ZIP ', '????', '????', 13, ".zip", "", "application/zip", "Zip Archive" },
	{ 'Gzip', '????', '????', 13, ".gz", "", "application/x-gzip", "Gzip Archive" },
	{ 'SITD', '????', '????', 13, ".sit", "", "application/x-stuffit", "StuffIt Archive" },
	{ 'TEXT', '????', '????', 12, ".hqx", "", "application/mac-binhex40", "BinHex" },
	{ 'MPG3', 'hook', 'hook', 5, ".mp3", "iTunes", "audio/mpeg", "MPEG Layer 3 Audio" },
	{ 'MooV', 'TVOD', '????', 5, ".mov", "QuickTime Player", "video/quicktime", "QuickTime Movie" }
};

static void appendPascal(UInt8 **p, const UInt8 *s)
{
	memcpy(*p, s, s[0] + 1);
	*p += s[0] + 1;
}

/* A mappings database record: the fixed part, five packed Pascal strings, then user data. Returns its length. */
static long packEntry(const ICMapEntry *e, UInt8 *out, const UInt8 *user, long userLen)
{
	const UInt8 *strings[5] = { e->extension, e->creatorAppName, e->postAppName, e->MIMEType, e->entryName };
	long total = kICMapFixedLength + userLen;
	for (int i = 0; i < 5; i++)
		total += strings[i][0] + 1;
	if (out != NULL) {
		SInt16 head[3] = { (SInt16)total, kICMapFixedLength, e->version };
		UInt32 rest[4] = { e->fileType, e->fileCreator, e->postCreator, (UInt32)e->flags };
		UInt8 *p = out + kICMapFixedLength;
		memcpy(out, head, sizeof head);
		memcpy(out + 6, rest, sizeof rest);
		for (int i = 0; i < 5; i++)
			appendPascal(&p, strings[i]);
		if (userLen > 0)
			memcpy(p, user, userLen);
	}
	return total;
}

/* Reads the record at pos; returns its length and where its user data begins, or 0 if there is no valid record */
static long unpackEntry(const UInt8 *data, long len, long pos, ICMapEntry *e, long *userOffset)
{
	if (pos < 0 || pos + kICMapFixedLength > len)
		return 0;
	SInt16 head[3];
	UInt32 rest[4];
	memcpy(head, data + pos, sizeof head);
	memcpy(rest, data + pos + 6, sizeof rest);
	long total = head[0], fixed = head[1];
	if (fixed < kICMapFixedLength || total < fixed + 5 || pos + total > len)
		return 0;
	ICMapEntry local;
	memset(&local, 0, sizeof local);
	local.totalLength = head[0];
	local.fixedLength = head[1];
	local.version = head[2];
	local.fileType = rest[0];
	local.fileCreator = rest[1];
	local.postCreator = rest[2];
	local.flags = (SInt32)rest[3];
	UInt8 *strings[5] = { local.extension, local.creatorAppName, local.postAppName, local.MIMEType, local.entryName };
	long off = fixed;
	for (int i = 0; i < 5; i++) {
		if (off >= total || off + 1 + data[pos + off] > total)
			return 0;
		memcpy(strings[i], data + pos + off, 1 + data[pos + off]);
		off += 1 + data[pos + off];
	}
	if (e != NULL)
		*e = local;
	if (userOffset != NULL)
		*userOffset = pos + off;
	return total;
}

static CFDataRef copyDefaultMapping(void)
{
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	for (size_t i = 0; i < sizeof defaultMappings / sizeof defaultMappings[0]; i++) {
		const struct mapping *m = &defaultMappings[i];
		ICMapEntry e;
		memset(&e, 0, sizeof e);
		e.fileType = m->type;
		e.fileCreator = m->creator;
		e.postCreator = m->post;
		e.flags = m->flags;
		copyPascal(e.extension, m->extension);
		copyPascal(e.creatorAppName, m->application);
		copyPascal(e.MIMEType, m->mime);
		copyPascal(e.entryName, m->name);
		UInt8 packed[sizeof(ICMapEntry)];
		CFDataAppendBytes(data, packed, packEntry(&e, packed, NULL, 0));
	}
	return data;
}

static CFStringRef copyKeyString(ConstStr255Param key)
{
	return CFStringCreateWithPascalString(NULL, key, kCFStringEncodingMacRoman);
}

static CFDictionaryRef copyStoredPrefs(void)
{
	CFPreferencesAppSynchronize(IC_DOMAIN);
	CFPropertyListRef prefs = CFPreferencesCopyAppValue(IC_PREFS, IC_DOMAIN);
	if (prefs != NULL && CFGetTypeID(prefs) != CFDictionaryGetTypeID()) {
		CFRelease(prefs);
		prefs = NULL;
	}
	if (prefs == NULL)
		prefs = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	return prefs;
}

static long currentSeed(void)
{
	long seed = 0;
	CFPreferencesAppSynchronize(IC_DOMAIN);
	CFPropertyListRef value = CFPreferencesCopyAppValue(IC_SEED, IC_DOMAIN);
	if (value != NULL) {
		if (CFGetTypeID(value) == CFNumberGetTypeID())
			CFNumberGetValue(value, kCFNumberLongType, &seed);
		CFRelease(value);
	}
	return seed;
}

static OSStatus storePrefs(CFDictionaryRef prefs)
{
	long seed = currentSeed() + 1;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberLongType, &seed);
	CFPreferencesSetAppValue(IC_PREFS, prefs, IC_DOMAIN);
	CFPreferencesSetAppValue(IC_SEED, number, IC_DOMAIN);
	CFRelease(number);
	return CFPreferencesAppSynchronize(IC_DOMAIN) ? noErr : icPermErr;
}

/* The application Launch Services has for a URL scheme, as an ICAppSpec */
static int helperForScheme(CFStringRef scheme, ICAppSpec *spec)
{
	CFStringRef bundleID = LSCopyDefaultHandlerForURLScheme(scheme);
	if (bundleID == NULL)
		return 0;
	CFArrayRef apps = LSCopyApplicationURLsForBundleIdentifier(bundleID, NULL);
	CFRelease(bundleID);
	if (apps == NULL || CFArrayGetCount(apps) == 0) {
		if (apps != NULL)
			CFRelease(apps);
		return 0;
	}
	CFURLRef app = CFArrayGetValueAtIndex(apps, 0);
	OSType creator = '????';
	CFStringRef name = NULL;
	CFBundleRef bundle = CFBundleCreate(NULL, app);
	if (bundle != NULL) {
		UInt32 packageType = 0, packageCreator = 0;
		CFBundleGetPackageInfo(bundle, &packageType, &packageCreator);
		if (packageCreator != 0)
			creator = packageCreator;
		name = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
		if (name != NULL && CFGetTypeID(name) == CFStringGetTypeID())
			CFRetain(name);
		else
			name = NULL;
		CFRelease(bundle);
	}
	if (name == NULL) {
		CFURLRef bare = CFURLCreateCopyDeletingPathExtension(NULL, app);
		name = CFURLCopyLastPathComponent(bare);
		CFRelease(bare);
	}
	memset(spec, 0, sizeof(*spec));
	spec->fCreator = creator;
	if (name != NULL) {
		CFStringGetPascalString(name, spec->name, sizeof spec->name, kCFStringEncodingMacRoman);
		CFRelease(name);
	}
	CFRelease(apps);
	return 1;
}

static CFDataRef copyRealName(void)
{
	struct passwd *pw = getpwuid(getuid());
	if (pw == NULL || pw->pw_gecos == NULL || pw->pw_gecos[0] == '\0' || pw->pw_gecos[0] == ',')
		return NULL;
	CFStringRef full = CFStringCreateWithBytes(NULL, (const UInt8 *)pw->pw_gecos, strcspn(pw->pw_gecos, ","),
		kCFStringEncodingUTF8, false);
	Str255 p;
	CFDataRef data = NULL;
	if (full != NULL && CFStringGetPascalString(full, p, sizeof p, kCFStringEncodingMacRoman))
		data = CFDataCreate(NULL, p, p[0] + 1);
	if (full != NULL)
		CFRelease(full);
	return data;
}

/*
 * The value of a preference in this process's byte order, retained, with its attributes. A URL scheme that has an
 * application is Launch Services' to say and locked (observed); otherwise what was set, otherwise a default.
 */
static CFDataRef copyPref(CFDictionaryRef stored, ConstStr255Param key, ICAttr *attr)
{
	*attr = 0;
	if (hasPrefix(key, "Helper\245")) {
		CFStringRef scheme = CFStringCreateWithBytes(NULL, key + 8, key[0] - 7, kCFStringEncodingMacRoman, false);
		ICAppSpec spec;
		int found = scheme != NULL && helperForScheme(scheme, &spec);
		if (scheme != NULL)
			CFRelease(scheme);
		if (found) {
			*attr = kICAttrLockedMask;
			return CFDataCreate(NULL, (const UInt8 *)&spec, sizeof spec);
		}
	}
	CFStringRef name = copyKeyString(key);
	CFDictionaryRef entry = name != NULL ? CFDictionaryGetValue(stored, name) : NULL;
	if (name != NULL)
		CFRelease(name);
	if (entry != NULL && CFGetTypeID(entry) == CFDictionaryGetTypeID()) {
		CFDataRef data = CFDictionaryGetValue(entry, CFSTR("Data"));
		CFNumberRef number = CFDictionaryGetValue(entry, CFSTR("Attr"));
		SInt32 value = 0;
		if (number != NULL && CFGetTypeID(number) == CFNumberGetTypeID())
			CFNumberGetValue(number, kCFNumberSInt32Type, &value);
		if (data != NULL && CFGetTypeID(data) == CFDataGetTypeID()) {
			CFMutableDataRef copy = CFDataCreateMutableCopy(NULL, 0, data);
			convertValue(key, CFDataGetMutableBytePtr(copy), CFDataGetLength(copy), 0);
			*attr = (ICAttr)value;
			return copy;
		}
	}
	if (isKey(key, "Mapping"))
		return copyDefaultMapping();
	if (isKey(key, "RealName"))
		return copyRealName();
	if (isKey(key, "WWWHomePage")) {
		/* GUESS: macOS has its vendor's page here (observed); ours is the project's */
		static const char page[] = "\x1ahttps://www.darlinghq.org/";
		return CFDataCreate(NULL, (const UInt8 *)page, 1 + page[0]);
	}
	return NULL;
}

static CFDataRef copyCurrentPref(ConstStr255Param key, ICAttr *attr)
{
	CFDictionaryRef stored = copyStoredPrefs();
	CFDataRef data = copyPref(stored, key, attr);
	CFRelease(stored);
	return data;
}

OSStatus ICGetSeed(ICInstance inst, long *seed)
{
	if (!valid(inst) || seed == NULL)
		return paramErr;
	*seed = currentSeed();
	return noErr;
}

OSStatus ICGetPerm(ICInstance inst, ICPerm *perm)
{
	if (!valid(inst) || perm == NULL)
		return paramErr;
	*perm = inst->begun ? inst->perm : icNoPerm;
	return noErr;
}

OSStatus ICBegin(ICInstance inst, ICPerm perm)
{
	if (!valid(inst) || (perm != icReadOnlyPerm && perm != icReadWritePerm))
		return paramErr;
	inst->begun = true;
	inst->perm = perm;
	return noErr;
}

OSStatus ICEnd(ICInstance inst)
{
	if (!valid(inst) || !inst->begun)
		return paramErr;
	inst->begun = false;
	return noErr;
}

OSStatus ICGetPref(ICInstance inst, ConstStr255Param key, ICAttr *attr, void *buf, long *size)
{
	if (!valid(inst) || key == NULL || key[0] == 0 || size == NULL)
		return paramErr;
	ICAttr value;
	CFDataRef data = copyCurrentPref(key, &value);
	if (data == NULL) {
		if (attr != NULL)
			*attr = kICAttrNoChange;
		*size = 0;
		return icPrefNotFoundErr;
	}
	long length = CFDataGetLength(data), room = *size;
	OSStatus status = noErr;
	if (attr != NULL)
		*attr = value;
	if (buf != NULL) {
		if (room < length)
			status = icTruncatedErr;
		if (room > 0)
			memcpy(buf, CFDataGetBytePtr(data), room < length ? room : length);
	}
	*size = length;
	CFRelease(data);
	return status;
}

/*
 * QUIRK: writing in a session begun read-only succeeds, although the documentation of the permissions suggests it
 * would be refused. Evidence: ICSetPref and ICDeletePref return noErr after ICBegin(icReadOnlyPerm) on macOS 26.7.3
 * and 10.14.4 (tier 2). Test: internetconfig (read-only session).
 */
OSStatus ICSetPref(ICInstance inst, ConstStr255Param key, ICAttr attr, const void *buf, long size)
{
	if (!valid(inst) || key == NULL || key[0] == 0 || (buf != NULL && size < 0))
		return paramErr;
	CFDictionaryRef stored = copyStoredPrefs();
	ICAttr oldAttr;
	CFDataRef old = copyPref(stored, key, &oldAttr);
	OSStatus status = noErr;
	CFDataRef data = NULL;

	/* a locked preference keeps its value; new attributes without the lock bit unlock it, except a helper that
	   Launch Services provides */
	if (old != NULL && (oldAttr & kICAttrLockedMask) && (hasPrefix(key, "Helper\245") || attr == (ICAttr)kICAttrNoChange
		|| (attr & kICAttrLockedMask)))
		status = icPermErr;
	if (status == noErr) {
		if (buf != NULL) {
			CFMutableDataRef bytes = CFDataCreateMutable(NULL, 0);
			CFDataAppendBytes(bytes, buf, size);
			convertValue(key, CFDataGetMutableBytePtr(bytes), size, 1);
			data = bytes;
		} else {
			CFMutableDataRef bytes = old != NULL ? CFDataCreateMutableCopy(NULL, 0, old) : CFDataCreateMutable(NULL, 0);
			convertValue(key, CFDataGetMutableBytePtr(bytes), CFDataGetLength(bytes), 1);
			data = bytes;
		}
		SInt32 value = attr == (ICAttr)kICAttrNoChange ? (old != NULL ? (SInt32)oldAttr : 0) : (SInt32)attr;
		CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &value);
		const void *keys[2] = { CFSTR("Data"), CFSTR("Attr") };
		const void *values[2] = { data, number };
		CFDictionaryRef entry = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CFMutableDictionaryRef prefs = CFDictionaryCreateMutableCopy(NULL, 0, stored);
		CFStringRef name = copyKeyString(key);
		CFDictionarySetValue(prefs, name, entry);
		status = storePrefs(prefs);
		CFRelease(name);
		CFRelease(prefs);
		CFRelease(entry);
		CFRelease(number);
		CFRelease(data);
	}
	if (old != NULL)
		CFRelease(old);
	CFRelease(stored);
	return status;
}

OSStatus ICDeletePref(ICInstance inst, ConstStr255Param key)
{
	if (!valid(inst) || key == NULL || key[0] == 0)
		return paramErr;
	CFDictionaryRef stored = copyStoredPrefs();
	CFStringRef name = copyKeyString(key);
	OSStatus status = icPrefNotFoundErr;
	if (name != NULL && CFDictionaryContainsKey(stored, name)) {
		CFMutableDictionaryRef prefs = CFDictionaryCreateMutableCopy(NULL, 0, stored);
		CFDictionaryRemoveValue(prefs, name);
		status = storePrefs(prefs);
		CFRelease(prefs);
	}
	if (name != NULL)
		CFRelease(name);
	CFRelease(stored);
	return status;
}

static OSStatus fillHandle(Handle h, CFDataRef data)
{
	long length = data != NULL ? CFDataGetLength(data) : 0;
	SetHandleSize(h, length);
	if (GetHandleSize(h) != length)
		return memFullErr;
	if (length > 0)
		memcpy(*h, CFDataGetBytePtr(data), length);
	return noErr;
}

OSStatus ICFindPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr *attr, Handle prefh)
{
	if (!valid(inst) || key == NULL || key[0] == 0 || prefh == NULL)
		return paramErr;
	ICAttr value;
	CFDataRef data = copyCurrentPref(key, &value);
	OSStatus status = fillHandle(prefh, data);
	if (attr != NULL)
		*attr = data != NULL ? value : (ICAttr)kICAttrNoChange;
	if (data == NULL)
		return icPrefNotFoundErr;
	CFRelease(data);
	return status;
}

OSStatus ICGetPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr *attr, Handle *prefh)
{
	if (prefh == NULL)
		return paramErr;
	*prefh = NewHandle(0);
	if (*prefh == NULL)
		return memFullErr;
	OSStatus status = ICFindPrefHandle(inst, key, attr, *prefh);
	if (status != noErr) {
		DisposeHandle(*prefh);
		*prefh = NULL;
	}
	return status;
}

OSStatus ICSetPrefHandle(ICInstance inst, ConstStr255Param key, ICAttr attr, Handle prefh)
{
	if (prefh == NULL)
		return ICSetPref(inst, key, attr, NULL, 0);
	return ICSetPref(inst, key, attr, *prefh, GetHandleSize(prefh));
}

OSStatus ICGetDefaultPref(ICInstance inst, ConstStr255Param key, Handle prefh)
{
	if (!valid(inst) || key == NULL || prefh == NULL)
		return paramErr;
	/* observed: no default is reported, not even for a key that has a value */
	return icPrefNotFoundErr;
}

static int compareKeys(const void *a, const void *b)
{
	return (int)CFStringCompare(*(const CFStringRef *)a, *(const CFStringRef *)b, 0);
}

/* The keys that have a value: what was set, the defaults and the schemes that have an application */
static CFArrayRef copyKeys(void)
{
	CFDictionaryRef stored = copyStoredPrefs();
	CFMutableSetRef set = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
	CFIndex n = CFDictionaryGetCount(stored);
	const void **keys = malloc((n + 1) * sizeof(*keys));
	CFDictionaryGetKeysAndValues(stored, keys, NULL);
	for (CFIndex i = 0; i < n; i++)
		CFSetAddValue(set, keys[i]);
	free(keys);

	static const char *const defaults[] = { "Mapping", "RealName", "WWWHomePage", "Helper\245file", "Helper\245ftp",
		"Helper\245http", "Helper\245https", "Helper\245mailto", "Helper\245telnet" };
	for (size_t i = 0; i < sizeof defaults / sizeof defaults[0]; i++) {
		Str255 key;
		copyPascal(key, defaults[i]);
		ICAttr attr;
		CFDataRef data = copyPref(stored, key, &attr);
		if (data != NULL) {
			CFStringRef name = copyKeyString(key);
			CFSetAddValue(set, name);
			CFRelease(name);
			CFRelease(data);
		}
	}
	CFRelease(stored);

	CFIndex count = CFSetGetCount(set);
	const void **values = malloc((count + 1) * sizeof(*values));
	CFSetGetValues(set, values);
	qsort(values, count, sizeof(*values), compareKeys);
	CFArrayRef result = CFArrayCreate(NULL, values, count, &kCFTypeArrayCallBacks);
	free(values);
	CFRelease(set);
	return result;
}

OSStatus ICCountPref(ICInstance inst, long *count)
{
	if (!valid(inst) || count == NULL)
		return paramErr;
	CFArrayRef keys = copyKeys();
	*count = CFArrayGetCount(keys);
	CFRelease(keys);
	return noErr;
}

/*
 * QUIRK: an index past the last key is paramErr, not icPrefNotFoundErr as the header comment says. Evidence:
 * black-box observation on macOS 26.7.3 and 10.14.4 (tier 2). Test: internetconfig (index past the end).
 */
OSStatus ICGetIndPref(ICInstance inst, long index, Str255 key)
{
	if (!valid(inst) || key == NULL || index < 1)
		return paramErr;
	CFArrayRef keys = copyKeys();
	OSStatus status = paramErr;
	if (index <= CFArrayGetCount(keys)) {
		CFStringGetPascalString(CFArrayGetValueAtIndex(keys, index - 1), key, sizeof(Str255), kCFStringEncodingMacRoman);
		status = noErr;
	}
	CFRelease(keys);
	return status;
}

OSStatus ICEditPreferences(ICInstance inst, ConstStr255Param key)
{
	(void)key;
	if (!valid(inst))
		return paramErr;
	/* there is no preference editor */
	return kLSApplicationNotFoundErr;
}

/* URL parsing */

static int isSpaceChar(UInt8 c)
{
	return c <= ' ';
}

/*
 * The URL in the selection, or around the insertion point. Behaviour as observed: the word around an insertion point
 * is taken, outer white space and enclosing brackets are dropped (inside <> also the "URL:" tag and all white space,
 * RFC 1738's appendix), a "www." name gets http://, and another name without a scheme gets the hint's.
 */
static OSStatus parseURL(ConstStr255Param hint, const UInt8 *text, long len, long *selStart, long *selEnd,
	UInt8 **outURL, long *outLength)
{
	long start = *selStart, end = *selEnd;
	if (start < 0 || end < start || end > len)
		return icNoURLErr;
	int insertion = start == end;
	if (insertion) {
		if (start > 0 && (start == len || isSpaceChar(text[start])))
			start--;
		if (start >= len || isSpaceChar(text[start]))
			return icNoURLErr;
		end = start;
		while (start > 0 && !isSpaceChar(text[start - 1]))
			start--;
		while (end < len && !isSpaceChar(text[end]))
			end++;
	} else {
		while (start < end && isSpaceChar(text[start]))
			start++;
		while (end > start && isSpaceChar(text[end - 1]))
			end--;
	}
	*selStart = start;
	*selEnd = end;

	/* the hint's scheme and "://" are at most this long */
	size_t room = (size_t)(end - start) + hint[0] + 16;
	UInt8 *url = malloc(room);
	if (url == NULL)
		return memFullErr;
	long a = start, b = end, n = 0;
	int bracketed = b - a >= 2 && text[a] == '<' && text[b - 1] == '>';
	if (bracketed || (b - a >= 2 && ((text[a] == '(' && text[b - 1] == ')') || (text[a] == '"' && text[b - 1] == '"')))) {
		a++;
		b--;
	}
	if (bracketed && b - a >= 4 && strncasecmp((const char *)text + a, "URL:", 4) == 0)
		a += 4;
	for (long i = a; i < b; i++)
		if (!bracketed || !isSpaceChar(text[i]))
			url[n++] = text[i];
	if (insertion)
		while (n > 0 && strchr(".,;:!?)>\"'", url[n - 1]) != NULL)
			n--;

	const char *prefix = "";
	size_t prefixLength = 0, hintLength = hint[0];
	char scheme[260] = "";
	if (n > 0 && memchr(url, ':', n) == NULL) {
		if (n > 4 && strncasecmp((const char *)url, "www.", 4) == 0)
			prefix = "http://";
		else {
			if (hintLength > 0 && hint[hintLength] == ':')
				hintLength--;
			if (hintLength == 0) {
				free(url);
				return icNoURLErr;
			}
			memcpy(scheme, hint + 1, hintLength);
			scheme[hintLength] = ':';
			scheme[hintLength + 1] = '\0';
			prefix = scheme;
		}
		prefixLength = strlen(prefix);
	}
	if (n == 0) {
		free(url);
		return icNoURLErr;
	}
	memmove(url + prefixLength, url, n);
	memcpy(url, prefix, prefixLength);
	*outURL = url;
	*outLength = n + (long)prefixLength;
	return noErr;
}

static int badText(ICInstance inst, ConstStr255Param hint, const void *data, long len, long *selStart, long *selEnd)
{
	return !valid(inst) || hint == NULL || data == NULL || len < 0 || selStart == NULL || selEnd == NULL;
}

OSStatus ICParseURL(ICInstance inst, ConstStr255Param hint, const void *data, long len, long *selStart, long *selEnd,
	Handle url)
{
	if (badText(inst, hint, data, len, selStart, selEnd))
		return paramErr;
	UInt8 *text;
	long length;
	OSStatus status = parseURL(hint, data, len, selStart, selEnd, &text, &length);
	if (status != noErr)
		return status;
	if (url == NULL)
		status = paramErr;
	else {
		SetHandleSize(url, length);
		if (GetHandleSize(url) != length)
			status = memFullErr;
		else
			memcpy(*url, text, length);
	}
	free(text);
	return status;
}

OSStatus ICLaunchURL(ICInstance inst, ConstStr255Param hint, const void *data, long len, long *selStart, long *selEnd)
{
	if (badText(inst, hint, data, len, selStart, selEnd))
		return paramErr;
	UInt8 *text;
	long length;
	OSStatus status = parseURL(hint, data, len, selStart, selEnd, &text, &length);
	if (status == icNoURLErr) {
		/*
		 * QUIRK: a text without a URL is icPrefNotFoundErr here, although ICParseURL reports icNoURLErr for it.
		 * Evidence: black-box observation on Mac OS X 10.14.4 (tier 2; 26.7.3 returns paramErr).
		 * Test: internetconfig (launch without URL).
		 */
		return icPrefNotFoundErr;
	}
	if (status != noErr)
		return status;
	CFStringRef string = CFStringCreateWithBytes(NULL, text, length, kCFStringEncodingMacRoman, false);
	free(text);
	if (string == NULL)
		return icNoURLErr;
	/* keeps escapes and delimiters that are there, escapes spaces and other characters a URL can't hold */
	CFStringRef escaped = CFURLCreateStringByAddingPercentEscapes(NULL, string, CFSTR("%#[]"), NULL, kCFStringEncodingUTF8);
	CFURLRef url = escaped != NULL ? CFURLCreateWithString(NULL, escaped, NULL) : NULL;
	CFRelease(string);
	if (escaped != NULL)
		CFRelease(escaped);
	if (url == NULL)
		return icNoURLErr;
	status = LSOpenCFURLRef(url, NULL);
	CFRelease(url);
	/* observed: a scheme nothing handles is a helper preference that is not there */
	return status == kLSApplicationNotFoundErr ? icPrefNotFoundErr : status;
}

OSStatus ICCreateGURLEvent(ICInstance inst, OSType helperCreator, Handle urlH, AppleEvent *theEvent)
{
	if (!valid(inst) || urlH == NULL || theEvent == NULL)
		return paramErr;
	AEAddressDesc target;
	OSStatus status = AECreateDesc(typeApplSignature, &helperCreator, sizeof helperCreator, &target);
	if (status != noErr)
		return status;
	status = AECreateAppleEvent('GURL', 'GURL', &target, kAutoGenerateReturnID, kAnyTransactionID, theEvent);
	AEDisposeDesc(&target);
	if (status == noErr) {
		status = AEPutParamPtr(theEvent, keyDirectObject, typeChar, *urlH, GetHandleSize(urlH));
		if (status != noErr)
			AEDisposeDesc(theEvent);
	}
	return status;
}

OSStatus ICSendGURLEvent(ICInstance inst, AppleEvent *theEvent)
{
	if (!valid(inst) || theEvent == NULL)
		return paramErr;
	AppleEvent reply;
	return AESend(theEvent, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
}

/* The mappings database */

static int entriesBytes(Handle entries, const UInt8 **data, long *length)
{
	if (entries == NULL || *entries == NULL)
		return 0;
	*data = (const UInt8 *)*entries;
	*length = GetHandleSize(entries);
	return 1;
}

/* The longest extension that ends the name wins */
static OSStatus entryForName(const UInt8 *data, long length, ConstStr255Param filename, ICMapEntry *entry)
{
	long pos = 0, total, best = 0;
	ICMapEntry e;
	while ((total = unpackEntry(data, length, pos, &e, NULL)) != 0) {
		long n = e.extension[0];
		if (n > best && n <= filename[0] && !(e.flags & kICMapNotIncomingMask)
			&& strncasecmp((const char *)filename + 1 + filename[0] - n, (const char *)e.extension + 1, n) == 0) {
			*entry = e;
			best = n;
		}
		pos += total;
	}
	return best > 0 ? noErr : icPrefNotFoundErr;
}

static OSStatus entryForTypeCreator(const UInt8 *data, long length, OSType type, OSType creator,
	ConstStr255Param filename, ICMapEntry *entry)
{
	long pos = 0, total;
	int best = 0;
	ICMapEntry e;
	while ((total = unpackEntry(data, length, pos, &e, NULL)) != 0) {
		pos += total;
		if (e.fileType != type || (e.flags & kICMapNotOutgoingMask))
			continue;
		long n = e.extension[0];
		int score = 1 + (e.fileCreator == creator ? 2 : 0);
		if (filename != NULL && n > 0 && n <= filename[0]
			&& strncasecmp((const char *)filename + 1 + filename[0] - n, (const char *)e.extension + 1, n) == 0)
			score += 4;
		if (score > best) {
			best = score;
			*entry = e;
		}
	}
	return best > 0 ? noErr : icPrefNotFoundErr;
}

OSStatus ICMapEntriesFilename(ICInstance inst, Handle entries, ConstStr255Param filename, ICMapEntry *entry)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || filename == NULL || entry == NULL || !entriesBytes(entries, &data, &length))
		return paramErr;
	return entryForName(data, length, filename, entry);
}

OSStatus ICMapEntriesTypeCreator(ICInstance inst, Handle entries, OSType fType, OSType fCreator, ConstStr255Param filename,
	ICMapEntry *entry)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || entry == NULL || !entriesBytes(entries, &data, &length))
		return paramErr;
	return entryForTypeCreator(data, length, fType, fCreator, filename, entry);
}

OSStatus ICMapFilename(ICInstance inst, ConstStr255Param filename, ICMapEntry *entry)
{
	if (!valid(inst) || filename == NULL || entry == NULL)
		return paramErr;
	ICAttr attr;
	CFDataRef data = copyCurrentPref((ConstStr255Param)"\007Mapping", &attr);
	OSStatus status = entryForName(CFDataGetBytePtr(data), CFDataGetLength(data), filename, entry);
	CFRelease(data);
	return status;
}

OSStatus ICMapTypeCreator(ICInstance inst, OSType fType, OSType fCreator, ConstStr255Param filename, ICMapEntry *entry)
{
	if (!valid(inst) || entry == NULL)
		return paramErr;
	ICAttr attr;
	CFDataRef data = copyCurrentPref((ConstStr255Param)"\007Mapping", &attr);
	OSStatus status = entryForTypeCreator(CFDataGetBytePtr(data), CFDataGetLength(data), fType, fCreator, filename, entry);
	CFRelease(data);
	return status;
}

OSStatus ICCountMapEntries(ICInstance inst, Handle entries, long *count)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || count == NULL || !entriesBytes(entries, &data, &length))
		return paramErr;
	long pos = 0, total, n = 0;
	while (pos < length) {
		total = unpackEntry(data, length, pos, NULL, NULL);
		if (total == 0) {
			*count = 0;
			return icPrefDataErr;
		}
		pos += total;
		n++;
	}
	*count = n;
	return noErr;
}

OSStatus ICGetMapEntry(ICInstance inst, Handle entries, long pos, ICMapEntry *entry)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || entry == NULL || !entriesBytes(entries, &data, &length))
		return paramErr;
	return unpackEntry(data, length, pos, entry, NULL) != 0 ? noErr : icPrefDataErr;
}

OSStatus ICGetIndMapEntry(ICInstance inst, Handle entries, long index, long *pos, ICMapEntry *entry)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || index < 1 || !entriesBytes(entries, &data, &length))
		return paramErr;
	long at = 0, total;
	while ((total = unpackEntry(data, length, at, NULL, NULL)) != 0 && --index > 0)
		at += total;
	if (total == 0)
		return icPrefDataErr;
	if (pos != NULL)
		*pos = at;
	if (entry != NULL)
		unpackEntry(data, length, at, entry, NULL);
	return noErr;
}

/* Replaces the oldLength bytes at pos with the newLength bytes of new */
static OSStatus spliceHandle(Handle h, long pos, long oldLength, const UInt8 *new, long newLength)
{
	long length = GetHandleSize(h);
	long result = length - oldLength + newLength;
	UInt8 *copy = malloc(result > 0 ? result : 1);
	if (copy == NULL)
		return memFullErr;
	memcpy(copy, *h, pos);
	if (newLength > 0)
		memcpy(copy + pos, new, newLength);
	memcpy(copy + pos + newLength, *h + pos + oldLength, length - pos - oldLength);
	SetHandleSize(h, result);
	OSStatus status = GetHandleSize(h) == result ? noErr : memFullErr;
	if (status == noErr && result > 0)
		memcpy(*h, copy, result);
	free(copy);
	return status;
}

OSStatus ICSetMapEntry(ICInstance inst, Handle entries, long pos, const ICMapEntry *entry)
{
	const UInt8 *data;
	long length, userOffset;
	if (!valid(inst) || entry == NULL || !entriesBytes(entries, &data, &length))
		return paramErr;
	long oldTotal = unpackEntry(data, length, pos, NULL, &userOffset);
	if (oldTotal == 0)
		return icPrefDataErr;
	long userLength = pos + oldTotal - userOffset;
	long total = packEntry(entry, NULL, NULL, userLength);
	if (total > 0x7fff)
		return paramErr;
	UInt8 *record = malloc(total);
	if (record == NULL)
		return memFullErr;
	packEntry(entry, record, data + userOffset, userLength);
	OSStatus status = spliceHandle(entries, pos, oldTotal, record, total);
	free(record);
	return status;
}

OSStatus ICDeleteMapEntry(ICInstance inst, Handle entries, long pos)
{
	const UInt8 *data;
	long length;
	if (!valid(inst) || !entriesBytes(entries, &data, &length))
		return paramErr;
	long total = unpackEntry(data, length, pos, NULL, NULL);
	if (total == 0)
		return paramErr;
	return spliceHandle(entries, pos, total, NULL, 0);
}

OSStatus ICAddMapEntry(ICInstance inst, Handle entries, const ICMapEntry *entry)
{
	if (!valid(inst) || entry == NULL || entries == NULL)
		return paramErr;
	UInt8 record[sizeof(ICMapEntry)];
	long total = packEntry(entry, record, NULL, 0);
	return spliceHandle(entries, GetHandleSize(entries), 0, record, total);
}

/* There is one profile */

OSStatus ICGetCurrentProfile(ICInstance inst, ICProfileID *currentProfile)
{
	if (!valid(inst) || currentProfile == NULL)
		return paramErr;
	*currentProfile = 1;
	return noErr;
}

OSStatus ICSetCurrentProfile(ICInstance inst, ICProfileID newProfile)
{
	if (!valid(inst))
		return paramErr;
	return newProfile == 1 ? noErr : icProfileNotFoundErr;
}

OSStatus ICCountProfiles(ICInstance inst, long *count)
{
	if (!valid(inst) || count == NULL)
		return paramErr;
	*count = 1;
	return noErr;
}

OSStatus ICGetIndProfile(ICInstance inst, long index, ICProfileID *thisProfile)
{
	if (!valid(inst) || thisProfile == NULL)
		return paramErr;
	if (index != 1)
		return icProfileNotFoundErr;
	*thisProfile = 1;
	return noErr;
}

OSStatus ICGetProfileName(ICInstance inst, ICProfileID thisProfile, Str255 name)
{
	if (!valid(inst) || name == NULL)
		return paramErr;
	if (thisProfile != 1)
		return icProfileNotFoundErr;
	copyPascal(name, "Default");
	return noErr;
}

OSStatus ICSetProfileName(ICInstance inst, ICProfileID thisProfile, ConstStr255Param name)
{
	(void)name;
	if (!valid(inst))
		return paramErr;
	return thisProfile == 1 ? icPermErr : icProfileNotFoundErr;
}

OSStatus ICAddProfile(ICInstance inst, ICProfileID prototypeProfile, ICProfileID *newProfile)
{
	(void)prototypeProfile;
	(void)newProfile;
	return valid(inst) ? icTooManyProfilesErr : paramErr;
}

OSStatus ICDeleteProfile(ICInstance inst, ICProfileID thisProfile)
{
	if (!valid(inst))
		return paramErr;
	return thisProfile == 1 ? icPermErr : icProfileNotFoundErr;
}
