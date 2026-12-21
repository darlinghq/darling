/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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


#include <IconServices/IconServices.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;
__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}


// Headless Mac probe P37 observed _kISAttachedResourceInfo is not a constant NSString *.
void* const _kISAttachedResourceInfo = (void*)0;
NSString * const _kISFolderCustomIconFileName = @"Icon\r";
NSString * const _kISIconsInvalidatedDarwinNotification = @"com.apple.iconservices.iconsinvalidated-darwin";
NSString * const _kISIconsInvalidatedNotification = @"com.apple.iconservices.iconsinvalidated";
NSString * const _kISImageRequestTimeoutForeverKey = @"ImageRequestTimeoutForeverKey";
NSString * const kISBackgroundResourceKey = @"kISBackgroundResourceKey";
NSString * const kISBadgeResourceKey = @"kISBadgeResourceKey";
NSString * const kISIcnsDarkVariantName = @"dark";
NSString * const kISIcnsErrorDomain = @"com.apple.iconservices.icns-error";
NSString * const kISIcnsPrimaryVariantName = @"icon";
NSString * const kISIcnsSelectedVariantName = @"selected";
NSString * const kISIcnsTemplateVariantName = @"template";
NSString * const kISIconDecorationAliasType = @"com.apple.icon-decoration.system.alias";
NSString * const kISIconDecorationBadgeType = @"com.apple.icon-decoration.badge";
NSString * const kISIconDecorationCautionAlertType = @"com.apple.icon-decoration.system.caution-alert";
NSString * const kISIconDecorationDropFolderBadgeType = @"com.apple.icon-decoration.badge.drop-folder";
NSString * const kISIconDecorationEmbossType = @"com.apple.icon-decoration.emboss";
NSString * const kISIconDecorationFolderType = @"com.apple.icon-decoration.folderbadge";
NSString * const kISIconDecorationLockedBadgeType = @"com.apple.icon-decoration.badge.locked";
NSString * const kISIconDecorationNewFolderType = @"com.apple.icon-decoration.system.new-folder";
NSString * const kISIconDecorationPositionType = @"com.apple.icon-decoration-position";
NSString * const kISIconDecorationPositionTypeCenter = @"com.apple.icon-decoration-position.center";
NSString * const kISIconDecorationPositionTypeLeadingBottom = @"com.apple.icon-decoration-position.leading-bottom";
NSString * const kISIconDecorationPositionTypeTrailingBottom = @"com.apple.icon-decoration-position.trailing-bottom";
NSString * const kISIconDecorationPrivateFolderBadgeType = @"com.apple.icon-decoration.badge.private-folder";
NSString * const kISIconDecorationReadOnlyFolderBadgeType = @"com.apple.icon-decoration.badge.read-only-folder";
NSString * const kISIconDecorationSystemType = @"com.apple.icon-decoration.system";
NSString * const kISIconDecorationType = @"com.apple.icon-decoration";
NSString * const kISIconDecorationUnsupportedBadgeType = @"com.apple.icon-decoration.system.unsupported";
NSString * const kISImageDescriptorActivity = @"com.apple.IconServices.ImageDescriptor.Activity";
NSString * const kISImageDescriptorBadgedDocumentScalableSize = @"com.apple.IconServices.ImageDescriptor.BadgedDocumentScalableSize";
NSString * const kISImageDescriptorBadgedDocumentSize = @"com.apple.IconServices.ImageDescriptor.BadgedDocumentSize";
NSString * const kISImageDescriptorCarLauncher = @"com.apple.IconServices.ImageDescriptor.CarLauncher";
NSString * const kISImageDescriptorCarNotification = @"com.apple.IconServices.ImageDescriptor.CarNotification";
NSString * const kISImageDescriptorCustomDocumentCompact = @"com.apple.IconServices.ImageDescriptor.CustomDocumentCompact";
NSString * const kISImageDescriptorCustomDocumentRegular = @"com.apple.IconServices.ImageDescriptor.CustomDocumentRegular";
NSString * const kISImageDescriptorCustomDocumentScalableSize = @"com.apple.IconServices.ImageDescriptor.CustomDocumentScalableSize";
NSString * const kISImageDescriptorCustomDocumentSize = @"com.apple.IconServices.ImageDescriptor.CustomDocumentSize";
NSString * const kISImageDescriptorCustomDocumentTable = @"com.apple.IconServices.ImageDescriptor.CustomDocumentTable";
NSString * const kISImageDescriptorHomeScreen = @"com.apple.IconServices.ImageDescriptor.HomeScreen";
NSString * const kISImageDescriptorLargeHomeScreen = @"com.apple.IconServices.ImageDescriptor.LargeHomeScreen";
NSString * const kISImageDescriptorMessagesExtensionBadge = @"com.apple.IconServices.ImageDescriptor.MessagesExtensionBadge";
NSString * const kISImageDescriptorMessagesExtensionLauncher = @"com.apple.IconServices.ImageDescriptor.MessagesExtensionLauncher";
NSString * const kISImageDescriptorMessagesExtensionStatus = @"com.apple.IconServices.ImageDescriptor.MessagesExtensionStatus";
NSString * const kISImageDescriptorNotification = @"com.apple.IconServices.ImageDescriptor.Notification";
NSString * const kISImageDescriptorSpotlight = @"com.apple.IconServices.ImageDescriptor.Spotlight";
NSString * const kISImageDescriptorTableUIName = @"com.apple.IconServices.ImageDescriptor.TableUIName";
NSString * const kISPrimaryResourceKey = @"kISPrimaryResourceKey";
NSString * const kISTextResourceKey = @"kISTextResourceKey";
NSString * const kISTintColorResourceKey = @"kISTintColorResourceKey";
NSString * const kIconCompilerImageInfoIsSelectedVariantKey = @"com.apple.iconCompiler.kIconCompilerImageInfoIsSelectedVariantKey";
NSString * const kIconCompilerImageInfoNameKey = @"com.apple.iconCompiler.kIconCompilerImageInfoNameKey";
NSString * const kIconCompilerImageInfoScaleKey = @"com.apple.iconCompiler.kIconCompilerImageInfoScaleKey";
NSString * const kIconCompilerImageInfoSizeKey = @"com.apple.iconCompiler.kIconCompilerImageInfoSizeKey";

