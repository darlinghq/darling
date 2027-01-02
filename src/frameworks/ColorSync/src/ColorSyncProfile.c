/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <ColorSync/ColorSync.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ICCBuilder.h"
#include "ICCProfile.h"
#include "ICCBytes.h"
#include "ICCTransform.h"

#define SIG(a, b, c, d) (((uint32_t) (a) << 24) | ((uint32_t) (b) << 16) | ((uint32_t) (c) << 8) | (uint32_t) (d))

struct __ColorSyncProfile
{
	CFRuntimeBase base;
	CFDataRef data;
	CFURLRef url;
	char* installedPath;
	bool isMutable;
	bool needsHeader;
};

static void ColorSyncProfileFinalize(CFTypeRef cf)
{
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*) cf;
	CFRelease(profile->data);
	if (profile->url)
		CFRelease(profile->url);
	free(profile->installedPath);
}

static const CFRuntimeClass ColorSyncProfileClass = {
	.version = 0,
	.className = "ColorSyncProfile",
	.finalize = ColorSyncProfileFinalize,
};

CFTypeID ColorSyncProfileGetTypeID(void)
{
	static CFTypeID typeID;
	static int registered;
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	pthread_mutex_lock(&lock);
	if (!registered)
	{
		typeID = _CFRuntimeRegisterClass(&ColorSyncProfileClass);
		registered = 1;
	}
	pthread_mutex_unlock(&lock);
	return typeID;
}

static const struct __ColorSyncProfile* profileOrNull(ColorSyncProfileRef prof)
{
	if (!prof || CFGetTypeID(prof) != ColorSyncProfileGetTypeID())
		return NULL;
	return (const struct __ColorSyncProfile*) prof;
}

// GUESS: the page says only that an error describes the failure. The domain and code are not documented.
// Also used for allocation failure, which the page does not mention.
static void setInvalidDataError(CFErrorRef* error)
{
	if (error)
		*error = CFErrorCreate(kCFAllocatorDefault, kCFErrorDomainOSStatus, -50 /* paramErr */, NULL);
}

// GUESS: the pages do not say what Create does with a NULL data argument; it fails like invalid data.
ColorSyncProfileRef ColorSyncProfileCreate(CFDataRef data, CFErrorRef* error)
{
	if (error)
		*error = NULL;

	if (!data || CFGetTypeID(data) != CFDataGetTypeID())
	{
		setInvalidDataError(error);
		return NULL;
	}
	// QUIRK: malformed ICC data fails with an empty error output. Observed on macOS
	// 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_profile_open_errors.
	if (!ICCProfileValidate(CFDataGetBytePtr(data), (size_t)CFDataGetLength(data)))
		return NULL;

	// An immutable copy, so the profile does not change if the caller's data is mutable and changes.
	CFDataRef copy = CFDataCreateCopy(kCFAllocatorDefault, data);
	struct __ColorSyncProfile* profile = copy ? (struct __ColorSyncProfile*) _CFRuntimeCreateInstance(
		kCFAllocatorDefault, ColorSyncProfileGetTypeID(), sizeof(*profile) - sizeof(CFRuntimeBase), NULL) : NULL;
	if (!profile)
	{
		if (copy)
			CFRelease(copy);
		setInvalidDataError(error);
		return NULL;
	}

	profile->data = copy;
	return (ColorSyncProfileRef) profile;
}

// The page says only that a predefined name makes a profile and NULL means failure. The names are the kColorSync...Profile
// constants. The pages give no profile data, so the profile is built from the public definition of the colour space (see
// ICCBuilder.h): its colorants, curve and description text are not those of any other implementation. Only sRGB, Adobe RGB
// (1998), ITU-R BT.2020 and the generic gray gamma 2.2 have such a definition, and the generic RGB and generic gray
// ones are given by observed numbers (see ICCBuilder.c). The generic Lab, XYZ and CMYK names, which
// macOS has profiles for, give NULL here, like any other string, a NULL name and a non-string: the Lab and XYZ profiles have
// no public definition as profile data, and the CMYK one needs a measured device table.
//
// QUIRK: each name gives the same profile object on every call (the caller owns a reference to it, as with other Create
// functions). Evidence: black-box observation on macOS 26.7.3 (x86_64) and 10.14.4 (x86_64 and i386), tier 2: two calls with
// one name return the same pointer. Test: tests/src/colorsync_profile_name.c, "the same object".
ColorSyncProfileRef ColorSyncProfileCreateWithName(CFStringRef name)
{
	static const struct { CFStringRef* name; ICCNamedProfile which; } names[] = {
		{ &kColorSyncSRGBProfile, ICCNamedSRGB },
		{ &kColorSyncDisplayP3Profile, ICCNamedDisplayP3 },
		{ &kColorSyncDCIP3Profile, ICCNamedDCIP3 },
		{ &kColorSyncROMMRGBProfile, ICCNamedROMMRGB },
		{ &kColorSyncAdobeRGB1998Profile, ICCNamedAdobeRGB1998 },
		{ &kColorSyncITUR2020Profile, ICCNamedITUR2020 },
		{ &kColorSyncGenericGrayGamma22Profile, ICCNamedGrayGamma22 },
		{ &kColorSyncGenericRGBProfile, ICCNamedGenericRGB },
		{ &kColorSyncGenericGrayProfile, ICCNamedGenericGray },
	};
	static ColorSyncProfileRef cache[sizeof names / sizeof names[0]];
	static int built[sizeof names / sizeof names[0]];
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	if (!name || CFGetTypeID(name) != CFStringGetTypeID())
		return NULL;

	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
	{
		if (!CFEqual(name, *names[i].name))
			continue;
		pthread_mutex_lock(&lock);
		if (!built[i])
		{
			built[i] = 1;
			const ICCDisplayProfileSpec spec = ICCNamedProfileSpec(names[i].which);
			size_t length;
			uint8_t* bytes = ICCBuildDisplayProfile(&spec, &length);
			if (bytes)
			{
				CFDataRef data = CFDataCreate(kCFAllocatorDefault, bytes, (CFIndex) length);
				free(bytes);
				if (data)
				{
					cache[i] = ColorSyncProfileCreate(data, NULL);
					CFRelease(data);
				}
			}
		}
		pthread_mutex_unlock(&lock);
		return cache[i] ? (ColorSyncProfileRef) CFRetain(cache[i]) : NULL;
	}
	return NULL;
}

