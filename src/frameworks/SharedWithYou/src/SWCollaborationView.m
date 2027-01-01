/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWCollaborationView.h>

API_AVAILABLE(macos(13.0))
__attribute__((visibility("hidden")))
@interface _SWPopoverButton : NSButton
@end

@interface SWCollaborationView () <NSPopoverDelegate>
@end

@implementation SWCollaborationView {
	NSItemProvider *_itemProvider;
	NSButton *_button;
	NSView *_contentView;
	BOOL _showsManageButton;
	NSPopover *_popover;
	NSStackView *_popoverView;
	NSEvent *_closingEvent;
	BOOL _ignoresPress;
	NSMutableArray<void (^)(void)> *_dismissHandlers;
}

- (instancetype)initWithItemProvider: (NSItemProvider *)itemProvider
{
	if ((self = [self initWithFrame: NSZeroRect]))
		_itemProvider = itemProvider;
	return self;
}

- (instancetype)initWithFrame: (NSRect)frame
{
	if ((self = [super initWithFrame: frame])) {
		_showsManageButton = YES;
		_dismissHandlers = [NSMutableArray new];
		_button = [_SWPopoverButton buttonWithTitle: @"" target: self action: @selector(_togglePopover:)];
		_button.bezelStyle = NSBezelStyleTexturedRounded;
		_button.image = [NSImage imageWithSystemSymbolName: @"person.crop.circle" accessibilityDescription: nil];
		_button.imagePosition = NSImageLeft;
		_button.frame = self.bounds;
		_button.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
		[self addSubview: _button];
	}
	return self;
}

- (void)setActiveParticipantCount: (NSUInteger)count
{
	_activeParticipantCount = count;
	_button.title = count > 0 ? [NSString stringWithFormat: @"%lu", (unsigned long)count] : @"";
}

- (NSSize)fittingSize
{
	return _button.fittingSize;
}

- (void)setContentView: (NSView *)view
{
	_contentView = view;
	[self _updatePopover];
}

- (void)setShowManageButton: (BOOL)show
{
	_showsManageButton = show;
	[self _updatePopover];
}

- (void)setHeaderImage: (NSImage *)image
{
	_headerImage = image;
	[self _updatePopover];
}

- (void)setHeaderTitle: (NSString *)title
{
	_headerTitle = [title copy];
	[self _updatePopover];
}

- (void)setHeaderSubtitle: (NSString *)subtitle
{
	_headerSubtitle = [subtitle copy];
	[self _updatePopover];
}

- (void)setManageButtonTitle: (NSString *)title
{
	_manageButtonTitle = [title copy];
	[self _updatePopover];
}

- (NSMenuItem *)menuFormRepresentation
{
	NSMenuItem *item = [[NSMenuItem alloc] initWithTitle: @"Sharing options" action: @selector(_togglePopover:) keyEquivalent: @""];
	item.target = self;
	return item;
}

- (NSSharingService *)_manageService
{
	NSSharingService *service = [NSSharingService sharingServiceNamed: NSSharingServiceNameCloudSharing];
	return _itemProvider && [service canPerformWithItems: @[_itemProvider]] ? service : nil;
}

- (void)_manage: (id)sender
{
	NSSharingService *service = [self _manageService];
	service.delegate = (id<NSSharingServiceDelegate>)(self.cloudSharingServiceDelegate ?: self.cloudSharingDelegate);
	[service performWithItems: @[_itemProvider]];
}

