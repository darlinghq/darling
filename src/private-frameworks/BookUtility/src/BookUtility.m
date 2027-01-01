// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <darling-stub-class.h>
#include <math.h>
#include <stdlib.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so there are no accounts, restrictions or archives.
DARLING_STUB_CLASS(BUAccountsProvider)
DARLING_STUB_CLASS(BUAppGroup)
DARLING_STUB_CLASS(BUBag)
DARLING_STUB_CLASS(BUCoalescingCallBlock)
DARLING_STUB_CLASS(BUNetworkMonitor)
DARLING_STUB_CLASS(BURestrictionsProvider)
DARLING_STUB_CLASS(BUZipArchive)
DARLING_STUB_SUBCLASS(BUZipFileArchive, BUZipArchive)

EXPORT NSString *const BUBooksGroupContainerIdentifier = @"group.com.apple.iBooks";

EXPORT BOOL BUIsRunningTests(void)
{
	return NO;
}

// Nothing records an acknowledgement here, so it is still needed.
EXPORT BOOL BUIsGDPRAcknowledgementNeededForBooks(void)
{
	return YES;
}

EXPORT NSArray *BUOnboardingAllBundleIDs(void)
{
	return [NSArray arrayWithObject:@"com.apple.onboarding.ibooks"];
}

EXPORT id BUDynamicCast(Class class, id object)
{
	return [object isKindOfClass:class] ? object : nil;
}

EXPORT id BUProtocolCast(Protocol *protocol, id object)
{
	return [object conformsToProtocol:protocol] ? object : nil;
}

// The object if it has this class and conforms to all of the protocols.
// GUESS: the protocols are variable arguments. On x86_64 fixed ones would look the same.
EXPORT id BUClassAndProtocolCast(id object, Class class, NSUInteger count, ...)
{
	BOOL right = [object isKindOfClass:class];
	va_list protocols;
	va_start(protocols, count);
	for (NSUInteger i = 0; right && i < count; i++) right = [object conformsToProtocol:va_arg(protocols, Protocol *)];
	va_end(protocols);
	return right ? object : nil;
}

// The number at the start of a string, or the integer part of a number. 0 for anything else.
EXPORT long long BUStoreIdFromObject(id object)
{
	if ([object isKindOfClass:[NSString class]]) return strtoull([object UTF8String], NULL, 10);
	return [object isKindOfClass:[NSNumber class]] ? [object longLongValue] : 0;
}

EXPORT NSString *BUStoreIdStringFromObject(id object)
{
	if ([object isKindOfClass:[NSString class]]) return object;
	return [object isKindOfClass:[NSNumber class]] ? [object stringValue] : nil;
}

EXPORT CGPoint CGPointAdd(CGPoint a, CGPoint b)
{
	return CGPointMake(a.x + b.x, a.y + b.y);
}

EXPORT CGPoint CGPointSubtract(CGPoint a, CGPoint b)
{
	return CGPointMake(a.x - b.x, a.y - b.y);
}

EXPORT CGPoint CGPointMultiply(CGPoint point, CGFloat factor)
{
	return CGPointMake(point.x * factor, point.y * factor);
}

// To whole pixels. A scale of 0 counts as 1.
static CGFloat roundForScale(CGFloat value, CGFloat scale)
{
	if (scale == 0) scale = 1;
	return round(value * scale) / scale;
}

EXPORT CGPoint CGPointRoundForScale(CGPoint point, CGFloat scale)
{
	return CGPointMake(roundForScale(point.x, scale), roundForScale(point.y, scale));
}

// The origin and the size are rounded each on its own.
EXPORT CGRect CGRectRoundedForScale(CGRect rect, CGFloat scale)
{
	return CGRectMake(roundForScale(rect.origin.x, scale), roundForScale(rect.origin.y, scale), roundForScale(rect.size.width, scale), roundForScale(rect.size.height, scale));
}

EXPORT CGSize CGSizeCeilForScale(CGSize size, CGFloat scale)
{
	if (scale == 0) scale = 1;
	return CGSizeMake(ceil(size.width * scale) / scale, ceil(size.height * scale) / scale);
}