// GUESS: a NULL or non-profile argument fails with NULL and the same error as invalid data; the page does not say.
// The SDK annotation is non-null even on the observed draft failure path.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnonnull"
#endif
CFDataRef ColorSyncProfileCopyData(ColorSyncProfileRef prof, CFErrorRef* error)
{
	if (error)
		*error = NULL;

	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
	{
		setInvalidDataError(error);
		return NULL;
	}
	// QUIRK: a new mutable profile has no serialized data until a header is set.
	// Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_profile_draft.
	if (profile->needsHeader)
		return NULL;
	return CFRetain(profile->data);
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The page says the digest is "calculated as defined by the ICC specification" (ICC.1:2022, 7.2.18): MD5 over the profile with
// the flags, rendering intent and Profile ID header fields zero. The digest is always computed: a Profile ID already stored in
// the header is not returned. It covers every byte held (see the QUIRK on ICCProfileComputeID for the size field). A NULL or
// non-profile argument gives the zero digest, which the page defines as the failure result (macOS 26.7.3 and 10.14.4, observed).
ColorSyncMD5 ColorSyncProfileGetMD5(ColorSyncProfileRef prof)
{
	ColorSyncMD5 md5;
	memset(&md5, 0, sizeof md5);
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (profile && !profile->needsHeader && !ICCProfileComputeID(CFDataGetBytePtr(profile->data), (size_t) CFDataGetLength(profile->data), md5.digest))
		memset(&md5, 0, sizeof md5);
	return md5;
}

// GUESS: a tag signature is taken to be the four characters of its ICC signature, such as "desc". The
// pages do not describe the string form; the ICC specification defines the signature as four bytes.
static bool signatureFromString(CFStringRef string, uint32_t* outSignature)
{
	uint8_t bytes[4];
	CFIndex used = 0;
	if (!string || CFGetTypeID(string) != CFStringGetTypeID() || CFStringGetLength(string) != 4)
		return false;
	if (CFStringGetBytes(string, CFRangeMake(0, 4), kCFStringEncodingISOLatin1, 0, false, bytes, sizeof bytes, &used) != 4 || used != 4)
		return false;
	*outSignature = ((uint32_t) bytes[0] << 24) | ((uint32_t) bytes[1] << 16) | ((uint32_t) bytes[2] << 8) | bytes[3];
	return true;
}

static CFStringRef stringFromSignature(uint32_t signature)
{
	const uint8_t bytes[4] = { signature >> 24, signature >> 16, signature >> 8, signature };
	return CFStringCreateWithBytes(kCFAllocatorDefault, bytes, sizeof bytes, kCFStringEncodingISOLatin1, false);
}

// GUESS: a NULL or non-profile argument, or a signature that is not four characters, gives false; the page does not say.
bool ColorSyncProfileContainsTag(ColorSyncProfileRef prof, CFStringRef signature)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	uint32_t sig;
	ICCTag tag;
	return profile && signatureFromString(signature, &sig) && ICCProfileFindTag(CFDataGetBytePtr(profile->data), sig, &tag);
}

// GUESS: the tag data is the tag element as stored in the profile, starting with its type signature,
// without the padding after it (ICC.1:2022, 7.3.5). The page says only "the tag data".
CFDataRef ColorSyncProfileCopyTag(ColorSyncProfileRef prof, CFStringRef signature)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	uint32_t sig;
	ICCTag tag;
	if (!profile || !signatureFromString(signature, &sig))
		return NULL;

	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	if (!ICCProfileFindTag(bytes, sig, &tag))
		return NULL;
	return CFDataCreate(kCFAllocatorDefault, bytes + tag.offset, tag.size);
}

// The two characters of a language or country code (ISO 639-1, ISO 3166-1) in the locale value, or false.
static bool twoLetterCode(CFTypeRef value, char out[3])
{
	return value && CFGetTypeID(value) == CFStringGetTypeID() && CFStringGetLength(value) == 2 &&
		CFStringGetCString(value, out, 3, kCFStringEncodingASCII);
}

// The page says "the localized description string ... localized to the current locale". The description is the profile's
// 'desc' tag; of its records the one for English (United States) is chosen if there is one, else the one for the language
// and country of CFLocaleCopyCurrent(), else the first of the same language, else the first (ICC.1:2022, 10.15; see the QUIRK
// in ICCProfile.c). The tag of an older profile has one string, and its 7-bit ASCII part is used, as in 10.20.3 of that
// edition. A NULL or non-profile argument gives NULL.
//
// QUIRK: a profile without a 'desc' tag, and one whose description cannot be read (an unknown tag type, a text that runs
// past the tag, no records or an empty text), give a fixed English text instead of NULL: "This profile has no description tag"
// and "This profile has a bad description tag". Evidence: black-box observation on macOS 26.7.3 (x86_64) and 10.14.4 (x86_64
// and i386), tier 2, of hand-built profiles. Whether the texts are localized is not known.
// Test: tests/src/colorsync_profile_description.c, "no description tag" and "bad description tag".
CFStringRef ColorSyncProfileCopyDescriptionString(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
		return NULL;

	char language[3], country[3];
	bool hasLanguage = false, hasCountry = false;
	CFLocaleRef locale = CFLocaleCopyCurrent();
	if (locale)
	{
		hasLanguage = twoLetterCode(CFLocaleGetValue(locale, kCFLocaleLanguageCode), language);
		hasCountry = twoLetterCode(CFLocaleGetValue(locale, kCFLocaleCountryCode), country);
		CFRelease(locale);
	}

	ICCTag descriptionTag;
	if (!ICCProfileFindTag(CFDataGetBytePtr(profile->data), SIG('d', 'e', 's', 'c'), &descriptionTag))
		return kColorSyncMissingDescription;
	ICCText text;
	if (!ICCProfileFindDescription(CFDataGetBytePtr(profile->data), hasLanguage ? language : NULL, hasCountry ? country : NULL, &text) || text.length == 0)
		return kColorSyncBadDescription;
	return CFStringCreateWithBytes(kCFAllocatorDefault, text.bytes, (CFIndex) text.length,
		text.isUTF16BE ? kCFStringEncodingUTF16BE : kCFStringEncodingISOLatin1, false);
}

