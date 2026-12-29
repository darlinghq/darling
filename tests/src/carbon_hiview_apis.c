/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <math.h>

int main(void)
{
	Rect bounds = { 0, 0, 80, 120 };
	HIViewRef parent = NULL, found = NULL;
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
	CHECK(CreateUserPaneControl(window, &bounds, kControlSupportsEmbedding, &parent) == noErr);
	CHECK(HIViewIsValid(parent) && HIViewIsCompositingEnabled(parent));
	CHECK(HIViewSetVisible(parent, true) == noErr && HIViewIsLatentlyVisible(parent));
	CHECK(HIViewGetEventTarget(parent) == GetControlEventTarget(parent));

	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 4, 4, 8, 16, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CHECK(context);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 4, 4));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CHECK(image);
	HIViewRef child = NULL;
	CHECK(HIImageViewCreate(image, &child) == noErr && child);
	CHECK(HIViewAddSubview(parent, child) == noErr && HIViewCountSubviews(parent) == 1);
	CHECK(HIViewSetVisible(child, true) == noErr);
	CHECK(HIViewPlaceInSuperviewAt(child, 8, 11) == noErr);

#if defined(DARLING)
	CHECK(HIViewGetIndexedSubview(parent, 0, &found) == noErr && found == child);
	CHECK(HIViewGetIndexedSubview(parent, 1, &found) != noErr);
