// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework IconServices
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#import <Foundation/Foundation.h>
#import <IconServices/IconServices.h>
#include <stdio.h>

typedef struct {
    const char *name;
    NSString * const *sym;
    NSString *expected;
} ISConstSpec;

int main(void) {
    @autoreleasepool {
    int failures = 0;

    const ISConstSpec specs[] = {
        { "_kISFolderCustomIconFileName", &_kISFolderCustomIconFileName, @"Icon\r" },
        { "_kISIconsInvalidatedDarwinNotification", &_kISIconsInvalidatedDarwinNotification, @"com.apple.iconservices.iconsinvalidated-darwin" },
        { "_kISIconsInvalidatedNotification", &_kISIconsInvalidatedNotification, @"com.apple.iconservices.iconsinvalidated" },
        { "_kISImageRequestTimeoutForeverKey", &_kISImageRequestTimeoutForeverKey, @"ImageRequestTimeoutForeverKey" },
        { "kISBackgroundResourceKey", &kISBackgroundResourceKey, @"kISBackgroundResourceKey" },
        { "kISBadgeResourceKey", &kISBadgeResourceKey, @"kISBadgeResourceKey" },
        { "kISIcnsDarkVariantName", &kISIcnsDarkVariantName, @"dark" },
        { "kISIcnsErrorDomain", &kISIcnsErrorDomain, @"com.apple.iconservices.icns-error" },
        { "kISIcnsPrimaryVariantName", &kISIcnsPrimaryVariantName, @"icon" },
        { "kISIcnsSelectedVariantName", &kISIcnsSelectedVariantName, @"selected" },
        { "kISIcnsTemplateVariantName", &kISIcnsTemplateVariantName, @"template" },
        { "kISIconDecorationAliasType", &kISIconDecorationAliasType, @"com.apple.icon-decoration.system.alias" },
        { "kISIconDecorationBadgeType", &kISIconDecorationBadgeType, @"com.apple.icon-decoration.badge" },
        { "kISIconDecorationCautionAlertType", &kISIconDecorationCautionAlertType, @"com.apple.icon-decoration.system.caution-alert" },
        { "kISIconDecorationDropFolderBadgeType", &kISIconDecorationDropFolderBadgeType, @"com.apple.icon-decoration.badge.drop-folder" },
        { "kISIconDecorationEmbossType", &kISIconDecorationEmbossType, @"com.apple.icon-decoration.emboss" },
        { "kISIconDecorationFolderType", &kISIconDecorationFolderType, @"com.apple.icon-decoration.folderbadge" },
        { "kISIconDecorationLockedBadgeType", &kISIconDecorationLockedBadgeType, @"com.apple.icon-decoration.badge.locked" },
        { "kISIconDecorationNewFolderType", &kISIconDecorationNewFolderType, @"com.apple.icon-decoration.system.new-folder" },
        { "kISIconDecorationPositionType", &kISIconDecorationPositionType, @"com.apple.icon-decoration-position" },
        { "kISIconDecorationPositionTypeCenter", &kISIconDecorationPositionTypeCenter, @"com.apple.icon-decoration-position.center" },
        { "kISIconDecorationPositionTypeLeadingBottom", &kISIconDecorationPositionTypeLeadingBottom, @"com.apple.icon-decoration-position.leading-bottom" },
        { "kISIconDecorationPositionTypeTrailingBottom", &kISIconDecorationPositionTypeTrailingBottom, @"com.apple.icon-decoration-position.trailing-bottom" },
        { "kISIconDecorationPrivateFolderBadgeType", &kISIconDecorationPrivateFolderBadgeType, @"com.apple.icon-decoration.badge.private-folder" },
        { "kISIconDecorationReadOnlyFolderBadgeType", &kISIconDecorationReadOnlyFolderBadgeType, @"com.apple.icon-decoration.badge.read-only-folder" },
        { "kISIconDecorationSystemType", &kISIconDecorationSystemType, @"com.apple.icon-decoration.system" },
        { "kISIconDecorationType", &kISIconDecorationType, @"com.apple.icon-decoration" },
        { "kISIconDecorationUnsupportedBadgeType", &kISIconDecorationUnsupportedBadgeType, @"com.apple.icon-decoration.system.unsupported" },
        { "kISImageDescriptorActivity", &kISImageDescriptorActivity, @"com.apple.IconServices.ImageDescriptor.Activity" },
        { "kISImageDescriptorBadgedDocumentScalableSize", &kISImageDescriptorBadgedDocumentScalableSize, @"com.apple.IconServices.ImageDescriptor.BadgedDocumentScalableSize" },
        { "kISImageDescriptorBadgedDocumentSize", &kISImageDescriptorBadgedDocumentSize, @"com.apple.IconServices.ImageDescriptor.BadgedDocumentSize" },
        { "kISImageDescriptorCarLauncher", &kISImageDescriptorCarLauncher, @"com.apple.IconServices.ImageDescriptor.CarLauncher" },
        { "kISImageDescriptorCarNotification", &kISImageDescriptorCarNotification, @"com.apple.IconServices.ImageDescriptor.CarNotification" },
        { "kISImageDescriptorCustomDocumentCompact", &kISImageDescriptorCustomDocumentCompact, @"com.apple.IconServices.ImageDescriptor.CustomDocumentCompact" },
        { "kISImageDescriptorCustomDocumentRegular", &kISImageDescriptorCustomDocumentRegular, @"com.apple.IconServices.ImageDescriptor.CustomDocumentRegular" },
        { "kISImageDescriptorCustomDocumentScalableSize", &kISImageDescriptorCustomDocumentScalableSize, @"com.apple.IconServices.ImageDescriptor.CustomDocumentScalableSize" },
        { "kISImageDescriptorCustomDocumentSize", &kISImageDescriptorCustomDocumentSize, @"com.apple.IconServices.ImageDescriptor.CustomDocumentSize" },
        { "kISImageDescriptorCustomDocumentTable", &kISImageDescriptorCustomDocumentTable, @"com.apple.IconServices.ImageDescriptor.CustomDocumentTable" },
        { "kISImageDescriptorHomeScreen", &kISImageDescriptorHomeScreen, @"com.apple.IconServices.ImageDescriptor.HomeScreen" },
        { "kISImageDescriptorLargeHomeScreen", &kISImageDescriptorLargeHomeScreen, @"com.apple.IconServices.ImageDescriptor.LargeHomeScreen" },
        { "kISImageDescriptorMessagesExtensionBadge", &kISImageDescriptorMessagesExtensionBadge, @"com.apple.IconServices.ImageDescriptor.MessagesExtensionBadge" },
        { "kISImageDescriptorMessagesExtensionLauncher", &kISImageDescriptorMessagesExtensionLauncher, @"com.apple.IconServices.ImageDescriptor.MessagesExtensionLauncher" },
        { "kISImageDescriptorMessagesExtensionStatus", &kISImageDescriptorMessagesExtensionStatus, @"com.apple.IconServices.ImageDescriptor.MessagesExtensionStatus" },
        { "kISImageDescriptorNotification", &kISImageDescriptorNotification, @"com.apple.IconServices.ImageDescriptor.Notification" },
        { "kISImageDescriptorSpotlight", &kISImageDescriptorSpotlight, @"com.apple.IconServices.ImageDescriptor.Spotlight" },
        { "kISImageDescriptorTableUIName", &kISImageDescriptorTableUIName, @"com.apple.IconServices.ImageDescriptor.TableUIName" },
        { "kISPrimaryResourceKey", &kISPrimaryResourceKey, @"kISPrimaryResourceKey" },
        { "kISTextResourceKey", &kISTextResourceKey, @"kISTextResourceKey" },
        { "kISTintColorResourceKey", &kISTintColorResourceKey, @"kISTintColorResourceKey" },
        { "kIconCompilerImageInfoIsSelectedVariantKey", &kIconCompilerImageInfoIsSelectedVariantKey, @"com.apple.iconCompiler.kIconCompilerImageInfoIsSelectedVariantKey" },
        { "kIconCompilerImageInfoNameKey", &kIconCompilerImageInfoNameKey, @"com.apple.iconCompiler.kIconCompilerImageInfoNameKey" },
        { "kIconCompilerImageInfoScaleKey", &kIconCompilerImageInfoScaleKey, @"com.apple.iconCompiler.kIconCompilerImageInfoScaleKey" },
        { "kIconCompilerImageInfoSizeKey", &kIconCompilerImageInfoSizeKey, @"com.apple.iconCompiler.kIconCompilerImageInfoSizeKey" },
    };

    const size_t count = sizeof(specs) / sizeof(specs[0]);
    for (size_t i = 0; i < count; i++) {
        NSString *val = *specs[i].sym;
        if (val == nil) {
            fprintf(stderr, "FAIL %s: nil\n", specs[i].name);
            failures++;
            continue;
        }
        if (![val isKindOfClass:[NSString class]]) {
            fprintf(stderr, "FAIL %s: not an NSString (%p)\n", specs[i].name, (const void *)val);
            failures++;
            continue;
        }
        if (![val isEqualToString:specs[i].expected]) {
            fprintf(stderr, "FAIL %s: got [%s], expected [%s]\n",
                    specs[i].name, [val UTF8String], [specs[i].expected UTF8String]);
            failures++;
        }
    }

    if (_kISFolderCustomIconFileName == nil ||
        ![_kISFolderCustomIconFileName isKindOfClass:[NSString class]] ||
        [_kISFolderCustomIconFileName length] != 5 ||
        [_kISFolderCustomIconFileName characterAtIndex:4] != '\r') {
        fprintf(stderr, "FAIL _kISFolderCustomIconFileName: trailing CR check failed\n");
        failures++;
    }

    @try {
        NSDictionary *dict = [NSDictionary dictionaryWithObjectsAndKeys:
                              @"res", kISPrimaryResourceKey,
                              @"icns", kISIcnsPrimaryVariantName,
                              nil];
        if (![[dict objectForKey:kISPrimaryResourceKey] isEqualToString:@"res"] ||
            ![[dict objectForKey:kISIcnsPrimaryVariantName] isEqualToString:@"icns"]) {
            fprintf(stderr, "FAIL dictionary lookup mismatch\n");
            failures++;
        }
    } @catch (NSException *ex) {
        fprintf(stderr, "FAIL NSDictionary threw exception: %s\n", [[ex description] UTF8String]);
        failures++;
    }

    if (failures != 0) {
        fprintf(stderr, "FAILED %d checks\n", failures);
        return 1;
    }
    printf("ALL PASSED (%zu constants)\n", count);
    return 0;
    }
}
