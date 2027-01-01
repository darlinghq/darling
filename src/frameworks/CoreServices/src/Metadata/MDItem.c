#include <CoreServices/MDItem.h>
#include <limits.h>
#include <pthread.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/stat.h>
#include <unistd.h>
#include <CoreFoundation/CFDate.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreFoundation/CFURL.h>
#include <dirent.h>
#include <errno.h>

struct __MDItem {
	CFRuntimeBase _base;

	CFStringRef path;
	CFStringRef name;
};

// XMP attributes
const CFStringRef kMDItemXMPCredit               = CFSTR("kMDItemXMPCredit");
const CFStringRef kMDItemXMPDigitalSourceType    = CFSTR("kMDItemXMPDigitalSourceType");

// common attributes
const CFStringRef kMDItemAttributeChangeDate     = CFSTR("kMDItemAttributeChangeDate");
const CFStringRef kMDItemAudiences               = CFSTR("kMDItemAudiences");
const CFStringRef kMDItemAuthorAddresses         = CFSTR("kMDItemAuthorAddresses");
const CFStringRef kMDItemAuthorEmailAddresses    = CFSTR("kMDItemAuthorEmailAddresses");
const CFStringRef kMDItemAuthors                 = CFSTR("kMDItemAuthors");
const CFStringRef kMDItemCFBundleIdentifier      = CFSTR("kMDItemCFBundleIdentifier");
const CFStringRef kMDItemCity                    = CFSTR("kMDItemCity");
const CFStringRef kMDItemComment                 = CFSTR("kMDItemComment");
const CFStringRef kMDItemContactKeywords         = CFSTR("kMDItemContactKeywords");
const CFStringRef kMDItemContentCreationDate     = CFSTR("kMDItemContentCreationDate");
const CFStringRef kMDItemContentModificationDate = CFSTR("kMDItemContentModificationDate");
const CFStringRef kMDItemContentType             = CFSTR("kMDItemContentType");
const CFStringRef kMDItemContributors            = CFSTR("kMDItemContributors");
const CFStringRef kMDItemCopyright               = CFSTR("kMDItemCopyright");
const CFStringRef kMDItemCountry                 = CFSTR("kMDItemCountry");
const CFStringRef kMDItemCoverage                = CFSTR("kMDItemCoverage");
const CFStringRef kMDItemCreator                 = CFSTR("kMDItemCreator");
const CFStringRef kMDItemDescription             = CFSTR("kMDItemDescription");
const CFStringRef kMDItemDueDate                 = CFSTR("kMDItemDueDate");
const CFStringRef kMDItemDurationSeconds         = CFSTR("kMDItemDurationSeconds");
const CFStringRef kMDItemEmailAddresses          = CFSTR("kMDItemEmailAddresses");
const CFStringRef kMDItemEncodingApplications    = CFSTR("kMDItemEncodingApplications");
const CFStringRef kMDItemFinderComment           = CFSTR("kMDItemFinderComment");
const CFStringRef kMDItemFonts                   = CFSTR("kMDItemFonts");
const CFStringRef kMDItemFSHasCustomIcon         = CFSTR("kMDItemFSHasCustomIcon");
const CFStringRef kMDItemFSIsStationery          = CFSTR("kMDItemFSIsStationery");
const CFStringRef kMDItemHeadline                = CFSTR("kMDItemHeadline");
const CFStringRef kMDItemIdentifier              = CFSTR("kMDItemIdentifier");
const CFStringRef kMDItemInformation             = CFSTR("kMDItemInformation");
const CFStringRef kMDItemInstantMessageAddresses = CFSTR("kMDItemInstantMessageAddresses");
const CFStringRef kMDItemInstructions            = CFSTR("kMDItemInstructions");
const CFStringRef kMDItemKeywords                = CFSTR("kMDItemKeywords");
const CFStringRef kMDItemKind                    = CFSTR("kMDItemKind");
const CFStringRef kMDItemLanguages               = CFSTR("kMDItemLanguages");
const CFStringRef kMDItemLastUsedDate            = CFSTR("kMDItemLastUsedDate");
const CFStringRef kMDItemNumberOfPages           = CFSTR("kMDItemNumberOfPages");
const CFStringRef kMDItemOrganizations           = CFSTR("kMDItemOrganizations");
const CFStringRef kMDItemPageHeight              = CFSTR("kMDItemPageHeight");
const CFStringRef kMDItemPageWidth               = CFSTR("kMDItemPageWidth");
const CFStringRef kMDItemParticipants            = CFSTR("kMDItemParticipants");
const CFStringRef kMDItemPhoneNumbers            = CFSTR("kMDItemPhoneNumbers");
const CFStringRef kMDItemProjects                = CFSTR("kMDItemProjects");
const CFStringRef kMDItemPublishers              = CFSTR("kMDItemPublishers");
const CFStringRef kMDItemRecipientAddresses      = CFSTR("kMDItemRecipientAddresses");
const CFStringRef kMDItemRecipientEmailAddresses = CFSTR("kMDItemRecipientEmailAddresses");
const CFStringRef kMDItemRecipients              = CFSTR("kMDItemRecipients");
const CFStringRef kMDItemRights                  = CFSTR("kMDItemRights");
const CFStringRef kMDItemSecurityMethod          = CFSTR("kMDItemSecurityMethod");
const CFStringRef kMDItemStarRating              = CFSTR("kMDItemStarRating");
const CFStringRef kMDItemStateOrProvince         = CFSTR("kMDItemStateOrProvince");
const CFStringRef kMDItemSubject                 = CFSTR("kMDItemSubject");
const CFStringRef kMDItemSupportFileType         = CFSTR("kMDItemSupportFileType");
const CFStringRef kMDItemTextContent             = CFSTR("kMDItemTextContent");
const CFStringRef kMDItemTheme                   = CFSTR("kMDItemTheme");
const CFStringRef kMDItemTitle                   = CFSTR("kMDItemTitle");
const CFStringRef kMDItemURL                     = CFSTR("kMDItemURL");
const CFStringRef kMDItemVersion                 = CFSTR("kMDItemVersion");
const CFStringRef kMDItemWhereFroms              = CFSTR("kMDItemWhereFroms");