EXPORT CGSize CGSizeScale(CGSize size, CGFloat factor)
{
	return CGSizeMake(size.width * factor, size.height * factor);
}

// QUIRK: 0 if both sides are 0. If one side is 0, the scale that fits is that of the other side. The scale that fills is
// then infinite, or also that of the other side if the target's side is 0 too (fmin and fmax skip a NaN).
EXPORT CGFloat CGSizeScaleThatFitsInCGSize(CGSize size, CGSize target)
{
	if (size.width == 0 && size.height == 0) return 0;
	return fmin(target.width / size.width, target.height / size.height);
}

EXPORT CGFloat CGSizeScaleThatFillsInCGSize(CGSize size, CGSize target)
{
	if (size.width == 0 && size.height == 0) return 0;
	return fmax(target.width / size.width, target.height / size.height);
}

EXPORT CGSize CGSizeScaledToFillInSize(CGSize size, CGSize target)
{
	return CGSizeScale(size, CGSizeScaleThatFillsInCGSize(size, target));
}

EXPORT CGRect CGRectMakeWithOriginSize(CGPoint origin, CGSize size)
{
	return (CGRect){ origin, size };
}

EXPORT CGRect CGRectMakeWithSize(CGSize size)
{
	return (CGRect){ CGPointZero, size };
}

EXPORT CGRect CGRectMakeWithCenterAndSize(CGPoint center, CGSize size)
{
	return CGRectMake(center.x - size.width / 2, center.y - size.height / 2, size.width, size.height);
}

EXPORT CGPoint CGRectGetCenterNoRounding(CGRect rect)
{
	return CGPointMake(rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2);
}

// QUIRK: rounded up, not to the nearest number.
EXPORT CGPoint CGRectGetCenter(CGRect rect)
{
	CGPoint center = CGRectGetCenterNoRounding(rect);
	return CGPointMake(ceil(center.x), ceil(center.y));
}

// QUIRK: a negative side keeps its sign, but the origin is that of the positive size.
static CGRect centered(CGSize size, CGRect target)
{
	CGPoint center = CGRectGetCenterNoRounding(target);
	return CGRectMake(center.x - fabs(size.width) / 2, center.y - fabs(size.height) / 2, size.width, size.height);
}

EXPORT CGRect CGRectCenterRectInRect(CGRect rect, CGRect target)
{
	return centered(rect.size, target);
}

// As large as possible with the same proportions
static CGSize fittedSize(CGSize size, CGSize target)
{
	return CGSizeScale(size, CGSizeScaleThatFitsInCGSize(size, target));
}

EXPORT CGRect CGRectFitRectInRectAbsoluteNoRounding(CGRect rect, CGRect target)
{
	return centered(fittedSize(rect.size, target.size), target);
}

// QUIRK: for the two functions below the origin of the target does not count, the result is relative to it. The
// offset is never below 0, and only then are negative sides made positive.
static CGRect fitInSize(CGSize size, CGSize target)
{
	size = fittedSize(size, target);
	CGFloat x = fmax(0, (target.width - size.width) / 2), y = fmax(0, (target.height - size.height) / 2);
	return CGRectMake(x + fmin(0, size.width), y + fmin(0, size.height), fabs(size.width), fabs(size.height));
}

// Rounded outwards. Not with CGRectIntegral, which may leave an empty rect as it is.
EXPORT CGRect CGRectFitRectInRect(CGRect rect, CGRect target)
{
	CGRect fit = fitInSize(rect.size, target.size);
	CGFloat x = floor(fit.origin.x), y = floor(fit.origin.y);
	return CGRectMake(x, y, ceil(fit.origin.x + fit.size.width) - x, ceil(fit.origin.y + fit.size.height) - y);
}

// The origin and the size rounded down
EXPORT CGRect CGRectFitRectInRectClip(CGRect rect, CGRect target)
{
	CGRect fit = fitInSize(rect.size, target.size);
	return CGRectMake(floor(fit.origin.x), floor(fit.origin.y), floor(fit.size.width), floor(fit.size.height));
}
