/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VisionKitCore/VisionKitCore.h>
#import "VKCForwarding.h"
#include <objc/runtime.h>

@implementation VKCImageAnalysisOverlayView

- (instancetype)initWithFrame:(NSRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_wantsAutomaticContentsRectCalculation = YES;
	return self;
}

- (void)dealloc
{
	objc_storeWeak(&_delegate, nil);
	[_analysis release];
	[super dealloc];
}

- (BOOL)isFlipped
{
	return YES;
}

- (VKCImageAnalysis *)analysis
{
	return _analysis;
}

- (void)setAnalysis:(VKCImageAnalysis *)analysis
{
	[analysis retain];
	[_analysis release];
	_analysis = analysis;
}

- (id)delegate
{
	return objc_loadWeak(&_delegate);
}

- (void)setDelegate:(id)delegate
{
	objc_storeWeak(&_delegate, delegate);
}

- (VKImageAnalysisInteractionTypes)activeInteractionTypes
{
	return _activeInteractionTypes;
}

- (void)setActiveInteractionTypes:(VKImageAnalysisInteractionTypes)types
{
	_activeInteractionTypes = types;
}

- (BOOL)actionInfoLiveTextButtonDisabled
{
	return _actionInfoLiveTextButtonDisabled;
}

- (void)setActionInfoLiveTextButtonDisabled:(BOOL)disabled
{
	_actionInfoLiveTextButtonDisabled = disabled;
}

- (BOOL)actionInfoQuickActionsDisabled
{
	return _actionInfoQuickActionsDisabled;
}

- (void)setActionInfoQuickActionsDisabled:(BOOL)disabled
{
	_actionInfoQuickActionsDisabled = disabled;
}

- (BOOL)wantsAutomaticContentsRectCalculation
{
	return _wantsAutomaticContentsRectCalculation;
}

- (void)setWantsAutomaticContentsRectCalculation:(BOOL)wants
{
	_wantsAutomaticContentsRectCalculation = wants;
}

// No analysis has found anything yet.
- (BOOL)interactableItemExistsAtPoint:(CGPoint)point
{
	return NO;
}

// The view with the buttons for what was found is never there.
- (void)setActionInfoViewHidden:(BOOL)hidden animated:(BOOL)animated
{
}

VKC_FWD_METHODS

@end