// GUESS: the signatures come in tag table order (the original's order for distinct signatures looked hash-based
// on macOS 26.7.3, so it is not reproduced), and a signature that repeats (invalid under ICC.1:2022, 7.3.1)
// is listed once, at its first position. The page says neither.
CFArrayRef ColorSyncProfileCopyTagSignatures(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
		return NULL;

	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	uint32_t* indices = malloc((size_t) ICCProfileTagCount(bytes) * sizeof(uint32_t) + 1);
	uint32_t count;
	if (!indices || !ICCProfileFirstTagIndices(bytes, indices, &count))
	{
		free(indices);
		return NULL;
	}

	CFMutableArrayRef signatures = CFArrayCreateMutable(kCFAllocatorDefault, count, &kCFTypeArrayCallBacks);
	for (uint32_t i = 0; signatures && i < count; i++)
	{
		CFStringRef signature = stringFromSignature(ICCProfileTagAt(bytes, indices[i]).signature);
		if (!signature)
			continue;
		CFArrayAppendValue(signatures, signature);
		CFRelease(signature);
	}
	free(indices);
	return signatures;
}

// The page says only "matrix-based". The rule is that of ICCProfileHasMatrixTRC (see the QUIRK in ICCProfile.c: the colour
// space, the six tags of an RGB profile or kTRC of a gray one, and no AToB table). A NULL or non-profile argument gives
// false (macOS 26.7.3, observed).
bool ColorSyncProfileIsMatrixBased(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	return profile && ICCProfileHasMatrixTRC(CFDataGetBytePtr(profile->data));
}

// The bytes of the file at a file URL, or NULL when the URL is not a file URL or the file cannot be read in full:
// missing, unreadable, not a regular file, or larger than a profile can be (its size field is 32 bits).
static CFDataRef copyFileData(CFURLRef url)
{
	char path[PATH_MAX];
	CFStringRef scheme = CFURLCopyScheme(url);
	const bool isFile = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	if (!isFile || !CFURLGetFileSystemRepresentation(url, true, (UInt8*) path, sizeof path))
		return NULL;

	const int fd = open(path, O_RDONLY | O_NONBLOCK); // a named pipe must not block; fstat below rejects it
	if (fd < 0)
		return NULL;

	struct stat st;
	if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size > UINT32_MAX)
	{
		close(fd);
		return NULL;
	}

	// Read at most the size seen by fstat, so a file that grows meanwhile cannot make the read run on.
	CFMutableDataRef data = CFDataCreateMutable(kCFAllocatorDefault, 0);
	if (!data)
	{
		close(fd);
		return NULL;
	}

	uint8_t chunk[16384];
	off_t remaining = st.st_size;
	while (remaining > 0)
	{
		const ssize_t got = read(fd, chunk, remaining < (off_t) sizeof chunk ? (size_t) remaining : sizeof chunk);
		if (got < 0 && errno == EINTR)
			continue;
		if (got < 0)
		{
			CFRelease(data);
			data = NULL;
			break;
		}
		if (got == 0)
			break; // the file shrank; what was read is what the profile is made from
		CFDataAppendBytes(data, chunk, got);
		remaining -= got;
	}
	close(fd);
	return data;
}

// Observed on macOS 26.7.3 and 10.14.4 (probe, tests/src/colorsync_profile_url.c): every failure, whether the URL is
// NULL, not a file URL, missing, unreadable, a directory or not a profile, returns NULL and leaves the error NULL;
// the error is only cleared. The profile keeps the URL as given (a relative URL stays relative).
ColorSyncProfileRef ColorSyncProfileCreateWithURL(CFURLRef url, CFErrorRef* error)
{
	if (error)
		*error = NULL;
	if (!url || CFGetTypeID(url) != CFURLGetTypeID())
		return NULL;

	CFDataRef data = copyFileData(url);
	if (!data)
		return NULL;

	ColorSyncProfileRef prof = ColorSyncProfileCreate(data, NULL);
	CFRelease(data);
	if (prof)
		((struct __ColorSyncProfile*) prof)->url = CFRetain(url);
	return prof;
}

ColorSyncProfileRef ColorSyncProfileCreateWithURLAndOptions(CFURLRef url, CFDictionaryRef options, CFErrorRef* error)
{
	if (options && CFGetTypeID(options) != CFDictionaryGetTypeID())
	{
		setInvalidDataError(error);
		return NULL;
	}
	CFTypeRef skip = options ? CFDictionaryGetValue(options, kColorSyncDoNotValidateProfiles) : NULL;
	if (skip && CFGetTypeID(skip) != CFBooleanGetTypeID())
	{
		setInvalidDataError(error);
		return NULL;
	}
	// The loader always checks tag bounds. An explicit validation request also checks ICC structure.
	ColorSyncProfileRef profile = ColorSyncProfileCreateWithURL(url, error);
	if (profile && skip && !CFBooleanGetValue(skip) && !ColorSyncProfileVerify(profile, error, NULL))
	{
		CFRelease(profile);
		return NULL;
	}
	return profile;
}

// Observed on macOS 26.7.3 and 10.14.4: a profile that was not created from a URL, a NULL argument and an argument
// that is not a profile all give NULL with the error left NULL. The URL belongs to the profile (a "Get" function adds
// no reference) and is returned even after the file is gone.
CFURLRef ColorSyncProfileGetURL(ColorSyncProfileRef prof, CFErrorRef* error)
{
	if (error)
		*error = NULL;

	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	return profile ? profile->url : NULL;
}

// The page says only that the result is a mutable copy of the profile's data. The copy is a new object with the same data
// and no URL (GetURL gives NULL, as for a profile made from data); a copy of a mutable profile is mutable too, and a NULL
// or non-profile argument gives NULL (macOS 26.7.3 and 10.14.4, observed).
ColorSyncMutableProfileRef ColorSyncProfileCreateMutableCopy(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* source = profileOrNull(prof);
	if (!source)
		return NULL;
	ColorSyncProfileRef copy = ColorSyncProfileCreate(source->data, NULL);
	if (copy)
	{
		copy->isMutable = true;
		copy->needsHeader = source->needsHeader;
	}
	return copy;
}

