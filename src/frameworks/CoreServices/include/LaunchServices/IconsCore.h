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

#ifndef _LS_ICONSCORE_H
#define _LS_ICONSCORE_H

#include <os/availability.h>
#include <CoreServices/CoreServices.h>
#include <OSServices/OSServices.h>

#ifdef __cplusplus
extern "C" {
#endif

// An IconRef identifies icon data that is shared and reference counted; NULL is never valid.
typedef struct OpaqueIconRef *IconRef;
typedef UInt32 IconServicesUsageFlags;

enum {
	kSystemIconsCreator = 'macs'
};

// Standard icon types, to be used with the creator kSystemIconsCreator
enum {
	kClipboardIcon = 'CLIP',
	kClippingUnknownTypeIcon = 'clpu',
	kClippingPictureTypeIcon = 'clpp',
	kClippingTextTypeIcon = 'clpt',
	kClippingSoundTypeIcon = 'clps',
	kDesktopIcon = 'desk',
	kFinderIcon = 'FNDR',
	kComputerIcon = 'root',
	kFontSuitcaseIcon = 'FFIL',
	kFullTrashIcon = 'ftrh',
	kGenericApplicationIcon = 'APPL',
	kGenericCDROMIcon = 'cddr',
	kGenericControlPanelIcon = 'APPC',
	kGenericControlStripModuleIcon = 'sdev',
	kGenericComponentIcon = 'thng',
	kGenericDeskAccessoryIcon = 'APPD',
	kGenericDocumentIcon = 'docu',
	kGenericEditionFileIcon = 'edtf',
	kGenericExtensionIcon = 'INIT',
	kGenericFileServerIcon = 'srvr',
	kGenericFontIcon = 'ffil',
	kGenericFontScalerIcon = 'sclr',
	kGenericFloppyIcon = 'flpy',
	kGenericHardDiskIcon = 'hdsk',
	kGenericIDiskIcon = 'idsk',
	kGenericRemovableMediaIcon = 'rmov',
	kGenericMoverObjectIcon = 'movr',
	kGenericPCCardIcon = 'pcmc',
	kGenericPreferencesIcon = 'pref',
	kGenericQueryDocumentIcon = 'qery',
	kGenericRAMDiskIcon = 'ramd',
	kGenericSharedLibaryIcon = 'shlb',
	kGenericStationeryIcon = 'sdoc',
	kGenericSuitcaseIcon = 'suit',
	kGenericURLIcon = 'gurl',
	kGenericWORMIcon = 'worm',
	kInternationalResourcesIcon = 'ifil',
	kKeyboardLayoutIcon = 'kfil',
	kSoundFileIcon = 'sfil',
	kSystemSuitcaseIcon = 'zsys',
	kTrashIcon = 'trsh',
	kTrueTypeFontIcon = 'tfil',
	kTrueTypeFlatFontIcon = 'sfnt',
	kTrueTypeMultiFlatFontIcon = 'ttcf',
	kUserIDiskIcon = 'udsk',
	kUnknownFSObjectIcon = 'unfs',
	kInternationResourcesIcon = kInternationalResourcesIcon
};
enum {
	kInternetLocationHTTPIcon = 'ilht',
	kInternetLocationFTPIcon = 'ilft',
	kInternetLocationAppleShareIcon = 'ilaf',
	kInternetLocationAppleTalkZoneIcon = 'ilat',
	kInternetLocationFileIcon = 'ilfi',
	kInternetLocationMailIcon = 'ilma',
	kInternetLocationNewsIcon = 'ilnw',
	kInternetLocationNSLNeighborhoodIcon = 'ilns',
	kInternetLocationGenericIcon = 'ilge'
};
enum {
	kGenericFolderIcon = 'fldr',
	kDropFolderIcon = 'dbox',
	kMountedFolderIcon = 'mntd',
	kOpenFolderIcon = 'ofld',
	kOwnedFolderIcon = 'ownd',
	kPrivateFolderIcon = 'prvf',
	kSharedFolderIcon = 'shfl'
};
enum {
	kSharingPrivsNotApplicableIcon = 'shna',
	kSharingPrivsReadOnlyIcon = 'shro',
	kSharingPrivsReadWriteIcon = 'shrw',
	kSharingPrivsUnknownIcon = 'shuk',
	kSharingPrivsWritableIcon = 'writ'
};
enum {
	kUserFolderIcon = 'ufld',
	kWorkgroupFolderIcon = 'wfld',
	kGuestUserIcon = 'gusr',
	kUserIcon = 'user',
	kOwnerIcon = 'susr',
	kGroupIcon = 'grup'
};
enum {
	kAppearanceFolderIcon = 'appr',
	kAppleExtrasFolderIcon = 0x616578C4,
	kAppleMenuFolderIcon = 'amnu',
	kApplicationsFolderIcon = 'apps',
	kApplicationSupportFolderIcon = 'asup',
	kAssistantsFolderIcon = 0x617374C4,
	kColorSyncFolderIcon = 'prof',
	kContextualMenuItemsFolderIcon = 'cmnu',
	kControlPanelDisabledFolderIcon = 'ctrD',
	kControlPanelFolderIcon = 'ctrl',
	kControlStripModulesFolderIcon = 0x736476C4,
	kDocumentsFolderIcon = 'docs',
	kExtensionsDisabledFolderIcon = 'extD',
	kExtensionsFolderIcon = 'extn',
	kFavoritesFolderIcon = 'favs',
	kFontsFolderIcon = 'font',
	kHelpFolderIcon = (long) 0xC4686C70,
	kInternetFolderIcon = 0x696E74C4,
	kInternetPlugInFolderIcon = (long) 0xC46E6574,
	kInternetSearchSitesFolderIcon = 'issf',
	kLocalesFolderIcon = (long) 0xC46C6F63,
	kMacOSReadMeFolderIcon = 0x6D6F72C4,
	kPublicFolderIcon = 'pubf',
	kPreferencesFolderIcon = 0x707266C4,
	kPrinterDescriptionFolderIcon = 'ppdf',
	kPrinterDriverFolderIcon = (long) 0xC4707264,
	kPrintMonitorFolderIcon = 'prnt',
	kRecentApplicationsFolderIcon = 'rapp',
	kRecentDocumentsFolderIcon = 'rdoc',
	kRecentServersFolderIcon = 'rsrv',
	kScriptingAdditionsFolderIcon = (long) 0xC4736372,
	kSharedLibrariesFolderIcon = (long) 0xC46C6962,
	kScriptsFolderIcon = 0x736372C4,
	kShutdownItemsDisabledFolderIcon = 'shdD',
	kShutdownItemsFolderIcon = 'shdf',
	kSpeakableItemsFolder = 'spki',
	kStartupItemsDisabledFolderIcon = 'strD',
	kStartupItemsFolderIcon = 'strt',
	kSystemExtensionDisabledFolderIcon = 'macD',
	kSystemFolderIcon = 'macs',
	kTextEncodingsFolderIcon = (long) 0xC4746578,
	kUsersFolderIcon = 0x757372C4,
	kUtilitiesFolderIcon = 0x757469C4,
	kVoicesFolderIcon = 'fvoc'
};
enum {
	kAppleScriptBadgeIcon = 'scrp',
	kLockedBadgeIcon = 'lbdg',
	kMountedBadgeIcon = 'mbdg',
	kSharedBadgeIcon = 'sbdg',
	kAliasBadgeIcon = 'abdg',
	kAlertCautionBadgeIcon = 'cbdg'
};
enum {
	kAlertNoteIcon = 'note',
	kAlertCautionIcon = 'caut',
	kAlertStopIcon = 'stop'
};
enum {
	kAppleTalkIcon = 'atlk',
	kAppleTalkZoneIcon = 'atzn',
	kAFPServerIcon = 'afps',
	kFTPServerIcon = 'ftps',
	kHTTPServerIcon = 'htps',
	kGenericNetworkIcon = 'gnet',
	kIPFileServerIcon = 'isrv'
};
enum {
	kToolbarCustomizeIcon = 'tcus',
	kToolbarDeleteIcon = 'tdel',
	kToolbarFavoritesIcon = 'tfav',
	kToolbarHomeIcon = 'thom'
};
enum {
	kAppleLogoIcon = 'capl',
	kAppleMenuIcon = 'sapl',
	kBackwardArrowIcon = 'baro',
	kFavoriteItemsIcon = 'favr',
	kForwardArrowIcon = 'faro',
	kGridIcon = 'grid',
	kHelpIcon = 'help',
	kKeepArrangedIcon = 'arng',
	kLockedIcon = 'lock',
	kNoFilesIcon = 'nfil',
	kNoFolderIcon = 'nfld',
	kNoWriteIcon = 'nwrt',
	kProtectedApplicationFolderIcon = 'papp',
	kProtectedSystemFolderIcon = 'psys',
	kRecentItemsIcon = 'rcnt',
	kShortcutIcon = 'shrt',
	kSortAscendingIcon = 'asnd',
	kSortDescendingIcon = 'dsnd',
	kUnlockedIcon = 'ulck',
	kConnectToIcon = 'cnct',
	kGenericWindowIcon = 'gwin',
	kQuestionMarkIcon = 'ques',
	kDeleteAliasIcon = 'dali',
	kEjectMediaIcon = 'ejec',
	kBurningIcon = 'burn',
	kRightContainerArrowIcon = 'rcar'
};

enum {
	kIconServicesNormalUsageFlag = 0x00000000,
	kIconServicesNoBadgeFlag = 0x00000001,
	kIconServicesUpdateIfNeededFlag = 0x00000002
};
enum {
	kIconServicesCatalogInfoMask = (kFSCatInfoNodeID | kFSCatInfoParentDirID | kFSCatInfoVolume | kFSCatInfoNodeFlags | kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo | kFSCatInfoUserAccess | kFSCatInfoPermissions | kFSCatInfoContentMod)
};

extern OSErr GetIconRefOwners(IconRef theIconRef, UInt16 *owners);
extern OSErr AcquireIconRef(IconRef theIconRef);
extern OSErr ReleaseIconRef(IconRef theIconRef);
extern OSErr GetIconRef(SInt16 vRefNum, OSType creator, OSType iconType, IconRef *theIconRef);
extern OSErr GetIconRefFromFolder(SInt16 vRefNum, SInt32 parentFolderID, SInt32 folderID, SInt8 attributes, SInt8 accessPrivileges, IconRef *theIconRef);
extern OSStatus GetIconRefFromFileInfo(const FSRef *inRef, UniCharCount inFileNameLength, const UniChar *inFileName, FSCatalogInfoBitmap inWhichInfo, const FSCatalogInfo *inCatalogInfo, IconServicesUsageFlags inUsageFlags, IconRef *outIconRef, SInt16 *outLabel) API_DEPRECATED("", macos(10.1, 10.13));
extern OSErr GetIconRefFromTypeInfo(OSType inCreator, OSType inType, CFStringRef inExtension, CFStringRef inMIMEType, IconServicesUsageFlags inUsageFlags, IconRef *outIconRef);
extern OSStatus GetIconRefFromIconFamilyPtr(const IconFamilyResource *inIconFamilyPtr, Size inSize, IconRef *outIconRef);
extern OSErr RegisterIconRefFromIconFamily(OSType creator, OSType iconType, IconFamilyHandle iconFamily, IconRef *theIconRef);
extern OSStatus RegisterIconRefFromFSRef(OSType creator, OSType iconType, const FSRef *iconFile, IconRef *theIconRef);
extern OSErr UnregisterIconRef(OSType creator, OSType iconType);
extern OSErr UpdateIconRef(IconRef theIconRef);
extern OSErr OverrideIconRef(IconRef oldIconRef, IconRef newIconRef);
extern OSErr RemoveIconRefOverride(IconRef theIconRef);
extern OSErr CompositeIconRef(IconRef backgroundIconRef, IconRef foregroundIconRef, IconRef *compositeIconRef);
extern OSErr IsIconRefComposite(IconRef compositeIconRef, IconRef *backgroundIconRef, IconRef *foregroundIconRef);
extern Boolean IsValidIconRef(IconRef theIconRef);
extern Boolean IsDataAvailableInIconRef(OSType inIconKind, IconRef inIconRef);
extern OSErr SetCustomIconsEnabled(SInt16 vRefNum, Boolean enableCustomIcons);
extern OSErr GetCustomIconsEnabled(SInt16 vRefNum, Boolean *customIconsEnabled);
extern OSStatus ReadIconFromFSRef(const FSRef *ref, IconFamilyHandle *iconFamily);

#ifndef __LP64__
// These take FSSpec records and exist on 32-bit only
extern OSErr GetIconRefFromFile(const FSSpec *theFile, IconRef *theIconRef, SInt16 *theLabel);
extern OSErr RegisterIconRefFromResource(OSType creator, OSType iconType, const FSSpec *resourceFile, SInt16 resourceID, IconRef *theIconRef);
extern OSErr RegisterIconRefFromIconFile(OSType creator, OSType iconType, const FSSpec *iconFile, IconRef *theIconRef);
extern OSErr OverrideIconRefFromResource(IconRef theIconRef, const FSSpec *resourceFile, SInt16 resourceID);
extern OSErr FlushIconRefs(OSType creator, OSType iconType);
extern OSErr FlushIconRefsByVolume(SInt16 vRefNum);
extern OSErr ReadIconFile(const FSSpec *iconFile, IconFamilyHandle *iconFamily);
extern OSErr WriteIconFile(IconFamilyHandle iconFamily, const FSSpec *iconFile);
#endif

#ifdef __cplusplus
}
#endif

#endif
