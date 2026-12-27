/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import "_SWCollaborationToolbarItem.h"
#import "_SWCollaborationButtonView.h"

@implementation _SWCollaborationToolbarItem {
	_SWCollaborationButtonView *_collaborationView;
	NSView *_content;
	BOOL _hidesManageButton;
}

- (instancetype)initWithItemProvider: (NSItemProvider *)itemProvider
{
	if ((self = [super initWithItemIdentifier: @"com.apple.SharedWithYou.collaborate"])) {
		self.label = @"Collaborate";
		self.itemProvider = itemProvider;
	}
	return self;
}

- (void)setItemProvider: (NSItemProvider *)itemProvider
{
	_itemProvider = itemProvider;
	_collaborationView = [[_SWCollaborationButtonView alloc] initWithItemProvider: itemProvider];
	_collaborationView.activeParticipantCount = _activeParticipantCount;
	[_collaborationView setShowManageButton: !_hidesManageButton];
	if (_content)
		[_collaborationView setContentView: _content];
	self.view = _collaborationView;
	if (@available(macOS 13.1, *))
		self.menuFormRepresentation = _collaborationView.menuFormRepresentation;
}

- (void)setActiveParticipantCount: (NSUInteger)count
{
	_activeParticipantCount = count;
	_collaborationView.activeParticipantCount = count;
}

- (void)setDetailViewListContent: (NSView *)content
{
	_content = content;
	[_collaborationView setContentView: content];
}

- (void)setShowManageButton: (BOOL)show
{
	_hidesManageButton = !show;
	[_collaborationView setShowManageButton: show];
}

- (void)dismissPopoverAnimated: (BOOL)animated completion: (void (^)(void))completion
{
	if (_collaborationView)
		[_collaborationView dismissPopover: completion];
	else if (completion)
		completion();
}

@end