// The page says the header is "in host endianness" and does not list the fields. Observed on macOS 26.7.3 and 10.14.4 (x86_64):
// each field of the header is a number of its type, swapped on its own, as in the C struct that the public CMICCProfile.h of
// the MacOSX10.1.5 SDK declares as CM2Header and CM4Header (github.com/phracker/MacOSX-SDKs). So the 32-bit words are
// swapped (signatures too, so 'RGB ' is 0x52474220 on a little-endian host), the date and time is six 16-bit numbers
// (CMDateTime), and the device attributes are two 32-bit words (`UInt32 deviceAttributes[2]`), not one 64-bit number;
// the Profile ID and the reserved bytes are bytes. See ICCHeaderSwapFields. A NULL or non-profile argument gives NULL, which
// the page says is the failure result.
// The SDK annotation is non-null even on the observed draft failure path.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnonnull"
#endif
CFDataRef ColorSyncProfileCopyHeader(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	// QUIRK: before SetHeader, a new mutable profile has no header to copy.
	// Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_profile_draft.
	if (!profile || profile->needsHeader)
		return NULL;
	uint8_t header[ICC_HEADER_SIZE];
	ICCHeaderSwapFields(CFDataGetBytePtr(profile->data), header);
	return CFDataCreate(kCFAllocatorDefault, header, sizeof header);
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The function has no result. Observed on macOS 26.7.3 and 10.14.4: a profile that is not mutable, a NULL profile, a non-profile
// and a header that is not 128 bytes leave the profile as it was, without a result. The header, taken in the layout of
// CopyHeader, is stored as given: no field is checked or recomputed, so a header without the file signature 'acsp', or
// with another size, gives data that ColorSyncProfileCreate would reject or that disagrees with its size field. A NULL
// header crashes on macOS; here it is ignored too. Like other mutable CoreFoundation objects, a mutable profile is not safe
// to change from several threads at once.
void ColorSyncProfileSetHeader(ColorSyncMutableProfileRef prof, CFDataRef header)
{
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*) profileOrNull(prof);
	if (!profile || !profile->isMutable || !header || CFGetTypeID(header) != CFDataGetTypeID() || CFDataGetLength(header) != ICC_HEADER_SIZE)
		return;

	const CFIndex length = CFDataGetLength(profile->data);
	CFMutableDataRef updated = CFDataCreateMutableCopy(kCFAllocatorDefault, length, profile->data);
	if (!updated)
		return;
	ICCHeaderSwapFields(CFDataGetBytePtr(header), CFDataGetMutableBytePtr(updated));

	// An immutable copy, as in ColorSyncProfileCreate: data returned earlier by CopyData must not change under its holder.
	CFDataRef frozen = CFDataCreateCopy(kCFAllocatorDefault, updated);
	CFRelease(updated);
	if (!frozen)
		return;
	CFRelease(profile->data);
	profile->data = frozen;
	profile->needsHeader = false;
}

#ifndef __LP64__
bool _ColorSyncProfileReplaceData(ColorSyncProfileRef reference, CFDataRef data)
{
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*) profileOrNull(reference);
	if (!profile || !profile->isMutable || !data ||
		!ICCProfileValidate(CFDataGetBytePtr(data), (size_t) CFDataGetLength(data)))
		return false;
	CFDataRef copy = CFDataCreateCopy(kCFAllocatorDefault, data);
	if (!copy)
		return false;
	CFRelease(profile->data);
	profile->data = copy;
	profile->needsHeader = false;
	return true;
}
#endif

// The folders of ColorSync profiles, searched in this order: the system's, the computer's (shared) and the user's
// (kColorSyncProfileComputerDomain and kColorSyncProfileUserDomain of ColorSyncProfileInstall describe the last two as
// /Library/ColorSync/Profiles and ~/Library/ColorSync/Profiles). The public header names no others.
// GUESS: the home directory is $HOME when set, else the passwd entry; subfolders are searched (symbolic links to folders are not followed); files
// whose name ends in .icc or .icm (any case) are taken, and hidden files are skipped. The header does not say.
struct profileList
{
	char** paths;
	size_t count, capacity;
	uint32_t seed;
};

static void seedMix(struct profileList* list, const void* bytes, size_t length)
{
	const uint8_t* p = bytes;
	for (size_t i = 0; i < length; i++)
		list->seed = (list->seed ^ p[i]) * 16777619u; // FNV-1a
}

static bool hasProfileExtension(const char* name)
{
	const size_t length = strlen(name);
	if (length < 4 || name[0] == '.')
		return false;
	return strcasecmp(name + length - 4, ".icc") == 0 || strcasecmp(name + length - 4, ".icm") == 0;
}

static int comparePaths(const void* a, const void* b)
{
	return strcmp(*(char* const*) a, *(char* const*) b);
}

static void collectProfileFiles(struct profileList* list, const char* folder)
{
	DIR* dir = opendir(folder);
	if (!dir)
		return; // a folder that does not exist is normal
	const size_t folderLength = strlen(folder);
	struct dirent* entry;
	while ((entry = readdir(dir)))
	{
		if (entry->d_name[0] == '.')
			continue;
		char path[PATH_MAX];
		if (folderLength + 1 + strlen(entry->d_name) >= sizeof path)
			continue;
		snprintf(path, sizeof path, "%s/%s", folder, entry->d_name);
		struct stat st;
		if (lstat(path, &st) < 0)
			continue;
		if (S_ISDIR(st.st_mode))
		{
			collectProfileFiles(list, path);
			continue;
		}
		if (S_ISLNK(st.st_mode) && stat(path, &st) < 0)
			continue; // a link to a file is read like the file; a link to a folder is not entered
		if (!S_ISREG(st.st_mode) || !hasProfileExtension(entry->d_name))
			continue;
		if (list->count == list->capacity)
		{
			const size_t capacity = list->capacity ? list->capacity * 2 : 16;
			char** grown = realloc(list->paths, capacity * sizeof(char*));
			if (!grown)
				break; // out of memory: the walk stops
			list->paths = grown;
			list->capacity = capacity;
		}
		char* copy = strdup(path);
		if (!copy)
			break;
		list->paths[list->count++] = copy;
	}
	closedir(dir);
}

// The dictionary of one validated profile. GUESS: the class, colour space and PCS are the four characters of the header's
// signature words (bytes 12, 16 and 20) as CFStrings, like the tag signatures; the MD5 digest is 16 bytes of CFData; the
// public header lists the keys without their value types.
static CFDictionaryRef createProfileInfo(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = (const struct __ColorSyncProfile*) prof;
	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	const uint32_t offsets[3] = { 12, 16, 20 };
	CFStringRef signatures[3] = { NULL, NULL, NULL };
	for (int i = 0; i < 3; i++)
	{
		const uint8_t* p = bytes + offsets[i];
		signatures[i] = stringFromSignature(SIG(p[0], p[1], p[2], p[3]));
	}
	CFDataRef header = ColorSyncProfileCopyHeader(prof);
	CFStringRef description = ColorSyncProfileCopyDescriptionString(prof);
	const ColorSyncMD5 md5 = ColorSyncProfileGetMD5(prof);
	CFDataRef digest = CFDataCreate(kCFAllocatorDefault, md5.digest, sizeof md5.digest);

	const void* keys[9] = { kColorSyncProfile, kColorSyncProfileURL, kColorSyncProfileHeader, kColorSyncProfileClass,
		kColorSyncProfileColorSpace, kColorSyncProfilePCS, kColorSyncProfileDescription, kColorSyncProfileMD5Digest, kColorSyncProfileIsValid };
	const void* values[9] = { prof, profile->url, header, signatures[0], signatures[1], signatures[2], description, digest, kCFBooleanTrue };
	CFDictionaryRef info = NULL;
	bool complete = true;
	for (int i = 0; i < 9; i++)
		complete = complete && values[i];
	if (complete)
		info = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 9, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < 3; i++)
		if (signatures[i])
			CFRelease(signatures[i]);
	if (header)
		CFRelease(header);
	if (description)
		CFRelease(description);
	if (digest)
		CFRelease(digest);
	return info;
}