// origin of downloaded or saved items (e.g. a mail attachment)
const CFStringRef kMDItemOriginApplicationIdentifier = CFSTR("kMDItemOriginApplicationIdentifier");
const CFStringRef kMDItemOriginMessageID             = CFSTR("kMDItemOriginMessageID");
const CFStringRef kMDItemOriginSenderDisplayName     = CFSTR("kMDItemOriginSenderDisplayName");
const CFStringRef kMDItemOriginSenderHandle          = CFSTR("kMDItemOriginSenderHandle");
const CFStringRef kMDItemOriginSubject               = CFSTR("kMDItemOriginSubject");
const CFStringRef kMDItemDestinationRecipients       = CFSTR("kMDItemDestinationRecipients");

// image attributes
const CFStringRef kMDItemAcquisitionMake     = CFSTR("kMDItemAcquisitionMake");
const CFStringRef kMDItemAcquisitionModel    = CFSTR("kMDItemAcquisitionModel");
const CFStringRef kMDItemAlbum               = CFSTR("kMDItemAlbum");
const CFStringRef kMDItemAltitude            = CFSTR("kMDItemAltitude");
const CFStringRef kMDItemAperture            = CFSTR("kMDItemAperture");
const CFStringRef kMDItemBitsPerSample       = CFSTR("kMDItemBitsPerSample");
const CFStringRef kMDItemColorSpace          = CFSTR("kMDItemColorSpace");
const CFStringRef kMDItemEXIFGPSVersion      = CFSTR("kMDItemEXIFGPSVersion");
const CFStringRef kMDItemEXIFVersion         = CFSTR("kMDItemEXIFVersion");
const CFStringRef kMDItemExposureMode        = CFSTR("kMDItemExposureMode");
const CFStringRef kMDItemExposureProgram     = CFSTR("kMDItemExposureProgram");
const CFStringRef kMDItemExposureTimeSeconds = CFSTR("kMDItemExposureTimeSeconds");
const CFStringRef kMDItemExposureTimeString  = CFSTR("kMDItemExposureTimeString");
const CFStringRef kMDItemFlashOnOff          = CFSTR("kMDItemFlashOnOff");
const CFStringRef kMDItemFNumber             = CFSTR("kMDItemFNumber");
const CFStringRef kMDItemFocalLength         = CFSTR("kMDItemFocalLength");
const CFStringRef kMDItemGPSTrack            = CFSTR("kMDItemGPSTrack");
const CFStringRef kMDItemHasAlphaChannel     = CFSTR("kMDItemHasAlphaChannel");
const CFStringRef kMDItemImageDirection      = CFSTR("kMDItemImageDirection");
const CFStringRef kMDItemISOSpeed            = CFSTR("kMDItemISOSpeed");
const CFStringRef kMDItemLatitude            = CFSTR("kMDItemLatitude");
const CFStringRef kMDItemLayerNames          = CFSTR("kMDItemLayerNames");
const CFStringRef kMDItemLongitude           = CFSTR("kMDItemLongitude");
const CFStringRef kMDItemMaxAperture         = CFSTR("kMDItemMaxAperture");
const CFStringRef kMDItemMeteringMode        = CFSTR("kMDItemMeteringMode");
const CFStringRef kMDItemNamedLocation       = CFSTR("kMDItemNamedLocation");
const CFStringRef kMDItemOrientation         = CFSTR("kMDItemOrientation");
const CFStringRef kMDItemPixelCount          = CFSTR("kMDItemPixelCount");
const CFStringRef kMDItemPixelHeight         = CFSTR("kMDItemPixelHeight");
const CFStringRef kMDItemPixelWidth          = CFSTR("kMDItemPixelWidth");
const CFStringRef kMDItemProfileName         = CFSTR("kMDItemProfileName");
const CFStringRef kMDItemRedEyeOnOff         = CFSTR("kMDItemRedEyeOnOff");
const CFStringRef kMDItemResolutionHeightDPI = CFSTR("kMDItemResolutionHeightDPI");
const CFStringRef kMDItemResolutionWidthDPI  = CFSTR("kMDItemResolutionWidthDPI");
const CFStringRef kMDItemSpeed               = CFSTR("kMDItemSpeed");
const CFStringRef kMDItemTimestamp           = CFSTR("kMDItemTimestamp");
const CFStringRef kMDItemWhiteBalance        = CFSTR("kMDItemWhiteBalance");

