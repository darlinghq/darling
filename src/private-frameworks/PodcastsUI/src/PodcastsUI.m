// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "PodcastsUIShims.h"
#import <darling-stub-class.h>
#include <math.h>

// Stubs: every message that the superclass does not answer gives nil, NO or 0 and is logged.
#define PUI_STUB_CLASS(name) @implementation name DARLING_STUB_FORWARDING_METHODS @end
PUI_STUB_CLASS(IMAVPlayer)
PUI_STUB_CLASS(IMExpandingLabel)
PUI_STUB_CLASS(IMImageStore)
PUI_STUB_CLASS(IMMediaRemoteController)
PUI_STUB_CLASS(IMPlayerItem)
PUI_STUB_CLASS(IMPlayerManifest)
PUI_STUB_CLASS(MTAlertController)
PUI_STUB_CLASS(MTImageDownloader)
PUI_STUB_CLASS(MTImageStore)
PUI_STUB_CLASS(MTNowPlayingIndicatorView)
PUI_STUB_CLASS(MTUIFocusedTouchGestureRecognizer)
PUI_STUB_CLASS(MTURLSessionManager)
PUI_STUB_CLASS(PUIApplicationStateMonitor)
PUI_STUB_CLASS(PUIAssetDownloaders)
PUI_STUB_CLASS(PUIFeedManagerArtworkBridge)
PUI_STUB_CLASS(PUIModalSheet)
PUI_STUB_CLASS(PUIObjCArtworkProvider)
PUI_STUB_CLASS(PUIRestrictionsController)

// Our own values: each string is its symbol's name.
#define PUI_DEFINE_STRING(name) NSString *const name = @#name;
PUI_STRINGS(PUI_DEFINE_STRING)

// Our own values.
const CGFloat kMTCollectionViewInterItemSpacing = 10;
const CGFloat kMTCollectionViewInterLineSpacing = 10;
const CGFloat kMTCollectionViewVerticalSectionInset = 20;

BOOL isMac(void) { return YES; }
BOOL isPad(void) { return NO; }
BOOL isTV(void) { return NO; }
BOOL isTouch(void) { return NO; }

// A scale that is not a positive number counts as 1: a caller may not pass one at all.
static CGFloat roundToScale(CGFloat value, CGFloat scale)
{
	if (!(scale > 0 && isfinite(scale)))
		scale = 1;
	return round(value * scale) / scale;
}

CGRect CGRectCenterRectInRect(CGRect rect, CGRect bounds)
{
	rect.origin.x = CGRectGetMidX(bounds) - CGRectGetWidth(rect) / 2;
	rect.origin.y = CGRectGetMidY(bounds) - CGRectGetHeight(rect) / 2;
	return rect;
}

CGRect IMRectCenteredXInRectScale(CGRect rect, CGRect bounds, CGFloat scale)
{
	rect.origin.x = roundToScale(CGRectGetMidX(bounds) - CGRectGetWidth(rect) / 2, scale);
	return rect;
}

CGRect IMRectCenteredYInRectScale(CGRect rect, CGRect bounds, CGFloat scale)
{
	rect.origin.y = roundToScale(CGRectGetMidY(bounds) - CGRectGetHeight(rect) / 2, scale);
	return rect;
}

CGFloat IMRoundToPixel(CGFloat value)
{
	return roundToScale(value, UIScreen.mainScreen.scale);
}
