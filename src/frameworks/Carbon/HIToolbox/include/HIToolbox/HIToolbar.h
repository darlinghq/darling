/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _HITOOLBOX_HITOOLBAR_H_
#define _HITOOLBOX_HITOOLBAR_H_

#include <HIToolbox/HIObject.h>
#include <HIToolbox/Menus.h>
#include <LaunchServices/IconsCore.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
typedef HIObjectRef HIToolbarRef;
typedef HIObjectRef HIToolbarItemRef;
typedef UInt32 HIToolbarDisplayMode;
typedef UInt32 HIToolbarDisplaySize;

#define kHIToolbarIdentifierKey CFSTR("identifier")
#define kHIToolbarDataKey CFSTR("data")
#define kHIToolbarSeparatorIdentifier CFSTR("com.apple.hitoolbox.toolbar.separator")
#define kHIToolbarSpaceIdentifier CFSTR("com.apple.hitoolbox.toolbar.space")
#define kHIToolbarFlexibleSpaceIdentifier CFSTR("com.apple.hitoolbox.toolbar.flexiblespace")
#define kHIToolbarCustomizeIdentifier CFSTR("com.apple.hitoolbox.toolbar.customize")
#define kHIToolbarPrintItemIdentifier CFSTR("com.apple.hitoolbox.toolbar.print")
#define kHIToolbarFontsItemIdentifier CFSTR("com.apple.hitoolbox.toolbar.fonts")
#define kHIToolbarItemClassID CFSTR("com.apple.hitoolbaritem")

enum {
	kHIToolbarDisplayModeDefault = 0,
	kHIToolbarDisplayModeIconAndLabel = 1,
	kHIToolbarDisplayModeIconOnly = 2,
	kHIToolbarDisplayModeLabelOnly = 3,
};

enum {
	kHIToolbarDisplaySizeDefault = 0,
	kHIToolbarDisplaySizeNormal = 1,
	kHIToolbarDisplaySizeSmall = 2,
};

enum {
	kHIToolbarNoAttributes = 0,
	kHIToolbarAutoSavesConfig = 1 << 0,
	kHIToolbarIsConfigurable = 1 << 1,
	kHIToolbarValidAttrs = kHIToolbarAutoSavesConfig | kHIToolbarIsConfigurable,

	kHIToolbarItemNoAttributes = 0,
	kHIToolbarItemAllowDuplicates = 1 << 0,
	kHIToolbarItemCantBeRemoved = 1 << 1,
	kHIToolbarItemAnchoredLeft = 1 << 2,
	kHIToolbarItemIsSeparator = 1 << 3,
	kHIToolbarItemSendCmdToUserFocus = 1 << 4,
	kHIToolbarItemLabelDisabled = 1 << 5,
	kHIToolbarItemDisabled = 1 << 6,
	kHIToolbarItemSelected = 1 << 7,
	kHIToolbarItemValidAttrs = 0xFF,
	kHIToolbarItemMutableAttrs = kHIToolbarItemCantBeRemoved | kHIToolbarItemAnchoredLeft |
		kHIToolbarItemLabelDisabled | kHIToolbarItemDisabled | kHIToolbarItemSelected,
};

enum {
	kEventClassToolbar = 'tbar',
	kEventClassToolbarItem = 'tbit',
	kEventClassToolbarItemView = 'tbiv',
	kEventParamToolbar = 'tbar',
	kEventParamToolbarItem = 'tbit',
	kEventParamToolbarItemIdentifier = 'tbii',
	kEventParamToolbarItemConfigData = 'tbid',
	typeHIToolbarRef = 'tbar',
	typeHIToolbarItemRef = 'tbit',
	kEventToolbarGetDefaultIdentifiers = 1,
	kEventToolbarGetAllowedIdentifiers = 2,
	kEventToolbarCreateItemWithIdentifier = 3,
	kEventToolbarCreateItemFromDrag = 4,
	kEventToolbarItemAdded = 5,
	kEventToolbarItemRemoved = 6,
	kEventToolbarDisplayModeChanged = 7,
	kEventToolbarDisplaySizeChanged = 8,
	kEventToolbarLayoutChanged = 9,
	kEventToolbarGetSelectableIdentifiers = 10,
	kEventToolbarBeginMultiChange = 12,
	kEventToolbarEndMultiChange = 13,
	kEventToolbarItemImageChanged = 1,
	kEventToolbarItemLabelChanged = 2,
	kEventToolbarItemHelpTextChanged = 3,
	kEventToolbarItemCommandIDChanged = 4,
	kEventToolbarItemGetPersistentData = 5,
	kEventToolbarItemCreateCustomView = 6,
	kEventToolbarItemEnabledStateChanged = 7,
	kEventToolbarItemPerformAction = 8,
	kEventToolbarItemWouldAcceptDrop = 10,
	kEventToolbarItemAcceptDrop = 11,
	kEventToolbarItemSelectedStateChanged = 12,
};