// Iterates the profiles of the folders above, in the order of the folders and by path within a folder, and calls the callback
// with a dictionary for each profile that validates (the header says only validated profiles are passed); a callback that
// returns false stops the iteration. A seed is written when the pointer is not NULL: it changes when the set of profile files,
// their sizes or their modification times change (GUESS: the original's seed is a counter of its cache, not a hash). Every call lists
// all profiles, so kColorSyncWaitForCacheReply, the only option the header names, changes nothing. The error is cleared.
static void userProfileFolder(char userFolder[PATH_MAX])
{
	const char* home = getenv("HOME");
	struct passwd pwEntry, *pw = NULL;
	char pwBuffer[4096];
	if (!(home && home[0]) && getpwuid_r(getuid(), &pwEntry, pwBuffer, sizeof pwBuffer, &pw) == 0 && pw)
		home = pw->pw_dir;
	userFolder[0] = 0;
	if (home && home[0])
	{
		const int written = snprintf(userFolder, PATH_MAX, "%s/Library/ColorSync/Profiles", home);
		if (written < 0 || (size_t) written >= PATH_MAX)
			userFolder[0] = '\0'; // truncated: skip the user folder
	}
}

void ColorSyncIterateInstalledProfilesWithOptions(ColorSyncProfileIterateCallback callBack, uint32_t* seed, void* userInfo, CFDictionaryRef options, CFErrorRef* error)
{
	(void) options;
	if (error)
		*error = NULL;

	struct profileList list = { .seed = 2166136261u };
	char userFolder[PATH_MAX];
	userProfileFolder(userFolder);
	const char* folders[3] = { "/System/Library/ColorSync/Profiles", "/Library/ColorSync/Profiles", userFolder };
	for (int i = 0; i < 3; i++)
	{
		if (!folders[i][0])
			continue;
		const size_t first = list.count;
		collectProfileFiles(&list, folders[i]);
		if (list.count > first)
			qsort(list.paths + first, list.count - first, sizeof(char*), comparePaths);
	}
	for (size_t i = 0; i < list.count; i++)
	{
		struct stat st;
		seedMix(&list, list.paths[i], strlen(list.paths[i]));
		if (stat(list.paths[i], &st) == 0) // a link: its target
		{
			seedMix(&list, &st.st_mtime, sizeof st.st_mtime);
			seedMix(&list, &st.st_size, sizeof st.st_size);
		}
	}
	if (seed)
		*seed = list.seed;

	for (size_t i = 0; callBack && i < list.count; i++)
	{
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8*) list.paths[i], (CFIndex) strlen(list.paths[i]), false);
		ColorSyncProfileRef prof = url ? ColorSyncProfileCreateWithURL(url, NULL) : NULL;
		if (url)
			CFRelease(url);
		if (!prof)
			continue; // not a valid profile
		CFDictionaryRef info = createProfileInfo(prof);
		CFRelease(prof);
		if (!info)
			continue;
		const bool goOn = callBack(info, userInfo);
		CFRelease(info);
		if (!goOn)
			break;
	}
	for (size_t i = 0; i < list.count; i++)
		free(list.paths[i]);
	free(list.paths);
}

void ColorSyncIterateInstalledProfiles(ColorSyncProfileIterateCallback callBack, uint32_t* seed, void* userInfo, CFErrorRef* error)
{
	ColorSyncIterateInstalledProfilesWithOptions(callBack, seed, userInfo, NULL, error);
}

// A new editable profile has an ICC v4 header and an empty tag table.
ColorSyncMutableProfileRef ColorSyncProfileCreateMutable(void)
{
	uint8_t bytes[ICC_HEADER_SIZE + 4] = {0};
	ICCWrite32(bytes, sizeof bytes);
	ICCWrite32(bytes + 8, 0x04300000);
	ICCWrite32(bytes + 36, SIG('a','c','s','p'));
	ICCWrite32(bytes + 68, 0xf6d6);
	ICCWrite32(bytes + 72, 0x10000);
	ICCWrite32(bytes + 76, 0xd32d);
	CFDataRef data = CFDataCreate(NULL, bytes, sizeof bytes);
	if (!data)
		return NULL;
	ColorSyncMutableProfileRef profile = ColorSyncProfileCreate(data, NULL);
	CFRelease(data);
	if (profile)
	{
		profile->isMutable = true;
		profile->needsHeader = true;
	}
	return profile;
}

typedef struct {
	ICCTag tag;
	uint32_t newOffset, index;
	bool added;
} EditableTag;

static int compareTagOffsets(const void* lhs, const void* rhs)
{
	const EditableTag* a = lhs;
	const EditableTag* b = rhs;
	if (a->added != b->added)
		return a->added ? 1 : -1;
	if (a->tag.offset != b->tag.offset)
		return a->tag.offset < b->tag.offset ? -1 : 1;
	if (a->tag.size != b->tag.size)
		return a->tag.size < b->tag.size ? -1 : 1;
	return 0;
}