// video attributes
const CFStringRef kMDItemAudioBitRate   = CFSTR("kMDItemAudioBitRate");
const CFStringRef kMDItemCodecs         = CFSTR("kMDItemCodecs");
const CFStringRef kMDItemDeliveryType   = CFSTR("kMDItemDeliveryType");
const CFStringRef kMDItemDirector       = CFSTR("kMDItemDirector");
const CFStringRef kMDItemGenre          = CFSTR("kMDItemGenre");
const CFStringRef kMDItemMediaTypes     = CFSTR("kMDItemMediaTypes");
const CFStringRef kMDItemOriginalFormat = CFSTR("kMDItemOriginalFormat");
const CFStringRef kMDItemOriginalSource = CFSTR("kMDItemOriginalSource");
const CFStringRef kMDItemPerformers     = CFSTR("kMDItemPerformers");
const CFStringRef kMDItemProducer       = CFSTR("kMDItemProducer");
const CFStringRef kMDItemStreamable     = CFSTR("kMDItemStreamable");
const CFStringRef kMDItemTotalBitRate   = CFSTR("kMDItemTotalBitRate");
const CFStringRef kMDItemVideoBitRate   = CFSTR("kMDItemVideoBitRate");

// audio attributes
const CFStringRef kMDItemAppleLoopDescriptors      = CFSTR("kMDItemAppleLoopDescriptors");
const CFStringRef kMDItemAppleLoopsKeyFilterType   = CFSTR("kMDItemAppleLoopsKeyFilterType");
const CFStringRef kMDItemAppleLoopsLoopMode        = CFSTR("kMDItemAppleLoopsLoopMode");
const CFStringRef kMDItemAppleLoopsRootKey         = CFSTR("kMDItemAppleLoopsRootKey");
const CFStringRef kMDItemAudioChannelCount         = CFSTR("kMDItemAudioChannelCount");
const CFStringRef kMDItemAudioEncodingApplication  = CFSTR("kMDItemAudioEncodingApplication");
const CFStringRef kMDItemAudioSampleRate           = CFSTR("kMDItemAudioSampleRate");
const CFStringRef kMDItemAudioTrackNumber          = CFSTR("kMDItemAudioTrackNumber");
const CFStringRef kMDItemComposer                  = CFSTR("kMDItemComposer");
const CFStringRef kMDItemIsGeneralMIDISequence     = CFSTR("kMDItemIsGeneralMIDISequence");
const CFStringRef kMDItemKeySignature              = CFSTR("kMDItemKeySignature");
const CFStringRef kMDItemLyricist                  = CFSTR("kMDItemLyricist");
const CFStringRef kMDItemMusicalGenre              = CFSTR("kMDItemMusicalGenre");
const CFStringRef kMDItemMusicalInstrumentCategory = CFSTR("kMDItemMusicalInstrumentCategory");
const CFStringRef kMDItemMusicalInstrumentName     = CFSTR("kMDItemMusicalInstrumentName");
const CFStringRef kMDItemRecordingDate             = CFSTR("kMDItemRecordingDate");
const CFStringRef kMDItemRecordingYear             = CFSTR("kMDItemRecordingYear");
const CFStringRef kMDItemTempo                     = CFSTR("kMDItemTempo");
const CFStringRef kMDItemTimeSignature             = CFSTR("kMDItemTimeSignature");