- (void)_updatePopover
{
	if (!_popover)
		return;
	/* The popover shows the view that it was opened with, so the contents of that view are replaced. The content view
	   stays in place, to keep the keyboard focus. */
	for (NSView *view in [_popoverView.arrangedSubviews copy]) {
		if (view != _contentView)
			[view removeFromSuperview];
	}

	NSStackView *text = [NSStackView stackViewWithViews: @[]];
	text.orientation = NSUserInterfaceLayoutOrientationVertical;
	text.alignment = NSLayoutAttributeLeading;
	if (_headerTitle)
		[text addArrangedSubview: [NSTextField labelWithString: _headerTitle]];
	if (_headerSubtitle)
		[text addArrangedSubview: [NSTextField labelWithString: _headerSubtitle]];
	[_popoverView insertArrangedSubview: [NSStackView stackViewWithViews: _headerImage ? @[[NSImageView imageViewWithImage: _headerImage], text] : @[text]] atIndex: 0];
	if (_contentView && ![_popoverView.arrangedSubviews containsObject: _contentView])
		[_popoverView addArrangedSubview: _contentView];
	if (_showsManageButton) {
		NSButton *manage = [NSButton buttonWithTitle: _manageButtonTitle ?: @"Change sharing" target: self action: @selector(_manage:)];
		manage.enabled = [self _manageService] != nil;
		[_popoverView addArrangedSubview: manage];
	}
	_popover.contentSize = _popoverView.fittingSize;
}

- (void)_togglePopover: (id)sender
{
	if (_ignoresPress)
		return;
	if (_popover) {
		[_popover performClose: sender];
		return;
	}
	id<SWCollaborationViewDelegate> delegate = self.delegate;
	if ([delegate respondsToSelector: @selector(collaborationViewShouldPresentPopover:)] && ![delegate collaborationViewShouldPresentPopover: self])
		return;
	if ([delegate respondsToSelector: @selector(collaborationViewWillPresentPopover:)])
		[delegate collaborationViewWillPresentPopover: self];

	/* An item in the overflow menu of a toolbar has no window of its own: open below the top of the key window. */
	NSView *anchor = self.window ? self : NSApp.keyWindow.contentView;
	NSRect rect = anchor == self ? self.bounds : NSMakeRect(NSMidX(anchor.bounds), NSMaxY(anchor.bounds) - 1, 1, 1);
	if (!anchor || _popover)
		return;

	_popoverView = [NSStackView stackViewWithViews: @[]];
	_popoverView.orientation = NSUserInterfaceLayoutOrientationVertical;
	_popoverView.alignment = NSLayoutAttributeLeading;
	_popoverView.edgeInsets = NSEdgeInsetsMake(12, 12, 12, 12);
	_popover = [NSPopover new];
	_popover.behavior = NSPopoverBehaviorTransient;
	_popover.delegate = self;
	_popover.contentViewController = [NSViewController new];
	_popover.contentViewController.view = _popoverView;
	[self _updatePopover];
	[_popover showRelativeToRect: rect ofView: anchor preferredEdge: NSMinYEdge];
}

- (void)dismissPopover: (void (^)(void))completion
{
	if (!_popover) {
		if (completion)
			completion();
		return;
	}
	if (completion)
		[_dismissHandlers addObject: [completion copy]];
	[_popover close];
}

- (void)popoverDidClose: (NSNotification *)notification
{
	NSArray<void (^)(void)> *handlers = [_dismissHandlers copy];
	id<SWCollaborationViewDelegate> delegate = self.delegate;
	NSPopover *popover = _popover;

	[_dismissHandlers removeAllObjects];
	_closingEvent = NSApp.currentEvent;
	popover.delegate = nil;
	_popover = nil;
	_popoverView = nil;
	/* A control in the popover may have closed it and still be handling its event. */
	dispatch_async(dispatch_get_main_queue(), ^{ [popover self]; });
	if ([delegate respondsToSelector: @selector(collaborationViewDidDismissPopover:)])
		[delegate collaborationViewDidDismissPopover: self];
	for (void (^handler)(void) in handlers)
		handler();
}

/* A press on the button closes the transient popover before the button gets it. It must not open the popover again. */
- (void)_press: (NSEvent *)event with: (void (^)(void))track
{
	_ignoresPress = _closingEvent == event;
	_closingEvent = nil;
	track();
	_ignoresPress = NO;
}

- (void)dealloc
{
	NSPopover *popover = _popover;

	if (popover) {
		popover.delegate = nil;
		[popover close];
		dispatch_async(dispatch_get_main_queue(), ^{ [popover self]; });
	}
}

@end

@implementation _SWPopoverButton

- (void)mouseDown: (NSEvent *)event
{
	[(SWCollaborationView *)self.superview _press: event with: ^{ [super mouseDown: event]; }];
}

@end
