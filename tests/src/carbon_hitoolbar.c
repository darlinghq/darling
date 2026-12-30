/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <unistd.h>

#if defined(DARLING)
static int testPersistence(void)
{
	CFStringRef identifier = CFStringCreateWithFormat(NULL, NULL, CFSTR("toolbar-persistence-%d-%f"),
		getpid(), CFAbsoluteTimeGetCurrent());
	CHECK(identifier);
	HIToolbarRef toolbar = NULL;
	CHECK(HIToolbarCreate(identifier, kHIToolbarAutoSavesConfig, &toolbar) == noErr);
	const void* identifiers[] = { kHIToolbarSpaceIdentifier, kHIToolbarSeparatorIdentifier };
	CFArrayRef items = CFArrayCreate(NULL, identifiers, 2, &kCFTypeArrayCallBacks);
	CHECK(items && HIToolbarSetItemsWithIdentifiers(toolbar, items) == noErr);
	CFRelease(items);
	CHECK(HIToolbarSetDisplaySize(toolbar, kHIToolbarDisplaySizeSmall) == noErr);
	CFRelease(toolbar);

	WindowRef window = NULL;
	Rect bounds = { 0, 0, 75, 120 };
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
	CHECK(HIToolbarCreate(identifier, kHIToolbarAutoSavesConfig, &toolbar) == noErr);
	CHECK(SetWindowToolbar(window, toolbar) == noErr);
	CHECK(HIToolbarCopyItems(toolbar, &items) == noErr && CFArrayGetCount(items) == 2);
	CFStringRef itemIdentifier = NULL;
	CHECK(HIToolbarItemCopyIdentifier((HIToolbarItemRef) CFArrayGetValueAtIndex(items, 1), &itemIdentifier) == noErr);
	CHECK(CFEqual(itemIdentifier, kHIToolbarSeparatorIdentifier));
	CFRelease(itemIdentifier);
	CFRelease(items);
	HIToolbarDisplaySize size = 0;
	CHECK(HIToolbarGetDisplaySize(toolbar, &size) == noErr && size == kHIToolbarDisplaySizeSmall);
	DisposeWindow(window);
	CFRelease(toolbar);
	CFStringRef key = CFStringCreateWithFormat(NULL, NULL, CFSTR("HIToolbar Configuration %@"), identifier);
	CHECK(key);
	CFPreferencesSetAppValue(key, NULL, kCFPreferencesCurrentApplication);
	CHECK(CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication));
	CFRelease(key);
	CFRelease(identifier);
	return 0;
}
#endif