// filesystem attributes
const CFStringRef kMDItemDisplayName         = CFSTR("kMDItemDisplayName");
const CFStringRef kMDItemFSContentChangeDate = CFSTR("kMDItemFSContentChangeDate");
const CFStringRef kMDItemFSCreationDate      = CFSTR("kMDItemFSCreationDate");
const CFStringRef kMDItemFSExists            = CFSTR("kMDItemFSExists");
const CFStringRef kMDItemFSInvisible         = CFSTR("kMDItemFSInvisible");
const CFStringRef kMDItemFSIsExtensionHidden = CFSTR("kMDItemFSIsExtensionHidden");
const CFStringRef kMDItemFSIsReadable        = CFSTR("kMDItemFSIsReadable");
const CFStringRef kMDItemFSIsWriteable       = CFSTR("kMDItemFSIsWriteable");
const CFStringRef kMDItemFSLabel             = CFSTR("kMDItemFSLabel");
const CFStringRef kMDItemFSName              = CFSTR("kMDItemFSName");
const CFStringRef kMDItemFSNodeCount         = CFSTR("kMDItemFSNodeCount");
const CFStringRef kMDItemFSOwnerGroupID      = CFSTR("kMDItemFSOwnerGroupID");
const CFStringRef kMDItemFSOwnerUserID       = CFSTR("kMDItemFSOwnerUserID");
const CFStringRef kMDItemFSSize              = CFSTR("kMDItemFSSize");
const CFStringRef kMDItemPath                = CFSTR("kMDItemPath");