static void changeTag(ColorSyncMutableProfileRef ref, CFStringRef signature, CFDataRef replacement)
{
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*)profileOrNull(ref);
	uint32_t sig;
	if (!profile || !profile->isMutable || !signatureFromString(signature, &sig) ||
		(replacement && CFGetTypeID(replacement) != CFDataGetTypeID()))
		return;
	const CFIndex length = CFDataGetLength(profile->data);
	const uint8_t* old = CFDataGetBytePtr(profile->data);
	const uint32_t count = ICCProfileTagCount(old);
	const size_t replacementSize = replacement ? (size_t)CFDataGetLength(replacement) : 0;
	if ((size_t)count >= SIZE_MAX / sizeof(EditableTag) || replacementSize > UINT32_MAX)
		return;
	EditableTag* entries = calloc((size_t)count + 1, sizeof *entries);
	if (!entries)
		return;
	size_t n = 0;
	bool changed = replacement != NULL;
	for (uint32_t i = 0; i < count; i++)
	{
		ICCTag tag = ICCProfileTagAt(old, i);
		if (tag.signature == sig)
		{
			changed = true;
			continue;
		}
		entries[n] = (EditableTag){ .tag = tag, .index = n };
		n++;
	}
	if (replacement)
	{
		entries[n] = (EditableTag){ .tag = { sig, 0, replacementSize }, .index = n, .added = true };
		n++;
	}
	if (!changed || n > (LONG_MAX - ICC_HEADER_SIZE - 4)/12)
	{
		free(entries);
		return;
	}
	qsort(entries, n, sizeof *entries, compareTagOffsets);

	const size_t maxSize = LONG_MAX < UINT32_MAX ? LONG_MAX : UINT32_MAX;
	size_t end = ICC_HEADER_SIZE + 4 + 12*n;
	for (size_t i = 0; i < n; i++)
	{
		EditableTag* entry = &entries[i];
		const size_t size = entry->tag.size, pad = (4 - size%4)%4;
		if (i && !compareTagOffsets(entry, entry - 1))
		{
			entry->newOffset = entries[i-1].newOffset; // ICC permits several signatures to share their data.
			continue;
		}
		if ((!entry->added && (entry->tag.offset > (size_t)length || size > (size_t)length - entry->tag.offset)) ||
			(i && !entry->added && entry->tag.offset - entries[i-1].tag.offset < entries[i-1].tag.size) ||
			end > maxSize || size > maxSize - end || pad > maxSize - end - size)
		{
			free(entries);
			return;
		}
		entry->newOffset = end;
		end += size + pad;
	}

	uint8_t* bytes = calloc(1, end);
	if (bytes)
	{
		memcpy(bytes, old, ICC_HEADER_SIZE);
		ICCWrite32(bytes, end);
		ICCWrite32(bytes + ICC_HEADER_SIZE, n);
		for (size_t i = 0; i < n; i++)
		{
			const EditableTag* e = &entries[i];
			uint8_t* table = bytes + ICC_HEADER_SIZE + 4 + 12*e->index;
			ICCWrite32(table, e->tag.signature);
			ICCWrite32(table + 4, e->newOffset);
			ICCWrite32(table + 8, e->tag.size);
			if (e->tag.size && (!i || compareTagOffsets(e, e - 1)))
				memcpy(bytes + e->newOffset, e->added ? CFDataGetBytePtr(replacement) : old + e->tag.offset, e->tag.size);
		}
		if (bytes[8] == 4)
			ICCProfileComputeID(bytes, end, bytes + 84);
		CFDataRef data = CFDataCreate(NULL, bytes, (CFIndex)end);
		if (data)
		{
			CFRelease(profile->data);
			profile->data = data;
		}
		free(bytes);
	}
	free(entries);
}

void ColorSyncProfileSetTag(ColorSyncMutableProfileRef prof, CFStringRef signature, CFDataRef data)
{
	if (data)
		changeTag(prof, signature, data);
}

void ColorSyncProfileRemoveTag(ColorSyncMutableProfileRef prof, CFStringRef signature)
{
	changeTag(prof, signature, NULL);
}

bool ColorSyncProfileVerify(ColorSyncProfileRef prof, CFErrorRef* errors, CFErrorRef* warnings)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (errors)
		*errors = NULL;
	if (warnings)
		*warnings = NULL;
	bool valid = profile && !profile->needsHeader && ICCVerifyProfile(CFDataGetBytePtr(profile->data), CFDataGetLength(profile->data));
	if (!valid)
		setInvalidDataError(errors);
	return valid;
}

static double estimateCurve(const ICCTransferCurve* curve)
{
	if (!curve->count && !curve->function)
		return curve->p[0] ? curve->p[0] : 1;

	// QUIRK: nominal estimates for piecewise and sampled curves are rounded to tenths,
	// and a lifted black does not give a gamma estimate. Observed on macOS 27.3 arm64,
	// tier 2. Test: ColorSyncMacCompatibility.c, test_profile_gamma.
	if (fabs(ICCEvaluateCurve(curve, 0)) > 1e-6)
		return 0;
	double sum = 0, weight = 0;
	// GUESS: use a midtone fit to estimate the equivalent power for non-power curves.
	for (unsigned j = 16; j <= 20; j++)
	{
		double x = log(j/64.), y = ICCEvaluateCurve(curve, j/64.);
		if (y <= 0 || y > 1)
			return 0;
		sum += x*log(y);
		weight += x*x;
	}
	return round(10*sum/weight)/10;
}

float ColorSyncProfileEstimateGamma(ColorSyncProfileRef prof, CFErrorRef* error)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (error)
		*error = NULL;
	if (!profile)
	{
		setInvalidDataError(error);
		return 0;
	}

	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	uint32_t colorSpace = ICCRead32(bytes + 16);
	unsigned n = colorSpace == ICC_GRAY ? 1 : colorSpace == ICC_RGB ? 3 : 0;
	const char* channels = n == 1 ? "k" : "rgb";
	double sum = 0;
	for (unsigned i = 0; i < n; i++)
	{
		ICCTag tag;
		size_t used;
		ICCTransferCurve curve;
		if (!ICCProfileFindTag(bytes, SIG(channels[i],'T','R','C'), &tag) ||
			!ICCReadCurve(bytes + tag.offset, tag.size, &curve, &used))
			return 0;
		double estimated = estimateCurve(&curve);
		if (!estimated)
			return 0;
		sum += estimated;
	}
	return n ? (float)(sum/n) : 0;
}

float ColorSyncProfileEstimateGammaWithDisplayID(const int32_t displayID, CFErrorRef* error)
{
	ColorSyncProfileRef profile = ColorSyncProfileCreateWithDisplayID((uint32_t)displayID);
	// QUIRK: an unknown display supplies the default sRGB gamma without an error.
	// Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_profile_gamma.
	if (!profile)
		profile = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	if (!profile)
	{
		setInvalidDataError(error);
		return 0;
	}
	float gamma = ColorSyncProfileEstimateGamma(profile, error);
	CFRelease(profile);
	return gamma;
}