void *ISCreateCGImageFromBindingWithSizeScaleAndOptions(void) {
    if (verbose) puts("STUB: ISCreateCGImageFromBindingWithSizeScaleAndOptions called");
    return NULL;
}

void *ISIsResourceKey(void) {
    if (verbose) puts("STUB: ISIsResourceKey called");
    return NULL;
}

void *_ISCopyCacheContentsDescription(void) {
    if (verbose) puts("STUB: _ISCopyCacheContentsDescription called");
    return NULL;
}

void *_ISCopyCachePath(void) {
    if (verbose) puts("STUB: _ISCopyCachePath called");
    return NULL;
}

void *_ISCopyICNSDataFromBinding(void) {
    if (verbose) puts("STUB: _ISCopyICNSDataFromBinding called");
    return NULL;
}

void *_ISCreateCGImageForTypeAtScaleInternal(void) {
    if (verbose) puts("STUB: _ISCreateCGImageForTypeAtScaleInternal called");
    return NULL;
}

void *_ISCreateCGImageFromBindingWithSizeScaleAndOptions(void) {
    if (verbose) puts("STUB: _ISCreateCGImageFromBindingWithSizeScaleAndOptions called");
    return NULL;
}

void *_ISCreateCGImageFromBindingWithSizeScaleAndOptionsAsync(void) {
    if (verbose) puts("STUB: _ISCreateCGImageFromBindingWithSizeScaleAndOptionsAsync called");
    return NULL;
}

void *_ISDefaultLog(void) {
    if (verbose) puts("STUB: _ISDefaultLog called");
    return NULL;
}

void *_ISGDBIconsCGCacheList(void) {
    if (verbose) puts("STUB: _ISGDBIconsCGCacheList called");
    return NULL;
}

void *_ISGenerateCacheImagesFromBindingWithSizeRangeScaleAndOptions(void) {
    if (verbose) puts("STUB: _ISGenerateCacheImagesFromBindingWithSizeRangeScaleAndOptions called");
    return NULL;
}