// misc. attributes
const CFStringRef kMDItemApplicationCategories   = CFSTR("kMDItemApplicationCategories");
const CFStringRef kMDItemCameraOwner             = CFSTR("kMDItemCameraOwner");
const CFStringRef kMDItemContentTypeTree         = CFSTR("kMDItemContentTypeTree");
const CFStringRef kMDItemDateAdded               = CFSTR("kMDItemDateAdded");
const CFStringRef kMDItemDownloadedDate          = CFSTR("kMDItemDownloadedDate");
const CFStringRef kMDItemEditors                 = CFSTR("kMDItemEditors");
const CFStringRef kMDItemExecutableArchitectures = CFSTR("kMDItemExecutableArchitectures");
const CFStringRef kMDItemExecutablePlatform      = CFSTR("kMDItemExecutablePlatform");
const CFStringRef kMDItemFocalLength35mm         = CFSTR("kMDItemFocalLength35mm");
const CFStringRef kMDItemGPSAreaInformation      = CFSTR("kMDItemGPSAreaInformation");
const CFStringRef kMDItemGPSDateStamp            = CFSTR("kMDItemGPSDateStamp");
const CFStringRef kMDItemGPSDestBearing          = CFSTR("kMDItemGPSDestBearing");
const CFStringRef kMDItemGPSDestDistance         = CFSTR("kMDItemGPSDestDistance");
const CFStringRef kMDItemGPSDestLatitude         = CFSTR("kMDItemGPSDestLatitude");
const CFStringRef kMDItemGPSDestLongitude        = CFSTR("kMDItemGPSDestLongitude");
const CFStringRef kMDItemGPSDifferental          = CFSTR("kMDItemGPSDifferental");
const CFStringRef kMDItemGPSDOP                  = CFSTR("kMDItemGPSDOP");
const CFStringRef kMDItemGPSMapDatum             = CFSTR("kMDItemGPSMapDatum");
const CFStringRef kMDItemGPSMeasureMode          = CFSTR("kMDItemGPSMeasureMode");
const CFStringRef kMDItemGPSProcessingMethod     = CFSTR("kMDItemGPSProcessingMethod");
const CFStringRef kMDItemGPSStatus               = CFSTR("kMDItemGPSStatus");
const CFStringRef kMDItemHTMLContent             = CFSTR("kMDItemHTMLContent");
const CFStringRef kMDItemIsApplicationManaged    = CFSTR("kMDItemIsApplicationManaged");
const CFStringRef kMDItemIsLikelyJunk            = CFSTR("kMDItemIsLikelyJunk");
const CFStringRef kMDItemLabelIcon               = CFSTR("kMDItemLabelIcon");
const CFStringRef kMDItemLabelID                 = CFSTR("kMDItemLabelID");
const CFStringRef kMDItemLabelKind               = CFSTR("kMDItemLabelKind");
const CFStringRef kMDItemLabelUUID               = CFSTR("kMDItemLabelUUID");
const CFStringRef kMDItemLensModel               = CFSTR("kMDItemLensModel");

static CFTypeID __kMDItemTypeID = _kCFRuntimeNotATypeID;

static void _MDItemFinalize(CFTypeRef object) {
	const struct __MDItem *item = object;
	CFRelease(item->path);
	CFRelease(item->name);
}

static const CFRuntimeClass __MDItemClass = {
	_kCFRuntimeScannedObject, // version
	"MDItem",                 // class name
	NULL,                     // init
	NULL,                     // copy
	_MDItemFinalize,          // deinit
	NULL,                     // equal
	NULL,                     // hash
	NULL,                     // formatting description
	NULL,                     // debug description
};

static void _MDItemRegisterClass(void) {
	__kMDItemTypeID = _CFRuntimeRegisterClass(&__MDItemClass);
}

CFTypeID MDItemGetTypeID() {
	static pthread_once_t initOnce = PTHREAD_ONCE_INIT;
	pthread_once(&initOnce, _MDItemRegisterClass);
	return __kMDItemTypeID;
};

