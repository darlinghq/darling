// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#pragma once

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString *const OSATransformOptionSymbolicate;
FOUNDATION_EXPORT NSString *const OSATransformResultError;
FOUNDATION_EXPORT NSString *const OSATransformResultReport;
FOUNDATION_EXPORT NSString *const kOSALogMetadataAppName;

@interface OSALog : NSObject
@end

@interface OSALegacyXform : NSObject
+ (NSDictionary *)transformURL:(NSURL *)url options:(NSDictionary *)options;
@end
