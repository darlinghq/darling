/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SWHIGHLIGHTCENTER_H
#define SWHIGHLIGHTCENTER_H

#import <SharedWithYou/SWHighlight.h>
#import <SharedWithYou/SWHighlightEvent.h>

@class SWHighlightCenter;

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, SWHighlightCenterErrorCode) {
	SWHighlightCenterErrorCodeNoError = 0,
	SWHighlightCenterErrorCodeInternalError,
	SWHighlightCenterErrorCodeInvalidURL,
	SWHighlightCenterErrorCodeAccessDenied,
} API_AVAILABLE(macos(13.0));

@protocol SWHighlightCenterDelegate <NSObject>
- (void)highlightCenterHighlightsDidChange: (SWHighlightCenter *)highlightCenter API_AVAILABLE(macos(13.0));
@end

API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface SWHighlightCenter : NSObject

@property (nonatomic, weak, nullable) id<SWHighlightCenterDelegate> delegate;
@property (nonatomic, readonly, copy) NSArray<SWHighlight *> *highlights;
@property (class, nonatomic, readonly) NSString *highlightCollectionTitle;
@property (class, nonatomic, readonly, getter=isSystemCollaborationSupportAvailable) BOOL systemCollaborationSupportAvailable;

- (void)getHighlightForURL: (NSURL *)URL completionHandler: (void (^)(SWHighlight *_Nullable highlight, NSError *_Nullable error))completionHandler NS_SWIFT_NAME(getHighlightFor(_:completionHandler:)) NS_SWIFT_ASYNC_NAME(highlight(for:));
- (nullable SWCollaborationHighlight *)collaborationHighlightForIdentifier: (NSString *)collaborationIdentifier error: (NSError **)error;
- (void)getCollaborationHighlightForURL: (NSURL *)URL completionHandler: (void (^)(SWCollaborationHighlight *_Nullable collaborationHighlight, NSError *_Nullable error))completionHandler NS_SWIFT_NAME(getCollaborationHighlight(for:completionHandler:)) NS_SWIFT_ASYNC_NAME(collaborationHighlight(for:));
- (void)postNoticeForHighlightEvent: (id<SWHighlightEvent>)event;
- (void)clearNoticesForHighlight: (SWCollaborationHighlight *)highlight;

@end

NS_ASSUME_NONNULL_END

#endif
