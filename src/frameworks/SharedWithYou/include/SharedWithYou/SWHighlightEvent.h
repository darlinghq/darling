/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SWHIGHLIGHTEVENT_H
#define SWHIGHLIGHTEVENT_H

#import <SharedWithYou/SWHighlight.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(13.0))
@protocol SWHighlightEvent <NSObject, NSSecureCoding, NSCopying>
@property (nonatomic, readonly, copy) NSURL *highlightURL;
@end

typedef NS_ENUM(NSInteger, SWHighlightChangeEventTrigger) {
	SWHighlightChangeEventTriggerEdit = 1,
	SWHighlightChangeEventTriggerComment = 2,
} API_AVAILABLE(macos(13.0));

API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface SWHighlightChangeEvent : NSObject <SWHighlightEvent>

@property (nonatomic, readonly) SWHighlightChangeEventTrigger changeEventTrigger;

- (instancetype)initWithHighlight: (SWHighlight *)highlight trigger: (SWHighlightChangeEventTrigger)trigger;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END

#endif