static bool hasCodedTransfer(ColorSyncProfileRef prof, unsigned characteristic)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
		return false;
	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	const uint32_t signature = ICC_SIG('c','i','c','p');
	ICCTag tag;
	if (!ICCProfileFindTag(bytes, signature, &tag) || tag.size != 12)
		return false;
	const uint8_t* data = bytes + tag.offset;
	// ITU-T H.273 defines the transfer characteristic in the second CICP field.
	// CICP classification of edited profiles was observed on macOS 27.3.
	return ICCRead32(data) == signature && data[9] == characteristic;
}

bool ColorSyncProfileIsHLGBased(ColorSyncProfileRef prof)
{
	return hasCodedTransfer(prof, 18);
}

bool ColorSyncProfileIsPQBased(ColorSyncProfileRef prof)
{
	return hasCodedTransfer(prof, 16);
}

bool ColorSyncProfileIsWideGamut(ColorSyncProfileRef prof)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
		return false;
	const uint8_t* data = CFDataGetBytePtr(profile->data);
	double xy[3][2];
	for (unsigned i = 0; i < 3; i++)
	{
		double xyz[3];
		if (!ICCReadXYZTag(data, SIG("rgb"[i],'X','Y','Z'), xyz))
			return false;
		double sum = xyz[0] + xyz[1] + xyz[2];
		if (sum <= 0)
			return false;
		xy[i][0] = xyz[0] / sum;
		xy[i][1] = xyz[1] / sum;
	}
	// GUESS: use a fixed area threshold just above the D50-adapted sRGB primary triangle.
	double twiceArea = (xy[1][0] - xy[0][0])*(xy[2][1] - xy[0][1]) -
		(xy[2][0] - xy[0][0])*(xy[1][1] - xy[0][1]);
	return fabs(twiceArea) > .244;
}

static const uint8_t* videoGammaTag(ColorSyncProfileRef prof, size_t* length)
{
	const struct __ColorSyncProfile* profile = profileOrNull(prof);
	if (!profile)
		return NULL;
	const uint8_t* bytes = CFDataGetBytePtr(profile->data);
	ICCTag tag;
	uint32_t signature = SIG('v','c','g','t');
	if (!ICCProfileFindTag(bytes, signature, &tag) || tag.size < 12 ||
		ICCRead32(bytes + tag.offset) != signature)
		return NULL;
	*length = tag.size;
	return bytes + tag.offset;
}

bool ColorSyncProfileGetDisplayTransferFormulaFromVCGT(ColorSyncProfileRef prof,
	float* redMin, float* redMax, float* redGamma, float* greenMin, float* greenMax,
	float* greenGamma, float* blueMin, float* blueMax, float* blueGamma)
{
	size_t length;
	const uint8_t* tag = videoGammaTag(prof, &length);
	if (!tag || length < 48 || ICCRead32(tag + 8) != 1)
		return false;
	float* outputs[] = { redGamma, redMin, redMax, greenGamma, greenMin, greenMax, blueGamma, blueMin, blueMax };
	float values[9];
	for (unsigned i = 0; i < 9; i++)
		values[i] = ICCRead32(tag + 12 + 4*i) / 65536.f;
	for (unsigned c = 0; c < 3; c++)
		if (values[c*3] <= 0 || values[c*3+1] > values[c*3+2] || values[c*3+2] > 1)
			return false;
	for (unsigned i = 0; i < 9; i++)
		if (outputs[i])
			*outputs[i] = values[i];
	return true;
}

CFDataRef ColorSyncProfileCreateDisplayTransferTablesFromVCGT(ColorSyncProfileRef prof, size_t* nSamples)
{
	if (nSamples)
		*nSamples = 0;
	size_t length;
	const uint8_t* tag = videoGammaTag(prof, &length);
	// QUIRK: only a sampled VCGT gives tables. A formula and a three-entry table
	// both return NULL and clear the count. Observed on macOS 27.3 arm64, tier 2.
	// Test: ColorSyncRobustness.c, vcgt.
	if (!tag || length < 18 || ICCRead32(tag + 8) != 0)
		return NULL;
	unsigned channels = ICCRead16(tag + 12), count = ICCRead16(tag + 14), width = ICCRead16(tag + 16);
	// GUESS: reject counts below the verified lower bound. Counts 10 through 14 remain unmeasured.
	if ((channels != 1 && channels != 3) || (width != 1 && width != 2) ||
		count < 15 || count > (length - 18)/(channels*width))
		return NULL;

	// Three native-endian float planes were observed on macOS 27.3.
	float* samples = malloc(3 * count * sizeof *samples);
	if (!samples)
		return NULL;
	for (unsigned c = 0; c < 3; c++)
		for (unsigned i = 0; i < count; i++)
		{
			const size_t j = (channels == 1 ? 0 : c)*count + i;
			samples[c*count+i] = width == 1 ? tag[18+j]/255.f : ICCRead16(tag+18+2*j)/65535.f;
		}
	CFDataRef data = CFDataCreate(NULL, (const uint8_t*)samples, 3 * count * sizeof *samples);
	free(samples);
	if (data && nSamples)
		*nSamples = count;
	return data;
}

// Darling cannot decode or create adaptive gain curve metadata without a defined representation.
bool ColorSyncProfileContainsHeadroomAdaptiveGainCurve(ColorSyncProfileRef prof)
{
	(void)prof;
	return false;
}

CFDictionaryRef ColorSyncProfileCopyHeadroomAdaptiveGainCurveInfoDictionary(ColorSyncProfileRef prof)
{
	(void)prof;
	return NULL;
}

CFDataRef ColorSyncProfileCopyHeadroomAdaptiveGainCurveMetadata(ColorSyncProfileRef prof)
{
	(void)prof;
	return NULL;
}

ColorSyncProfileRef ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveInfoDictionary(
	ColorSyncProfileRef prof, CFDictionaryRef info)
{
	(void)prof;
	(void)info;
	return NULL;
}

ColorSyncProfileRef ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveMetadata(
	ColorSyncProfileRef prof, CFDataRef metadata, CFDictionaryRef options)
{
	(void)prof;
	(void)metadata;
	(void)options;
	return NULL;
}