void *_ISGetGlobalIconImagesCacheMaxEntriesAndMaxDataSize(void) {
    if (verbose) puts("STUB: _ISGetGlobalIconImagesCacheMaxEntriesAndMaxDataSize called");
    return NULL;
}

void *_ISGetIcnsIndex(void) {
    if (verbose) puts("STUB: _ISGetIcnsIndex called");
    return NULL;
}

void *_ISGetIconFamilyData(void) {
    if (verbose) puts("STUB: _ISGetIconFamilyData called");
    return NULL;
}

void *_ISGetIconRefVariant(void) {
    if (verbose) puts("STUB: _ISGetIconRefVariant called");
    return NULL;
}

void *_ISIcnsIndexGetInfo(void) {
    if (verbose) puts("STUB: _ISIcnsIndexGetInfo called");
    return NULL;
}

void *_ISIcnsIndexNext(void) {
    if (verbose) puts("STUB: _ISIcnsIndexNext called");
    return NULL;
}

void *_ISIcnsIndexPrev(void) {
    if (verbose) puts("STUB: _ISIcnsIndexPrev called");
    return NULL;
}

void *_ISIconDataForResourceProxy(void) {
    if (verbose) puts("STUB: _ISIconDataForResourceProxy called");
    return NULL;
}

void *_ISIconRefContainsCGPoint(void) {
    if (verbose) puts("STUB: _ISIconRefContainsCGPoint called");
    return NULL;
}

void *_ISIconRefIntersectsCGRect(void) {
    if (verbose) puts("STUB: _ISIconRefIntersectsCGRect called");
    return NULL;
}

void *_ISIconRefToHIShape(void) {
    if (verbose) puts("STUB: _ISIconRefToHIShape called");
    return NULL;
}

void *_ISIconRefToIconFamily(void) {
    if (verbose) puts("STUB: _ISIconRefToIconFamily called");
    return NULL;
}

void *_ISIconServicesGetCGImageRefFromIconRef(void) {
    if (verbose) puts("STUB: _ISIconServicesGetCGImageRefFromIconRef called");
    return NULL;
}

void *_ISIconServicesGetCGImageRefFromURL(void) {
    if (verbose) puts("STUB: _ISIconServicesGetCGImageRefFromURL called");
    return NULL;
}

void *_ISIndexIsValid(void) {
    if (verbose) puts("STUB: _ISIndexIsValid called");
    return NULL;
}

void *_ISInvalidateCacheEntriesForBundleIdentifier(void) {
    if (verbose) puts("STUB: _ISInvalidateCacheEntriesForBundleIdentifier called");
    return NULL;
}

void *_ISIsIconRefMaskEmpty(void) {
    if (verbose) puts("STUB: _ISIsIconRefMaskEmpty called");
    return NULL;
}

void *_ISPlotIconRefInContext(void) {
    if (verbose) puts("STUB: _ISPlotIconRefInContext called");
    return NULL;
}

void *_ISPlotInContext(void) {
    if (verbose) puts("STUB: _ISPlotInContext called");
    return NULL;
}

void *_ISPrepareISIconSignpostLog(void) {
    if (verbose) puts("STUB: _ISPrepareISIconSignpostLog called");
    return NULL;
}

void *_ISPrimaryIconDataForApplicationProxy(void) {
    if (verbose) puts("STUB: _ISPrimaryIconDataForApplicationProxy called");
    return NULL;
}

void *_ISProcessIsRoot(void) {
    if (verbose) puts("STUB: _ISProcessIsRoot called");
    return NULL;
}

void *_ISSetGlobalIconImagesCacheMaxEntriesAndMaxDataSize(void) {
    if (verbose) puts("STUB: _ISSetGlobalIconImagesCacheMaxEntriesAndMaxDataSize called");
    return NULL;
}

void *_ISSetIconFamilyData(void) {
    if (verbose) puts("STUB: _ISSetIconFamilyData called");
    return NULL;
}

void *_ISTraceLog(void) {
    if (verbose) puts("STUB: _ISTraceLog called");
    return NULL;
}

void *_ISURLCacheLog(void) {
    if (verbose) puts("STUB: _ISURLCacheLog called");
    return NULL;
}

void *getFocusRingTint(void) {
    if (verbose) puts("STUB: getFocusRingTint called");
    return NULL;
}

