/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SWCOLLABORATIONVIEW_H
#define SWCOLLABORATIONVIEW_H

#import <AppKit/AppKit.h>

@protocol NSCloudSharingServiceDelegate;
@class SWCollaborationView;

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(13.0))
@protocol SWCollaborationViewDelegate <NSObject>
@optional
- (BOOL)collaborationViewShouldPresentPopover: (SWCollaborationView *)collaborationView;
- (void)collaborationViewWillPresentPopover: (SWCollaborationView *)collaborationView;
- (void)collaborationViewDidDismissPopover: (SWCollaborationView *)collaborationView;
@end

API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface SWCollaborationView : NSView

@property (nonatomic, weak, nullable) id<NSCloudSharingServiceDelegate> cloudSharingDelegate;
@property (nonatomic, weak, nullable) id<NSCloudSharingServiceDelegate> cloudSharingServiceDelegate;
@property (nonatomic, weak, nullable) id<SWCollaborationViewDelegate> delegate;
@property (nonatomic) NSUInteger activeParticipantCount;
@property (nonatomic, strong) NSImage *headerImage;
@property (nonatomic, copy) NSString *headerTitle;
@property (nonatomic, copy) NSString *headerSubtitle;
@property (nonatomic, copy) NSString *manageButtonTitle;
@property (nonatomic, readonly) NSMenuItem *menuFormRepresentation API_AVAILABLE(macos(13.1));

- (instancetype)initWithItemProvider: (NSItemProvider *)itemProvider;
- (void)setContentView: (NSView *)detailViewListContentView;
- (void)dismissPopover: (void (^_Nullable)(void))completion;
- (void)setShowManageButton: (BOOL)showManageButton;

@end

NS_ASSUME_NONNULL_END

#endif
