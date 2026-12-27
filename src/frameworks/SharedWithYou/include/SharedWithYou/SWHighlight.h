/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SWHIGHLIGHT_H
#define SWHIGHLIGHT_H

#import <Foundation/Foundation.h>

@class UTType;

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface SWHighlight : NSObject <NSSecureCoding, NSCopying>

@property (nonatomic, readonly, copy) id<NSSecureCoding, NSCopying> identifier;
@property (nonatomic, readonly, copy) NSURL *URL;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface SWCollaborationHighlight : SWHighlight

@property (nonatomic, readonly, copy) NSString *collaborationIdentifier;
@property (nonatomic, readonly, copy, nullable) NSString *title;
@property (nonatomic, readonly, copy) NSDate *creationDate;
@property (nonatomic, readonly, copy) UTType *contentType;

@end

NS_ASSUME_NONNULL_END

#endif
