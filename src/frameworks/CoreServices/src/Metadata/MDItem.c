#include <CoreServices/MDItem.h>
#include <CoreFoundation/CFNumber.h>
#include <CoreFoundation/CFRuntime.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct __MDItem {
	CFRuntimeBase _base;

	CFURLRef url;
};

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

static void _MDItemFinalize(CFTypeRef object)
{
	MDItemRef item = (MDItemRef)object;
	if (item->url)
		CFRelease(item->url);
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

MDItemRef MDItemCreateWithURL(CFAllocatorRef allocator, CFURLRef url)
{
	if (!url || CFGetTypeID(url) != CFURLGetTypeID())
		return NULL;

	CFStringRef scheme = CFURLCopyScheme(url);
	Boolean isFile = scheme && CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	if (scheme)
		CFRelease(scheme);
	if (!isFile)
		return NULL;

	char path[PATH_MAX];
	char resolved[PATH_MAX];
	struct stat info;
	if (!CFURLGetFileSystemRepresentation(url, true, (UInt8 *)path, sizeof(path)) ||
			!realpath(path, resolved) || stat(resolved, &info) != 0)
		return NULL;

	CFURLRef file = CFURLCreateFromFileSystemRepresentation(allocator,
			(const UInt8 *)resolved, strlen(resolved), S_ISDIR(info.st_mode));
	if (!file)
		return NULL;

	MDItemRef item = (MDItemRef)_CFRuntimeCreateInstance(allocator, MDItemGetTypeID(),
			sizeof(struct __MDItem) - sizeof(CFRuntimeBase), NULL);
	if (!item) {
		CFRelease(file);
		return NULL;
	}
	item->url = file;
	return item;
}

MDItemRef MDItemCreate(CFAllocatorRef allocator, CFStringRef path)
{
	if (!path || CFGetTypeID(path) != CFStringGetTypeID() || CFStringGetLength(path) == 0)
		return NULL;

	CFURLRef url = CFURLCreateWithFileSystemPath(allocator, path, kCFURLPOSIXPathStyle, false);
	if (!url)
		return NULL;

	MDItemRef item = MDItemCreateWithURL(allocator, url);
	CFRelease(url);
	return item;
}

static const struct {
	const CFStringRef *name;
	const CFStringRef *resourceKey;
} fileAttributes[] = {
	{ &kMDItemFSName, &kCFURLNameKey },
	{ &kMDItemFSCreationDate, &kCFURLCreationDateKey },
	{ &kMDItemFSContentChangeDate, &kCFURLContentModificationDateKey },
	{ &kMDItemFSInvisible, &kCFURLIsHiddenKey },
	{ &kMDItemFSIsExtensionHidden, &kCFURLHasHiddenExtensionKey },
	{ &kMDItemFSLabel, &kCFURLLabelNumberKey },
};

static const CFStringRef *const statAttributes[] = {
	&kMDItemFSSize,
	&kMDItemFSNodeCount,
	&kMDItemFSOwnerUserID,
	&kMDItemFSOwnerGroupID,
};

static CFTypeRef _MDItemCopyResourceProperty(MDItemRef item, CFStringRef key)
{
	CFTypeRef result = NULL;
	if (CFURLCopyResourcePropertyForKey(item->url, key, &result, NULL))
		return result;
	if (result)
		CFRelease(result);
	return NULL;
}

static CFNumberRef _MDItemCopyStatAttribute(MDItemRef item, CFStringRef name)
{
	char path[PATH_MAX];
	struct stat info;
	if (!CFURLGetFileSystemRepresentation(item->url, true, (UInt8 *)path, sizeof(path)) ||
			stat(path, &info) != 0)
		return NULL;

	int64_t value = 0;
	if (CFEqual(name, kMDItemFSOwnerUserID)) {
		value = info.st_uid;
	} else if (CFEqual(name, kMDItemFSOwnerGroupID)) {
		value = info.st_gid;
	} else if (!S_ISDIR(info.st_mode)) {
		value = info.st_size;
	} else {
		// QUIRK: FSSize and FSNodeCount both report the number of immediate
		// directory entries for an unindexed folder (macOS 26.7.3 public
		// MDItem calls, mditem-file-metadata fixture).
		DIR *directory = opendir(path);
		if (!directory)
			return NULL;

		struct dirent *entry;
		errno = 0;
		while ((entry = readdir(directory)) != NULL) {
			if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
				++value;
		}
		int error = errno;
		closedir(directory);
		if (error)
			return NULL;
	}
	return CFNumberCreate(CFGetAllocator(item), kCFNumberSInt64Type, &value);
}

CFTypeRef MDItemCopyAttribute(MDItemRef item, CFStringRef name)
{
	if (!item || !name || CFGetTypeID(name) != CFStringGetTypeID())
		return NULL;

	for (size_t i = 0; i < sizeof(fileAttributes) / sizeof(fileAttributes[0]); ++i) {
		if (CFEqual(name, *fileAttributes[i].name))
			return _MDItemCopyResourceProperty(item, *fileAttributes[i].resourceKey);
	}
	for (size_t i = 0; i < sizeof(statAttributes) / sizeof(statAttributes[0]); ++i) {
		if (CFEqual(name, *statAttributes[i]))
			return _MDItemCopyStatAttribute(item, name);
	}
	if (CFEqual(name, kMDItemPath))
		return CFURLCopyFileSystemPath(item->url, kCFURLPOSIXPathStyle);
	if (CFEqual(name, kMDItemDisplayName))
		return _MDItemCopyResourceProperty(item, kCFURLLocalizedNameKey);
	if (CFEqual(name, kMDItemContentType))
		return _MDItemCopyResourceProperty(item, kCFURLTypeIdentifierKey);
	return NULL;
}

static void _MDItemAddAttribute(CFMutableDictionaryRef result, MDItemRef item, CFStringRef name)
{
	CFTypeRef value = MDItemCopyAttribute(item, name);
	if (value) {
		CFDictionarySetValue(result, name, value);
		CFRelease(value);
	}
}

CFDictionaryRef MDItemCopyAttributes(MDItemRef item, CFArrayRef names)
{
	if (!item || !names || CFGetTypeID(names) != CFArrayGetTypeID())
		return NULL;

	CFMutableDictionaryRef result = CFDictionaryCreateMutable(CFGetAllocator(item),
			CFArrayGetCount(names), &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!result)
		return NULL;

	for (CFIndex i = 0; i < CFArrayGetCount(names); ++i)
		_MDItemAddAttribute(result, item, CFArrayGetValueAtIndex(names, i));
	return result;
}

// The native two-argument API returns one attribute dictionary per item,
// preserving input order and leaving unknown attributes out of each row.
// Verified on macOS 26.7.3 by tests/mditem-bulk.c.
CFArrayRef MDItemCopyAttributesBulk(CFArrayRef items, CFArrayRef names)
{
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

CFDictionaryRef MDItemCopyAttributeList(MDItemRef item, ...)
{
	if (!item)
		return NULL;

	CFMutableDictionaryRef result = CFDictionaryCreateMutable(CFGetAllocator(item), 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (!result)
		return NULL;

	va_list args;
	va_start(args, item);
	CFStringRef name;
	while ((name = va_arg(args, CFStringRef)) != NULL)
		_MDItemAddAttribute(result, item, name);
	va_end(args);
	return result;
}

CFArrayRef MDItemCopyAttributeNames(MDItemRef item)
{
	if (!item)
		return NULL;

	CFMutableArrayRef result = CFArrayCreateMutable(CFGetAllocator(item), 0, &kCFTypeArrayCallBacks);
	if (!result)
		return NULL;

	for (size_t i = 0; i < sizeof(fileAttributes) / sizeof(fileAttributes[0]); ++i) {
		CFStringRef name = *fileAttributes[i].name;
		CFTypeRef value = _MDItemCopyResourceProperty(item, *fileAttributes[i].resourceKey);
		if (value) {
			CFArrayAppendValue(result, name);
			CFRelease(value);
		}
	}
	for (size_t i = 0; i < sizeof(statAttributes) / sizeof(statAttributes[0]); ++i) {
		CFStringRef name = *statAttributes[i];
		CFTypeRef value = _MDItemCopyStatAttribute(item, name);
		if (value) {
			CFArrayAppendValue(result, name);
			CFRelease(value);
		}
	}
	return result;
}

Boolean MDItemSetAttribute(MDItemRef item, CFStringRef name, CFTypeRef value) {
	// i'm guessing falsy return indicates error? (this is a private function, and the code calling it does no error checking)
	return false;
};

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
