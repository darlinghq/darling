/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef REVEALCORE_H
#define REVEALCORE_H

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString *const RVContextTypeSceneThumbnailKey;
FOUNDATION_EXPORT NSString *const RVReportAnIssueMetadataPreviewImage;
FOUNDATION_EXPORT double RevealCoreVersionNumber;
FOUNDATION_EXPORT const unsigned char RevealCoreVersionString[];

__attribute__((visibility("default")))
@interface RVDocumentContext : NSObject
@end
__attribute__((visibility("default")))
@interface RVItem : NSObject
@end
__attribute__((visibility("default")))
@interface RVQuery : NSObject
@end
__attribute__((visibility("default")))
@interface RVSelection : NSObject
@end

#endif