MDItemRef MDItemCreateWithURL(CFAllocatorRef allocator, CFURLRef url) {
	if (!url)
		return NULL;

	CFStringRef scheme = CFURLCopyScheme(url);
	bool local = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	if (!local)
		return NULL;

	CFStringRef host = CFURLCopyHostName(url);
	local = !host || CFStringGetLength(host) == 0 ||
		CFStringCompare(host, CFSTR("localhost"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (host)
		CFRelease(host);
	if (!local)
		return NULL;

	UInt8 filename[PATH_MAX];
	char resolved[PATH_MAX];
	if (!CFURLGetFileSystemRepresentation(url, true, filename, sizeof(filename)) ||
		!realpath((const char *)filename, resolved))
		return NULL;

	CFStringRef path = CFStringCreateWithFileSystemRepresentation(allocator, resolved);
	if (!path)
		return NULL;
	const char *basename = strrchr(resolved, '/');
	CFStringRef name = CFStringCreateWithFileSystemRepresentation(allocator, basename[1] ? basename + 1 : basename);
	if (!name) {
		CFRelease(path);
		return NULL;
	}

	MDItemRef item = (MDItemRef)_CFRuntimeCreateInstance(allocator, MDItemGetTypeID(),
		sizeof(struct __MDItem) - sizeof(CFRuntimeBase), NULL);
	if (!item) {
		CFRelease(name);
		CFRelease(path);
		return NULL;
	}
	item->path = path;
	item->name = name;
	return item;
}

MDItemRef MDItemCreate(CFAllocatorRef allocator, CFStringRef path) {
	if (!path || CFStringGetLength(path) == 0)
		return NULL;
	CFURLRef url = CFURLCreateWithFileSystemPath(allocator, path, kCFURLPOSIXPathStyle, false);
	if (!url)
		return NULL;

	MDItemRef item = MDItemCreateWithURL(allocator, url);
	CFRelease(url);
	return item;
}

static bool _MDItemStat(MDItemRef item, struct stat *info) {
	char filename[PATH_MAX];
	memset(info, 0, sizeof(*info));
	if (CFStringGetFileSystemRepresentation(item->path, filename, sizeof(filename)) &&
		stat(filename, info) == 0)
		return true;
	memset(info, 0, sizeof(*info));
	return false;
}

static CFDateRef _MDItemCreateDate(struct timespec time) {
	return CFDateCreate(NULL, time.tv_sec - kCFAbsoluteTimeIntervalSince1970 + time.tv_nsec / 1e9);
}

static CFDateRef _MDItemCopyCreationDate(MDItemRef item, bool exists) {
	if (!exists)
		return _MDItemCreateDate((struct timespec){0});

	char filename[PATH_MAX];
	struct attrlist attributes = {
		.bitmapcount = ATTR_BIT_MAP_COUNT,
		.commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_CRTIME,
	};
	struct {
		uint32_t length;
		attribute_set_t returned;
		struct timespec created;
	} result = {0};
	if (!CFStringGetFileSystemRepresentation(item->path, filename, sizeof(filename)) ||
		getattrlist(filename, &attributes, &result, sizeof(result), 0) != 0 ||
		!(result.returned.commonattr & ATTR_CMN_CRTIME) ||
		result.length < sizeof(result))
		return NULL;
	return _MDItemCreateDate(result.created);
}

static CFTypeRef _MDItemCopyResourceProperty(MDItemRef item, const struct stat *info, CFStringRef key) {
	char filename[PATH_MAX];
	if (!CFStringGetFileSystemRepresentation(item->path, filename, sizeof(filename)))
		return NULL;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)filename, strlen(filename),
		S_ISDIR(info->st_mode));
	if (!url)
		return NULL;
	CFTypeRef result = NULL;
	if (!CFURLCopyResourcePropertyForKey(url, key, &result, NULL) && result) {
		CFRelease(result);
		result = NULL;
	}
	CFRelease(url);
	return result;
}

// QUIRK: FSSize and FSNodeCount of an unindexed folder are the number of its immediate entries, not the
// size of the directory object. Evidence: black-box observation of the public MDItem calls on macOS 26.7.3
// (tier 2). Test: tests/mditem-file-metadata.c (folder size and node count).
static bool _MDItemCountEntries(MDItemRef item, SInt64 *count) {
	char filename[PATH_MAX];
	if (!CFStringGetFileSystemRepresentation(item->path, filename, sizeof(filename)))
		return false;
	DIR *directory = opendir(filename);
	if (!directory)
		return false;
	SInt64 entries = 0;
	struct dirent *entry;
	errno = 0;
	while ((entry = readdir(directory)) != NULL) {
		if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
			++entries;
	}
	int error = errno;
	closedir(directory);
	if (error)
		return false;
	*count = entries;
	return true;
}