// Open each directory relative to the preceding one so a path cannot escape through a symlink.
static int openProfileParent(char* path, bool create, const char** name)
{
	if (path[0] != '/')
	{
		errno = EINVAL;
		return -1;
	}
	int fd = open("/", O_RDONLY | O_DIRECTORY);
	char* p = path + 1;
	while (fd >= 0)
	{
		char* end = strchr(p, '/');
		if (end)
			*end = 0;
		if (!p[0] || !strcmp(p, ".") || !strcmp(p, ".."))
		{
			close(fd);
			errno = EINVAL;
			return -1;
		}
		if (!end)
		{
			*name = p;
			return fd;
		}
		int next = openat(fd, p, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
		if (next < 0 && create && errno == ENOENT && (mkdirat(fd, p, 0755) == 0 || errno == EEXIST))
			next = openat(fd, p, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
		close(fd);
		*end = '/';
		fd = next;
		p = end + 1;
	}
	return -1;
}

static void ioError(CFErrorRef* error, int code)
{
	if (error)
		*error = CFErrorCreate(NULL, kCFErrorDomainPOSIX, code, NULL);
}

static bool writeProfile(int dir, const char* name, CFDataRef data)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static unsigned serial;
	char temp[64];
	int fd = -1;
	// Exclusive creation and linking give all-or-nothing publication and keep any older profile.
	for (unsigned i = 0; i < 128; i++)
	{
		pthread_mutex_lock(&lock);
		const unsigned number = serial++;
		pthread_mutex_unlock(&lock);
		snprintf(temp, sizeof temp, ".colorsync-%ld-%u", (long)getpid(), number);
		fd = openat(dir, temp, O_WRONLY | O_CREAT | O_EXCL, 0644);
		if (fd >= 0 || errno != EEXIST)
			break;
	}
	if (fd < 0)
		return false;
	const uint8_t* p = CFDataGetBytePtr(data);
	size_t remaining = CFDataGetLength(data);
	bool ok = true;
	while (remaining)
	{
		ssize_t n = write(fd, p, remaining < 65536 ? remaining : 65536);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
		{
			ok = false;
			break;
		}
		p += n;
		remaining -= (size_t)n;
	}
	int saved = errno;
	if (close(fd) && ok)
	{
		ok = false;
		saved = errno;
	}
	if (ok && linkat(dir, temp, dir, name, 0))
	{
		ok = false;
		saved = errno;
	}
	unlinkat(dir, temp, 0);
	errno = saved;
	return ok;
}

static bool profileSubpath(CFStringRef string, char relative[PATH_MAX])
{
	CFIndex count, length = CFStringGetLength(string);
	if (!length || CFStringGetBytes(string, CFRangeMake(0, length), kCFStringEncodingUTF8, 0,
		false, (uint8_t*)relative, PATH_MAX - 1, &count) != length || memchr(relative, 0, (size_t)count))
		return false;
	relative[count] = 0;
	for (const char* start = relative;;)
	{
		const char* slash = strchr(start, '/');
		size_t n = slash ? (size_t)(slash - start) : strlen(start);
		if (!n || (n == 1 && start[0] == '.') || (n == 2 && start[0] == '.' && start[1] == '.'))
			return false;
		if (!slash)
			return true;
		start = slash + 1;
	}
}

static pthread_mutex_t repositoryLock = PTHREAD_MUTEX_INITIALIZER;

bool ColorSyncProfileInstall(ColorSyncProfileRef prof, CFStringRef domain, CFStringRef subpath, CFErrorRef* error)
{
	if (error)
		*error = NULL;
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*)profileOrNull(prof);
	char folder[PATH_MAX] = "/Library/ColorSync/Profiles";
	if (!profile || !domain || CFGetTypeID(domain) != CFStringGetTypeID() ||
		!subpath || CFGetTypeID(subpath) != CFStringGetTypeID())
	{
		setInvalidDataError(error);
		return false;
	}
	if (CFEqual(domain, kColorSyncProfileUserDomain))
		userProfileFolder(folder);
	else if (!CFEqual(domain, kColorSyncProfileComputerDomain))
		folder[0] = 0;
	char relative[PATH_MAX], path[PATH_MAX];
	if (!folder[0] || !profileSubpath(subpath, relative) || !ColorSyncProfileVerify(prof, NULL, NULL))
	{
		setInvalidDataError(error);
		return false;
	}
	// GUESS: subpath is a relative filename with optional parent directories.
	const char* basename = strrchr(relative, '/');
	const char* extension = hasProfileExtension(basename ? basename + 1 : relative) ? "" : ".icc";
	int n = snprintf(path, sizeof path, "%s/%s%s", folder, relative, extension);
	if (n < 0 || (size_t)n >= sizeof path)
	{
		ioError(error, ENAMETOOLONG);
		return false;
	}
	char* saved = strdup(path);
	if (!saved)
	{
		ioError(error, ENOMEM);
		return false;
	}
	const char* name;
	int dir = openProfileParent(path, true, &name);
	bool ok = dir >= 0 && writeProfile(dir, name, profile->data);
	int code = errno;
	if (dir >= 0)
		close(dir);
	if (!ok)
	{
		free(saved);
		ioError(error, code);
		return false;
	}
	pthread_mutex_lock(&repositoryLock);
	free(profile->installedPath);
	profile->installedPath = saved;
	pthread_mutex_unlock(&repositoryLock);
	return true;
}

static bool pathInFolder(const char* path, const char* folder)
{
	size_t n = strlen(folder);
	return n && strncmp(path, folder, n) == 0 && path[n] == '/';
}

bool ColorSyncProfileUninstall(ColorSyncProfileRef prof, CFErrorRef* error)
{
	if (error)
		*error = NULL;
	struct __ColorSyncProfile* profile = (struct __ColorSyncProfile*)profileOrNull(prof);
	char path[PATH_MAX], folder[PATH_MAX];
	if (!profile)
	{
		setInvalidDataError(error);
		return false;
	}
	pthread_mutex_lock(&repositoryLock);
	if (profile->installedPath)
		memcpy(path, profile->installedPath, strlen(profile->installedPath)+1);
	else if (!profile->url || !CFURLGetFileSystemRepresentation(profile->url, true, (uint8_t*)path, sizeof path))
	{
		pthread_mutex_unlock(&repositoryLock);
		setInvalidDataError(error);
		return false;
	}
	userProfileFolder(folder);
	if (!pathInFolder(path, folder) && !pathInFolder(path, "/Library/ColorSync/Profiles"))
	{
		pthread_mutex_unlock(&repositoryLock);
		ioError(error, EACCES);
		return false;
	}
	const char* name;
	int dir = openProfileParent(path, false, &name);
	bool ok = dir >= 0 && unlinkat(dir, name, 0) == 0;
	int code = errno;
	if (dir >= 0)
		close(dir);
	if (ok)
	{
		free(profile->installedPath);
		profile->installedPath = NULL;
	}
	pthread_mutex_unlock(&repositoryLock);
	if (!ok)
		ioError(error, code);
	return ok;
}
