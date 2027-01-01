// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "PodcastsUIShims.h"
#include <math.h>

@implementation IMAVPlayer @end
@implementation IMExpandingLabel @end
@implementation IMImageStore @end
@implementation IMMediaRemoteController @end
@implementation IMPlayerItem @end
@implementation IMPlayerManifest @end
@implementation MTAlertController @end
@implementation MTImageDownloader @end
@implementation MTImageStore @end
@implementation MTNowPlayingIndicatorView @end
@implementation MTUIFocusedTouchGestureRecognizer @end
@implementation MTURLSessionManager @end
@implementation PUIApplicationStateMonitor @end
@implementation PUIAssetDownloaders @end
@implementation PUIFeedManagerArtworkBridge @end
@implementation PUIModalSheet @end
@implementation PUIObjCArtworkProvider @end
@implementation PUIRestrictionsController @end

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