static CFTypeRef _MDItemCopyAttribute(MDItemRef item, CFStringRef name, const struct stat *info, bool exists) {
	if (!name || CFGetTypeID(name) != CFStringGetTypeID())
		return NULL;
	if (CFEqual(name, kMDItemFSName) || CFEqual(name, kMDItemDisplayName))
		return exists ? CFRetain(item->name) : NULL;
	if (CFEqual(name, kMDItemPath))
		return exists ? CFRetain(item->path) : NULL;
	if (CFEqual(name, kMDItemFSInvisible))
		return CFRetain(exists && ((info->st_flags & UF_HIDDEN) || CFStringHasPrefix(item->name, CFSTR(".")))
			? kCFBooleanTrue : kCFBooleanFalse);
	if (CFEqual(name, kMDItemFSCreationDate))
		return _MDItemCopyCreationDate(item, exists);
	if (CFEqual(name, kMDItemFSContentChangeDate))
		return _MDItemCreateDate(info->st_mtimespec);

	if (CFEqual(name, kMDItemContentType))
		return exists ? _MDItemCopyResourceProperty(item, info, kCFURLTypeIdentifierKey) : NULL;
	if (CFEqual(name, kMDItemFSIsExtensionHidden))
		return exists ? _MDItemCopyResourceProperty(item, info, kCFURLHasHiddenExtensionKey) : NULL;
	if (CFEqual(name, kMDItemFSLabel))
		return exists ? _MDItemCopyResourceProperty(item, info, kCFURLLabelNumberKey) : NULL;

	SInt64 value;
	if (CFEqual(name, kMDItemFSSize) || CFEqual(name, kMDItemFSNodeCount)) {
		if (!exists)
			value = 0;
		else if (S_ISDIR(info->st_mode) && !_MDItemCountEntries(item, &value))
			return NULL;
		else if (!S_ISDIR(info->st_mode))
			value = info->st_size;
	} else if (CFEqual(name, kMDItemFSOwnerUserID))
		value = info->st_uid;
	else if (CFEqual(name, kMDItemFSOwnerGroupID))
		value = info->st_gid;
	else
		return NULL;
	return CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
}

CFTypeRef MDItemCopyAttribute(MDItemRef item, CFStringRef name) {
	if (!item)
		return NULL;
	struct stat info;
	bool exists = _MDItemStat(item, &info);
	return _MDItemCopyAttribute(item, name, &info, exists);
}

static void _MDItemAddAttribute(CFMutableDictionaryRef values, MDItemRef item, CFStringRef name,
	const struct stat *info, bool exists) {
	CFTypeRef value = _MDItemCopyAttribute(item, name, info, exists);
	if (value) {
		CFDictionarySetValue(values, name, value);
		CFRelease(value);
	}
}

CFDictionaryRef MDItemCopyAttributes(MDItemRef item, CFArrayRef names) {
	if (!item || !names)
		return NULL;
	CFMutableDictionaryRef values = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	if (!values)
		return NULL;

	struct stat info;
	bool exists = _MDItemStat(item, &info);
	CFIndex count = CFArrayGetCount(names);
	for (CFIndex index = 0; index < count; ++index)
		_MDItemAddAttribute(values, item, CFArrayGetValueAtIndex(names, index), &info, exists);
	return values;
}

// The native two-argument API returns one attribute dictionary per item, preserving input order and leaving
// unknown attributes out of each row.
CFArrayRef MDItemCopyAttributesBulk(CFArrayRef items, CFArrayRef names) {
	if (!items || CFGetTypeID(items) != CFArrayGetTypeID() ||
			!names || CFGetTypeID(names) != CFArrayGetTypeID())
		return NULL;

	CFIndex count = CFArrayGetCount(items);
	CFMutableArrayRef result = CFArrayCreateMutable(NULL, count, &kCFTypeArrayCallBacks);
	if (!result)
		return NULL;

	CFTypeID itemType = MDItemGetTypeID();
	for (CFIndex index = 0; index < count; ++index) {
		CFTypeRef object = CFArrayGetValueAtIndex(items, index);
		CFDictionaryRef attributes = object && CFGetTypeID(object) == itemType ?
			MDItemCopyAttributes((MDItemRef)object, names) : NULL;
		if (!attributes) {
			CFRelease(result);
			return NULL;
		}
		CFArrayAppendValue(result, attributes);
		CFRelease(attributes);
	}
	return result;
}