OSStatus HIToolbarCreate(CFStringRef inIdentifier, OptionBits inAttributes, HIToolbarRef* outToolbar);
OSStatus HIToolbarGetAttributes(HIToolbarRef inToolbar, OptionBits* outAttributes);
OSStatus HIToolbarChangeAttributes(HIToolbarRef inToolbar, OptionBits inAttrsToSet, OptionBits inAttrsToClear);
OSStatus HIToolbarGetDisplayMode(HIToolbarRef inToolbar, HIToolbarDisplayMode* outDisplayMode);
OSStatus HIToolbarSetDisplayMode(HIToolbarRef inToolbar, HIToolbarDisplayMode inDisplayMode);
OSStatus HIToolbarGetDisplaySize(HIToolbarRef inToolbar, HIToolbarDisplaySize* outSize);
OSStatus HIToolbarSetDisplaySize(HIToolbarRef inToolbar, HIToolbarDisplaySize inSize);
OSStatus HIToolbarCopyIdentifier(HIToolbarRef inToolbar, CFStringRef* outIdentifier);
OSStatus HIToolbarSetItemsWithIdentifiers(HIToolbarRef inToolbar, CFArrayRef inArray);
OSStatus HIToolbarCopyItems(HIToolbarRef inToolbar, CFArrayRef* outItems);
OSStatus HIToolbarCreateItemWithIdentifier(HIToolbarRef inToolbar, CFStringRef inIdentifier, CFTypeRef inConfigData,
	HIToolbarItemRef* outItem);
OSStatus HIToolbarInsertItemAtIndex(HIToolbarRef inToolbar, HIToolbarItemRef inItem, CFIndex inIndex);
OSStatus HIToolbarAppendItem(HIToolbarRef inToolbar, HIToolbarItemRef inItem);
OSStatus HIToolbarRemoveItemAtIndex(HIToolbarRef inToolbar, CFIndex inIndex);
OSStatus HIToolbarSetDelegate(HIToolbarRef inToolbar, HIObjectRef inDelegate);
HIObjectRef HIToolbarGetDelegate(HIToolbarRef inToolbar);
OSStatus HIToolbarItemCreate(CFStringRef inIdentifier, OptionBits inOptions, HIToolbarItemRef* outItem);
OSStatus HIToolbarItemCopyIdentifier(HIToolbarItemRef inItem, CFStringRef* outIdentifier);
OSStatus HIToolbarItemGetAttributes(HIToolbarItemRef inItem, OptionBits* outAttributes);
OSStatus HIToolbarItemChangeAttributes(HIToolbarItemRef inItem, OptionBits inAttrsToSet, OptionBits inAttrsToClear);
OSStatus HIToolbarItemGetAttributesInWindow(HIToolbarItemRef inItem, WindowRef inWindow, OptionBits*
	outOverriddenAttributes, OptionBits* outCombinedAttributes);
OSStatus HIToolbarItemChangeAttributesInWindow(HIToolbarItemRef inItem, WindowRef inWindow, OptionBits inAttrsToSet,
	OptionBits inAttrsToClear, OptionBits inAttrsToNoLongerOverride);
OSStatus HIToolbarGetSelectedItemInWindow(HIToolbarRef inToolbar, WindowRef inWindow, HIToolbarItemRef* outItem);
OSStatus HIToolbarItemSetLabel(HIToolbarItemRef inItem, CFStringRef inLabel);
OSStatus HIToolbarItemCopyLabel(HIToolbarItemRef inItem, CFStringRef* outLabel);
OSStatus HIToolbarItemSetHelpText(HIToolbarItemRef inItem, CFStringRef inShortText, CFStringRef inLongText);
OSStatus HIToolbarItemCopyHelpText(HIToolbarItemRef inItem, CFStringRef* outShortText, CFStringRef* outLongText);
OSStatus HIToolbarItemSetCommandID(HIToolbarItemRef inItem, MenuCommand inCommandID);
OSStatus HIToolbarItemGetCommandID(HIToolbarItemRef inItem, MenuCommand* outCommandID);
OSStatus HIToolbarItemSetIconRef(HIToolbarItemRef inItem, IconRef inIcon);
OSStatus HIToolbarItemSetImage(HIToolbarItemRef inItem, CGImageRef inImage);
OSStatus HIToolbarItemCopyImage(HIToolbarItemRef inItem, CGImageRef* outImage);
OSStatus HIToolbarItemSetMenu(HIToolbarItemRef inItem, MenuRef inMenu);
OSStatus HIToolbarItemCopyMenu(HIToolbarItemRef inItem, MenuRef* outMenu);
HIToolbarRef HIToolbarItemGetToolbar(HIToolbarItemRef inItem);
Boolean HIToolbarItemIsEnabled(HIToolbarItemRef inItem);
OSStatus HIToolbarItemSetEnabled(HIToolbarItemRef inItem, Boolean inEnabled);
OSStatus HIToolbarItemConfigDataChanged(HIToolbarItemRef inItem);
#endif

#ifdef __cplusplus
}
#endif

#endif
