/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppKit/AppKit.h>

/* A toolbar item that shows a collaboration view. The macOS SDK does not declare the class, but programs refer
   to it. The methods are those of the public SWCollaborationToolbarItem and SWCollaborationView that the class answers on macOS 26.7.3. */
API_AVAILABLE(macos(13.0))
__attribute__((visibility("default")))
@interface _SWCollaborationToolbarItem : NSToolbarItem

@property (nonatomic, strong) NSItemProvider *itemProvider;
@property (nonatomic) NSUInteger activeParticipantCount;

- (instancetype)initWithItemProvider: (NSItemProvider *)itemProvider;
- (void)setDetailViewListContent: (NSView *)content;
- (void)setShowManageButton: (BOOL)showManageButton;
- (void)dismissPopoverAnimated: (BOOL)animated completion: (void (^)(void))completion;

@end