int main(void)
{
	HIToolbarRef toolbar = NULL;
	HIToolbarItemRef item = NULL;
	CFStringRef identifier = CFSTR("test-toolbar"), copy = NULL;
	CHECK(HIToolbarCreate(identifier, 0, &toolbar) == noErr);
	CHECK(HIToolbarCopyIdentifier(toolbar, &copy) == noErr && CFEqual(copy, identifier));
	CFRelease(copy);
	OptionBits attributes = 0;
	CHECK(HIToolbarChangeAttributes(toolbar, kHIToolbarIsConfigurable, 0) == noErr);
	CHECK(HIToolbarGetAttributes(toolbar, &attributes) == noErr && (attributes & kHIToolbarIsConfigurable));
	HIToolbarDisplayMode mode;
	HIToolbarDisplaySize size;
	CHECK(HIToolbarSetDisplayMode(toolbar, kHIToolbarDisplayModeIconOnly) == noErr);
	CHECK(HIToolbarGetDisplayMode(toolbar, &mode) == noErr && mode == kHIToolbarDisplayModeIconOnly);
	CHECK(HIToolbarSetDisplaySize(toolbar, kHIToolbarDisplaySizeSmall) == noErr);
	CHECK(HIToolbarGetDisplaySize(toolbar, &size) == noErr && size == kHIToolbarDisplaySizeSmall);
	CHECK(HIToolbarSetDelegate(toolbar, HIApplicationGetCurrent()) == noErr);
	CHECK(HIToolbarGetDelegate(toolbar) == HIApplicationGetCurrent());
	CHECK(HIToolbarSetDelegate(toolbar, NULL) == noErr);

	CHECK(HIToolbarCreateItemWithIdentifier(toolbar, kHIToolbarSpaceIdentifier, NULL, &item) == noErr);
	CHECK(HIToolbarInsertItemAtIndex(toolbar, item, 0) == noErr && HIToolbarItemGetToolbar(item) == toolbar);
	CHECK(HIToolbarRemoveItemAtIndex(toolbar, 0) == noErr && !HIToolbarItemGetToolbar(item));
	CFRelease(item);
	CHECK(HIToolbarItemCreate(CFSTR("test-item"), 0, &item) == noErr);
	CHECK(HIToolbarAppendItem(toolbar, item) == noErr);
	CHECK(HIToolbarItemCopyIdentifier(item, &copy) == noErr && CFEqual(copy, CFSTR("test-item")));
	CFRelease(copy);
	CHECK(HIToolbarItemSetLabel(item, CFSTR("Label")) == noErr);
	CHECK(HIToolbarItemCopyLabel(item, &copy) == noErr && CFEqual(copy, CFSTR("Label")));
	CFRelease(copy);
	CFStringRef helpShort = NULL, helpLong = NULL;
	CHECK(HIToolbarItemSetHelpText(item, CFSTR("Short"), CFSTR("Long")) == noErr);
	CHECK(HIToolbarItemCopyHelpText(item, &helpShort, &helpLong) == noErr);
	CHECK(CFEqual(helpShort, CFSTR("Short")) && CFEqual(helpLong, CFSTR("Long")));
	CFRelease(helpShort);
	CFRelease(helpLong);
	MenuCommand command = 0;
	CHECK(HIToolbarItemSetCommandID(item, 'test') == noErr);
	CHECK(HIToolbarItemGetCommandID(item, &command) == noErr && command == 'test');
	IconRef icon = NULL;
	CHECK(GetIconRef(kOnSystemDisk, kSystemIconsCreator, kGenericDocumentIcon, &icon) == noErr);
	CHECK(HIToolbarItemSetIconRef(item, icon) == noErr);
	ReleaseIconRef(icon);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 4, 4, 8, 16, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CHECK(context);
	CGImageRef image = CGBitmapContextCreateImage(context), imageCopy = NULL;
	CHECK(image && HIToolbarItemSetImage(item, image) == noErr);
	CHECK(HIToolbarItemCopyImage(item, &imageCopy) == noErr && imageCopy && CGImageGetWidth(imageCopy) == 4);
	CGImageRelease(imageCopy);
	CGImageRelease(image);
	CGContextRelease(context);

	MenuRef menu = NULL, copiedMenu = NULL;
	CHECK(CreateNewMenu(123, 0, &menu) == noErr && HIToolbarItemSetMenu(item, menu) == noErr);
	CHECK(HIToolbarItemCopyMenu(item, &copiedMenu) == noErr && copiedMenu == menu);
	ReleaseMenu(copiedMenu);
	ReleaseMenu(menu);
	CHECK(HIToolbarItemSetEnabled(item, false) == noErr && !HIToolbarItemIsEnabled(item));
	CHECK(HIToolbarItemGetAttributes(item, &attributes) == noErr && (attributes & kHIToolbarItemDisabled));
	CHECK(HIToolbarItemChangeAttributes(item, 0, kHIToolbarItemDisabled) == noErr && HIToolbarItemIsEnabled(item));
	CFArrayRef items = NULL;
	CHECK(HIToolbarCopyItems(toolbar, &items) == noErr && CFArrayGetCount(items) == 1);
	CHECK(CFArrayGetValueAtIndex(items, 0) == item);
	CFRelease(items);
	CHECK(HIToolbarRemoveItemAtIndex(toolbar, 1) != noErr);

	const void* identifiers[] = { kHIToolbarSpaceIdentifier, kHIToolbarSeparatorIdentifier };
	CFArrayRef array = CFArrayCreate(NULL, identifiers, 2, &kCFTypeArrayCallBacks);
	CHECK(array && HIToolbarSetItemsWithIdentifiers(toolbar, array) == noErr);
	CHECK(HIToolbarCopyItems(toolbar, &items) == noErr && CFArrayGetCount(items) == 2);
	CFRelease(items);
	CFRelease(array);
	Rect bounds = { 0, 0, 90, 160 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
#if defined(DARLING)
	CHECK(HIToolbarItemGetAttributesInWindow(item, window, NULL, &attributes) == paramErr);
	CHECK(HIToolbarItemChangeAttributesInWindow(item, window, kHIToolbarItemDisabled, 0, 0) == paramErr);
	HIToolbarItemRef absent = NULL;
	CHECK(HIToolbarGetSelectedItemInWindow(toolbar, window, &absent) == paramErr && !absent);
#endif
	CHECK(HIToolbarAppendItem(toolbar, item) == noErr);
	CHECK(SetWindowToolbar(window, toolbar) == noErr);
	HIToolbarRef attached = NULL;
	CHECK(GetWindowToolbar(window, &attached) == noErr && attached == toolbar);
	OptionBits overrides = 0;
	CHECK(HIToolbarItemChangeAttributesInWindow(item, window, kHIToolbarItemDisabled | kHIToolbarItemSelected, 0, 0) == noErr);
	CHECK(HIToolbarItemGetAttributesInWindow(item, window, &overrides, &attributes) == noErr);
	CHECK((attributes & kHIToolbarItemDisabled) && (overrides & kHIToolbarItemDisabled) && HIToolbarItemIsEnabled(item));
	HIToolbarItemRef selected = NULL;
	CHECK(HIToolbarGetSelectedItemInWindow(toolbar, window, &selected) == noErr && selected == item);
	CHECK(HIToolbarItemChangeAttributesInWindow(item, window, 0, 0, kHIToolbarItemDisabled | kHIToolbarItemSelected) == noErr);
	CHECK(HIToolbarGetSelectedItemInWindow(toolbar, window, &selected) == noErr && !selected);
	CHECK(HIToolbarItemConfigDataChanged(item) == noErr);
	CHECK(ShowHideWindowToolbar(window, false, false) == noErr && !IsWindowToolbarVisible(window));
	CHECK(ShowHideWindowToolbar(window, true, false) == noErr && IsWindowToolbarVisible(window));
	DisposeWindow(window);
	CFRelease(item);
	CFRelease(toolbar);
#if defined(DARLING)
	CHECK(testPersistence() == 0);
#endif
	return 0;
}