static CFDictionaryRef _MDItemCopyAttributeArguments(MDItemRef item, va_list args) {
	if (!item)
		return NULL;
	CFMutableDictionaryRef values = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	if (!values)
		return NULL;

	struct stat info;
	bool exists = _MDItemStat(item, &info);
	CFStringRef name;
	while ((name = va_arg(args, CFStringRef)) != NULL)
		_MDItemAddAttribute(values, item, name, &info, exists);
	return values;
}

CFDictionaryRef MDItemCopyAttributeList(MDItemRef item, ...) {
	va_list args;
	va_start(args, item);
	CFDictionaryRef result = _MDItemCopyAttributeArguments(item, args);
	va_end(args);
	return result;
}

CFDictionaryRef __MDItemCopyAttributesEllipsis1(MDItemRef item, ...) {
	va_list args;
	va_start(args, item);
	CFDictionaryRef result = _MDItemCopyAttributeArguments(item, args);
	va_end(args);
	return result;
}

CFArrayRef MDItemCopyAttributeNames(MDItemRef item) {
	if (!item)
		return NULL;
	const void *names[] = {
		kMDItemFSSize, kMDItemFSOwnerUserID, kMDItemFSOwnerGroupID, kMDItemFSInvisible,
		kMDItemFSContentChangeDate, kMDItemFSName, kMDItemDisplayName, kMDItemPath, kMDItemFSCreationDate,
		kMDItemFSNodeCount, kMDItemContentType, kMDItemFSIsExtensionHidden, kMDItemFSLabel,
	};
	struct stat info;
	bool exists = _MDItemStat(item, &info);
	const void *available[sizeof(names) / sizeof(*names)];
	CFIndex count = 0;
	for (size_t index = 0; index < sizeof(names) / sizeof(*names); ++index) {
		CFTypeRef value = _MDItemCopyAttribute(item, names[index], &info, exists);
		if (value) {
			available[count++] = names[index];
			CFRelease(value);
		}
	}
	return CFArrayCreate(NULL, available, count, &kCFTypeArrayCallBacks);
}

Boolean MDItemSetAttribute(MDItemRef item, CFStringRef name, CFTypeRef value) {
	// i'm guessing falsy return indicates error? (this is a private function, and the code calling it does no error checking)
	return false;
};

// No item has a cache file: per MDItem.h the handler gets one XPC null per item. xpc_null_create
// is looked up at runtime and is a singleton, so the array needs no retain callbacks.
#if __BLOCKS__  // the ppc slice is built by a compiler without blocks
void MDItemGetCacheFileDescriptors(CFArrayRef items, void (^completionHandler)(CFArrayRef array)) {
	if (!completionHandler) {
		return;
	}
	CFIndex n = items ? CFArrayGetCount(items) : 0;
	void *(*xpcNull)(void) = dlsym(RTLD_DEFAULT, "xpc_null_create");
	const void **nulls = calloc(n ? n : 1, sizeof(void *));
	for (CFIndex i = 0; i < n; i++) {
		nulls[i] = xpcNull ? xpcNull() : kCFNull;
	}
	static const CFArrayCallBacks noCallBacks;
	CFArrayRef result = CFArrayCreate(kCFAllocatorSystemDefault, nulls, n, &noCallBacks);
	free(nulls);
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		completionHandler(result);
		CFRelease(result);
	});
}
#endif

// Private SPI used by Mail. Signatures are inferred from callers; Darling has no Spotlight store,
// so nothing is recorded and the functions report that nothing was done.
void _MDRegisterMailClient(void) {
};

Boolean _MDItemMarkAsDownloaded(CFTypeRef item, CFTypeRef whereFrom, CFTypeRef attributes) {
	return false;
};

Boolean _MDItemSetPrivateAttributes(CFTypeRef item, CFTypeRef attributes, CFTypeRef options) {
	return false;
};