#endif
	HIViewID id = { 'tstV', 9 }, returnedID;
	CHECK(HIViewSetID(child, id) == noErr && HIViewGetID(child, &returnedID) == noErr);
	CHECK(returnedID.signature == id.signature && returnedID.id == id.id);
	CHECK(GetControlID(child, &returnedID) == noErr && returnedID.id == id.id);
	HIViewKind kind;
	CHECK(HIViewGetKind(child, &kind) == noErr && kind.kind == kControlKindHIImageView);
	CHECK(HIViewSetText(parent, CFSTR("View text")) == noErr);
	CFStringRef label = HIViewCopyText(parent);
	CHECK(label && CFEqual(label, CFSTR("View text")));
	CFRelease(label);
	CHECK(HIViewSetViewSize(parent, 20) == noErr && HIViewGetViewSize(parent) == 20);
	CHECK(GetControlViewSize(parent) == 20);
	HIRect frame, optimal;
	CHECK(HIViewGetFrame(child, &frame) == noErr && frame.origin.x == 8 && frame.origin.y == 11);
	CHECK(HIViewGetOptimalBounds(child, &optimal, NULL) == noErr);
	HIViewPartCode part;
	HIPoint location = CGPointMake(1, 1);
	CHECK(HIViewGetPartHit(child, &location, &part) == noErr);
	CHECK(HIViewGetFocusPart(child, &part) == noErr && part == kHIViewNoPart);
	CHECK(!HIViewSubtreeContainsFocus(parent));

	CHECK(HIImageViewSetAlpha(child, 0.5f) == noErr && fabs(HIImageViewGetAlpha(child) - 0.5f) < 0.01f);
	CHECK(HIImageViewSetOpaque(child, true) == noErr && HIImageViewIsOpaque(child));
	CHECK(HIImageViewSetScaleToFit(child, true) == noErr && HIImageViewGetScaleToFit(child));
	CHECK(HIImageViewSetImage(child, image) == noErr);
	CGImageRef copy = HIImageViewCopyImage(child);
	CHECK(copy && CGImageGetWidth(copy) == 4 && CGImageGetHeight(copy) == 4);
	CGImageRelease(copy);
	CHECK(HIViewDrawCGImage(context, &frame, image) == noErr);

	HIShapeRef shape = NULL;
	CHECK(HIViewCopyShape(child, kHIViewStructureMetaPart, &shape) == noErr && shape);
	CFRelease(shape);

	RgnHandle region = NewRgn();
	CHECK(region);
	SetRectRgn(region, 0, 0, 4, 4);
	CHECK(HIViewConvertRegion(region, child, parent) == noErr);
	GetRegionBounds(region, &bounds);
	CHECK(bounds.left == 8 && bounds.top == 11);
	DisposeRgn(region);

	OptionBits attributes = 0;
	CHECK(HIViewChangeAttributes(child, kHIViewAttributeSendCommandToUserFocus, 0) == noErr);
	CHECK(HIViewGetAttributes(child, &attributes) == noErr && (attributes & kHIViewAttributeSendCommandToUserFocus));
	CHECK(HIViewChangeAttributes(child, 0, kHIViewAttributeSendCommandToUserFocus) == noErr);
	HIViewFeatures features;
	CHECK(HIViewGetFeatures(child, &features) == noErr);
	CHECK(HIViewChangeFeatures(child, kHIViewFeatureDoesNotDraw, 0) == noErr);
	CHECK(HIViewGetFeatures(child, &features) == noErr && (features & kHIViewFeatureDoesNotDraw));
	CHECK(HIViewChangeFeatures(child, 0, kHIViewFeatureDoesNotDraw) == noErr);
	CHECK(HIViewCreateOffscreenImage(child, 0, &frame, &copy) == noErr && copy);
	CHECK(CGImageGetWidth(copy) == 4 && CGImageGetHeight(copy) == 4);
	CGImageRelease(copy);

	HISize minimum, maximum;
	CHECK(HIViewGetSizeConstraints(child, &minimum, &maximum) == noErr);
	CHECK(minimum.width <= maximum.width && minimum.height <= maximum.height);

	CHECK(HIViewReshapeStructure(child) == noErr);
	CHECK(HIViewRegionChanged(child, kHIViewStructureMetaPart) == noErr);
	CHECK(HIViewGetNeedsDisplay(child));
	CHECK(HIViewSetNeedsDisplay(child, false) == noErr);
	HIRect damage = CGRectMake(0, 0, 2, 2);
	shape = HIShapeCreateWithRect(&damage);
	CHECK(shape && HIViewSetNeedsDisplayInShape(child, shape, true) == noErr);
	CFRelease(shape);
	region = NewRgn();
	CHECK(region);
	SetRectRgn(region, 0, 0, 2, 2);
	CHECK(HIViewSetNeedsDisplayInRegion(child, region, false) == noErr);
	DisposeRgn(region);
	CHECK(HIViewScrollRect(child, &damage, 1, 0) == noErr);

	HILayoutInfo layout = { 0 }, updated = { 0 };
	layout.version = kHILayoutInfoVersionZero;
	layout.binding.top.kind = kHILayoutBindTop;
	layout.binding.top.offset = 10;
	CHECK(HIViewSuspendLayout(child) == noErr);
	CHECK(!HIViewIsLayoutActive(child) && !HIViewIsLayoutLatentlyActive(child));
	CHECK(HIViewSetLayoutInfo(child, &layout) == noErr);
	CHECK(HIViewGetLayoutInfo(child, &updated) == noErr && updated.binding.top.kind == kHILayoutBindTop);
	CHECK(HIViewResumeLayout(child) == noErr && HIViewIsLayoutActive(child) && HIViewIsLayoutLatentlyActive(child));
	CHECK(HIViewApplyLayout(child) == noErr);
	CHECK(HIViewGetFrame(child, &frame) == noErr && frame.origin.y == 10);

	HIViewRef field = NULL, other = NULL;
	Rect fieldRect = { 0, 0, 20, 40 };
	CHECK(CreateEditUnicodeTextControl(window, &fieldRect, CFSTR("a"), false, NULL, &field) == noErr);
	CHECK(CreateEditUnicodeTextControl(window, &fieldRect, CFSTR("b"), false, NULL, &other) == noErr);
	CHECK(HIViewAddSubview(parent, field) == noErr && HIViewAddSubview(parent, other) == noErr);
	CHECK(HIViewSetFirstSubViewFocus(parent, field) == noErr);
	CHECK(HIViewSetNextFocus(field, other) == noErr);
	CHECK(HIViewAdvanceFocus(parent, 0) == noErr);
	CHECK(HIViewSubtreeContainsFocus(parent));

	CHECK(HIViewRemoveFromSuperview(child) == noErr && HIViewCountSubviews(parent) == 2);
	CFRelease(child);
	CGImageRelease(image);
	CGContextRelease(context);
	DisposeWindow(window);
	return 0;
}
