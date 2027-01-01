/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/*
 * Decoding and encoding UIKit objects with the keys of Interface Builder
 * archives.  Most properties are table-driven: an archive key, the property
 * it sets and how it is stored; a key that is absent leaves the value the
 * object's initializer set (ibtool writes only non-default values).  The
 * keys were read off ibtool output for our own .xib and .storyboard sources
 * (tests/fixtures/uikit-nib); keys marked "not observed" are the same
 * family's names for values our fixtures do not set.
 */
#import "UIKitPrivate.h"
#import "UIKitNibCoding.h"
#import "UINibLoadingPrivate.h"
#import <objc/runtime.h>
#import <objc/message.h>

#pragma mark - Table-driven properties

typedef enum {
	UINibKeyObject,
	UINibKeyBool,
	UINibKeyInverseBool,   /* archived as the negation ("disabled") */
	UINibKeyInteger,
	UINibKeyReal,
	UINibKeySize,
	UINibKeyPoint,
	UINibKeyRect,
	UINibKeyInsets,
	UINibKeyAlignment,
} UINibKeyKind;

typedef struct {
	const char *key;
	const char *property;
	UINibKeyKind kind;
} UINibKeyMapping;

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static SEL setterFor(const char *property)
{
	char buffer[128];
	snprintf(buffer, sizeof(buffer), "set%c%s:", toupper((unsigned char)property[0]), property + 1);
	return sel_registerName(buffer);
}

static SEL getterFor(const char *property)
{
	return sel_registerName(property);
}

/* Calls a one-argument setter with a number converted to the argument type
 * the method declares (BOOL, integers, float or double). */
static void setNumber(id object, SEL setter, double real, long long integer, BOOL useReal)
{
	NSMethodSignature *signature = [object methodSignatureForSelector:setter];
	if (signature == nil || [signature numberOfArguments] != 3)
		return;
	const char *type = [signature getArgumentTypeAtIndex:2];
	while (*type == 'r' || *type == 'n' || *type == 'N' || *type == 'o' || *type == 'O' || *type == 'V')
		type++;
	long long asInteger = useReal ? (long long)real : integer;
	double asReal = useReal ? real : (double)integer;
	switch (*type) {
	case 'f': ((void (*)(id, SEL, float))objc_msgSend)(object, setter, (float)asReal); break;
	case 'd': ((void (*)(id, SEL, double))objc_msgSend)(object, setter, asReal); break;
	case 'B': ((void (*)(id, SEL, bool))objc_msgSend)(object, setter, asInteger != 0); break;
	case 'c': case 'C': ((void (*)(id, SEL, char))objc_msgSend)(object, setter, (char)asInteger); break;
	case 's': case 'S': ((void (*)(id, SEL, short))objc_msgSend)(object, setter, (short)asInteger); break;
	case 'i': case 'I': ((void (*)(id, SEL, int))objc_msgSend)(object, setter, (int)asInteger); break;
	case 'l': case 'L': ((void (*)(id, SEL, long))objc_msgSend)(object, setter, (long)asInteger); break;
	case 'q': case 'Q': ((void (*)(id, SEL, long long))objc_msgSend)(object, setter, asInteger); break;
	default: break;
	}
}

static double getNumber(id object, SEL getter, BOOL *ok)
{
	NSMethodSignature *signature = [object methodSignatureForSelector:getter];
	*ok = NO;
	if (signature == nil || [signature numberOfArguments] != 2)
		return 0;
	const char *type = [signature methodReturnType];
	*ok = YES;
	switch (*type) {
	case 'f': return ((float (*)(id, SEL))objc_msgSend)(object, getter);
	case 'd': return ((double (*)(id, SEL))objc_msgSend)(object, getter);
	case 'B': return ((bool (*)(id, SEL))objc_msgSend)(object, getter);
	case 'c': case 'C': return ((char (*)(id, SEL))objc_msgSend)(object, getter);
	case 's': case 'S': return ((short (*)(id, SEL))objc_msgSend)(object, getter);
	case 'i': case 'I': return ((int (*)(id, SEL))objc_msgSend)(object, getter);
	case 'l': case 'L': return ((long (*)(id, SEL))objc_msgSend)(object, getter);
	case 'q': case 'Q': return (double)((long long (*)(id, SEL))objc_msgSend)(object, getter);
	default: *ok = NO; return 0;
	}
}

NSTextAlignment UINibTextAlignment(NSInteger archived)
{
	switch (archived) {
	case 1: return NSTextAlignmentCenter;
	case 2: return NSTextAlignmentRight;
	case 3: return NSTextAlignmentJustified;
	case 4: return NSTextAlignmentNatural;
	default: return NSTextAlignmentLeft;
	}
}

NSInteger UINibArchivedTextAlignment(NSTextAlignment alignment)
{
	if (alignment == NSTextAlignmentCenter) return 1;
	if (alignment == NSTextAlignmentRight) return 2;
	if (alignment == NSTextAlignmentJustified) return 3;
	if (alignment == NSTextAlignmentNatural) return 4;
	return 0;
}

static void decodeMappings(id object, NSCoder *coder, const UINibKeyMapping *mappings, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		const UINibKeyMapping *m = &mappings[i];
		NSString *key = @(m->key);
		if (![coder containsValueForKey:key])
			continue;
		SEL setter = setterFor(m->property);
		if (![object respondsToSelector:setter])
			continue;
		switch (m->kind) {
		case UINibKeyObject: {
			id value = [coder decodeObjectForKey:key];
			((void (*)(id, SEL, id))objc_msgSend)(object, setter, value);
			break;
		}
		case UINibKeyBool:
			setNumber(object, setter, 0, [coder decodeBoolForKey:key], NO);
			break;
		case UINibKeyInverseBool:
			setNumber(object, setter, 0, ![coder decodeBoolForKey:key], NO);
			break;
		case UINibKeyInteger:
			setNumber(object, setter, 0, [coder decodeIntegerForKey:key], NO);
			break;
		case UINibKeyReal:
			setNumber(object, setter, [coder decodeDoubleForKey:key], 0, YES);
			break;
		case UINibKeyAlignment:
			setNumber(object, setter, 0, UINibTextAlignment([coder decodeIntegerForKey:key]), NO);
			break;
		case UINibKeySize:
			((void (*)(id, SEL, CGSize))objc_msgSend)(object, setter, [coder decodeCGSizeForKey:key]);
			break;
		case UINibKeyPoint:
			((void (*)(id, SEL, CGPoint))objc_msgSend)(object, setter, [coder decodeCGPointForKey:key]);
			break;
		case UINibKeyRect:
			((void (*)(id, SEL, CGRect))objc_msgSend)(object, setter, [coder decodeCGRectForKey:key]);
			break;
		case UINibKeyInsets:
			((void (*)(id, SEL, UIEdgeInsets))objc_msgSend)(object, setter, [coder decodeUIEdgeInsetsForKey:key]);
			break;
		}
	}
}

static void encodeMappings(id object, NSCoder *coder, const UINibKeyMapping *mappings, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		const UINibKeyMapping *m = &mappings[i];
		NSString *key = @(m->key);
		SEL getter = getterFor(m->property);
		if (![object respondsToSelector:getter]) {
			/* "enabled" is read through isEnabled and friends. */
			char buffer[128];
			snprintf(buffer, sizeof(buffer), "is%c%s", toupper((unsigned char)m->property[0]), m->property + 1);
			getter = sel_registerName(buffer);
			if (![object respondsToSelector:getter])
				continue;
		}
		BOOL ok = NO;
		switch (m->kind) {
		case UINibKeyObject: {
			id value = ((id (*)(id, SEL))objc_msgSend)(object, getter);
			if (value != nil)
				[coder encodeObject:value forKey:key];
			break;
		}
		case UINibKeyBool: {
			double v = getNumber(object, getter, &ok);
			if (ok)
				[coder encodeBool:v != 0 forKey:key];
			break;
		}
		case UINibKeyInverseBool: {
			double v = getNumber(object, getter, &ok);
			if (ok)
				[coder encodeBool:v == 0 forKey:key];
			break;
		}
		case UINibKeyInteger: {
			double v = getNumber(object, getter, &ok);
			if (ok)
				[coder encodeInteger:(NSInteger)v forKey:key];
			break;
		}
		case UINibKeyReal: {
			double v = getNumber(object, getter, &ok);
			if (ok)
				[coder encodeDouble:v forKey:key];
			break;
		}
		case UINibKeyAlignment: {
			double v = getNumber(object, getter, &ok);
			if (ok)
				[coder encodeInteger:UINibArchivedTextAlignment((NSTextAlignment)v) forKey:key];
			break;
		}
		case UINibKeySize:
			[coder encodeCGSize:((CGSize (*)(id, SEL))objc_msgSend)(object, getter) forKey:key];
			break;
		case UINibKeyPoint:
			[coder encodeCGPoint:((CGPoint (*)(id, SEL))objc_msgSend)(object, getter) forKey:key];
			break;
		case UINibKeyRect:
			[coder encodeCGRect:((CGRect (*)(id, SEL))objc_msgSend)(object, getter) forKey:key];
			break;
		case UINibKeyInsets:
			[coder encodeUIEdgeInsets:((UIEdgeInsets (*)(id, SEL))objc_msgSend)(object, getter) forKey:key];
			break;
		}
	}
}

#pragma mark - The tables

static const UINibKeyMapping viewKeys[] = {
	{ "UITag", "tag", UINibKeyInteger },
	{ "UIContentMode", "contentMode", UINibKeyInteger },
	{ "UIAutoresizingMask", "autoresizingMask", UINibKeyInteger },
	{ "UIAutoresizeSubviews", "autoresizesSubviews", UINibKeyBool },
	{ "UIClipsToBounds", "clipsToBounds", UINibKeyBool },
	{ "UIClearsContextBeforeDrawing", "clearsContextBeforeDrawing", UINibKeyBool },
	{ "UIUserInteractionDisabled", "userInteractionEnabled", UINibKeyInverseBool },
	{ "UIMultipleTouchEnabled", "multipleTouchEnabled", UINibKeyBool },
	{ "UIHidden", "hidden", UINibKeyBool },
	{ "UIAlpha", "alpha", UINibKeyReal },
	{ "UIBackgroundColor", "backgroundColor", UINibKeyObject },
	{ "UITintColor", "tintColor", UINibKeyObject },
	{ "UIViewLayoutMargins", "layoutMargins", UINibKeyInsets },
	{ "UIViewPreservesSuperviewMargins", "preservesSuperviewLayoutMargins", UINibKeyBool },
	{ "UIViewInsetsLayoutMarginsFromSafeArea", "insetsLayoutMarginsFromSafeArea", UINibKeyBool },
	{ "UIViewSemanticContentAttribute", "semanticContentAttribute", UINibKeyInteger },
	{ "UIRestorationIdentifier", "restorationIdentifier", UINibKeyObject },
	{ "UIAccessibilityLabel", "accessibilityLabel", UINibKeyObject },
	{ "UIAccessibilityHint", "accessibilityHint", UINibKeyObject },
	{ "UIAccessibilityValue", "accessibilityValue", UINibKeyObject },
	{ "UIAccessibilityIdentifier", "accessibilityIdentifier", UINibKeyObject },
	{ "UIAccessibilityTraits", "accessibilityTraits", UINibKeyInteger },
	{ "UIAccessibilityElement", "isAccessibilityElement", UINibKeyBool },
};

static const UINibKeyMapping controlKeys[] = {
	{ "UIContentHorizontalAlignment", "contentHorizontalAlignment", UINibKeyInteger },
	{ "UIContentVerticalAlignment", "contentVerticalAlignment", UINibKeyInteger },
	/* Not observed: the state flags, named like the other UI keys. */
	{ "UIDisabled", "enabled", UINibKeyInverseBool },
	{ "UISelected", "selected", UINibKeyBool },
	{ "UIHighlighted", "highlighted", UINibKeyBool },
};

static const UINibKeyMapping labelKeys[] = {
	{ "UIText", "text", UINibKeyObject },
	{ "UIFont", "font", UINibKeyObject },
	{ "UITextColor", "textColor", UINibKeyObject },
	{ "UIHighlightedColor", "highlightedTextColor", UINibKeyObject },
	{ "UITextAlignment", "textAlignment", UINibKeyAlignment },
	{ "UINumberOfLines", "numberOfLines", UINibKeyInteger },
	{ "UILineBreakMode", "lineBreakMode", UINibKeyInteger },
	{ "UIBaselineAdjustment", "baselineAdjustment", UINibKeyInteger },
	{ "UIMinimumScaleFactor", "minimumScaleFactor", UINibKeyReal },
	{ "UIAdjustsFontSizeToFit", "adjustsFontSizeToFitWidth", UINibKeyBool },
	{ "UIShadowColor", "shadowColor", UINibKeyObject },
	{ "UIShadowOffset", "shadowOffset", UINibKeySize },
	{ "UIPreferredMaxLayoutWidth", "preferredMaxLayoutWidth", UINibKeyReal },
	{ "UIAdjustsFontForContentSizeCategory", "adjustsFontForContentSizeCategory", UINibKeyBool },
	{ "UIDisabled", "enabled", UINibKeyInverseBool },
	{ "UIHighlighted", "highlighted", UINibKeyBool },
	/* Last: an attributed text replaces the plain one. */
	{ "UIAttributedText", "attributedText", UINibKeyObject },
};

static const UINibKeyMapping switchKeys[] = {
	{ "UISwitchOn", "on", UINibKeyBool },
	{ "UIOnTintColor", "onTintColor", UINibKeyObject },
	{ "UIThumbTintColor", "thumbTintColor", UINibKeyObject },
	{ "UIPreferredStyle", "preferredStyle", UINibKeyInteger },
};

static const UINibKeyMapping sliderKeys[] = {
	{ "UIMinValue", "minimumValue", UINibKeyReal },
	{ "UIMaxValue", "maximumValue", UINibKeyReal },
	{ "UIValue", "value", UINibKeyReal },
	{ "UIContinuous", "continuous", UINibKeyBool },
	{ "UIMinimumTrackTintColor", "minimumTrackTintColor", UINibKeyObject },
	{ "UIMaximumTrackTintColor", "maximumTrackTintColor", UINibKeyObject },
	{ "UIThumbTintColor", "thumbTintColor", UINibKeyObject },
	{ "UIMinimumValueImage", "minimumValueImage", UINibKeyObject },
	{ "UIMaximumValueImage", "maximumValueImage", UINibKeyObject },
};

static const UINibKeyMapping stepperKeys[] = {
	{ "UIMinimumValue", "minimumValue", UINibKeyReal },
	{ "UIMaximumValue", "maximumValue", UINibKeyReal },
	{ "UIStepValue", "stepValue", UINibKeyReal },
	{ "UIValue", "value", UINibKeyReal },
	{ "UIAutorepeat", "autorepeat", UINibKeyBool },
	{ "UIWraps", "wraps", UINibKeyBool },
	{ "UIContinuous", "continuous", UINibKeyBool },
};

static const UINibKeyMapping segmentedKeys[] = {
	{ "UIMomentary", "momentary", UINibKeyBool },
	{ "UISelectedSegmentTintColor", "selectedSegmentTintColor", UINibKeyObject },
	{ "UIApportionsSegmentWidthsByContent", "apportionsSegmentWidthsByContent", UINibKeyBool },
};

static const UINibKeyMapping textTraitKeys[] = {
	{ "UIAutocapitalizationType", "autocapitalizationType", UINibKeyInteger },
	{ "UIAutocorrectionType", "autocorrectionType", UINibKeyInteger },
	{ "UISpellCheckingType", "spellCheckingType", UINibKeyInteger },
	{ "UISmartQuotesType", "smartQuotesType", UINibKeyInteger },
	{ "UISmartDashesType", "smartDashesType", UINibKeyInteger },
	{ "UISmartInsertDeleteType", "smartInsertDeleteType", UINibKeyInteger },
	{ "UIKeyboardType", "keyboardType", UINibKeyInteger },
	{ "UIKeyboardAppearance", "keyboardAppearance", UINibKeyInteger },
	{ "UIReturnKeyType", "returnKeyType", UINibKeyInteger },
	{ "UIEnablesReturnKeyAutomatically", "enablesReturnKeyAutomatically", UINibKeyBool },
	{ "UISecureTextEntry", "secureTextEntry", UINibKeyBool },
	{ "UITextContentType", "textContentType", UINibKeyObject },
};

static const UINibKeyMapping textFieldKeys[] = {
	{ "UIText", "text", UINibKeyObject },
	{ "UIPlaceholder", "placeholder", UINibKeyObject },
	{ "UIFont", "font", UINibKeyObject },
	{ "UITextColor", "textColor", UINibKeyObject },
	{ "UITextAlignment", "textAlignment", UINibKeyAlignment },
	{ "UIBorderStyle", "borderStyle", UINibKeyInteger },
	{ "UIClearButtonMode", "clearButtonMode", UINibKeyInteger },
	{ "UIClearsOnBeginEditing", "clearsOnBeginEditing", UINibKeyBool },
	{ "UIAdjustsFontSizeToFit", "adjustsFontSizeToFitWidth", UINibKeyBool },
	{ "UIMinimumFontSize", "minimumFontSize", UINibKeyReal },
	{ "UIBackground", "background", UINibKeyObject },
	{ "UIDisabledBackground", "disabledBackground", UINibKeyObject },
	{ "UIAttributedText", "attributedText", UINibKeyObject },
	{ "UIAttributedPlaceholder", "attributedPlaceholder", UINibKeyObject },
};

static const UINibKeyMapping textViewKeys[] = {
	{ "UIText", "text", UINibKeyObject },
	{ "UIFont", "font", UINibKeyObject },
	{ "UITextColor", "textColor", UINibKeyObject },
	{ "UITextAlignment", "textAlignment", UINibKeyAlignment },
	/* Not observed: written when editing or selection is turned off. */
	{ "UIEditable", "editable", UINibKeyBool },
	{ "UISelectable", "selectable", UINibKeyBool },
	{ "UITextContainerInset", "textContainerInset", UINibKeyInsets },
	{ "UIDataDetectorTypes", "dataDetectorTypes", UINibKeyInteger },
	{ "UIAttributedText", "attributedText", UINibKeyObject },
};

static const UINibKeyMapping progressKeys[] = {
	{ "UIProgressViewStyle", "progressViewStyle", UINibKeyInteger },
	{ "UIProgress", "progress", UINibKeyReal },
	{ "UIProgressTintColor", "progressTintColor", UINibKeyObject },
	{ "UITrackTintColor", "trackTintColor", UINibKeyObject },
	{ "UIProgressImage", "progressImage", UINibKeyObject },
	{ "UITrackImage", "trackImage", UINibKeyObject },
};

static const UINibKeyMapping activityKeys[] = {
	{ "UIHidesWhenStopped", "hidesWhenStopped", UINibKeyBool },
	{ "UIColor", "color", UINibKeyObject },
};

static const UINibKeyMapping stackKeys[] = {
	{ "UIStackViewAxis", "axis", UINibKeyInteger },
	{ "UIStackViewDistribution", "distribution", UINibKeyInteger },
	{ "UIStackViewAlignment", "alignment", UINibKeyInteger },
	{ "UIStackViewSpacing", "spacing", UINibKeyReal },
	{ "UIStackViewBaselineRelative", "baselineRelativeArrangement", UINibKeyBool },
	{ "UIStackViewLayoutMarginsRelative", "layoutMarginsRelativeArrangement", UINibKeyBool },
};

static const UINibKeyMapping scrollKeys[] = {
	{ "UIScrollDisabled", "scrollEnabled", UINibKeyInverseBool },
	{ "UIBounceEnabled", "bounces", UINibKeyBool },
	{ "UIAlwaysBounceVertical", "alwaysBounceVertical", UINibKeyBool },
	{ "UIAlwaysBounceHorizontal", "alwaysBounceHorizontal", UINibKeyBool },
	{ "UIPagingEnabled", "pagingEnabled", UINibKeyBool },
	{ "UIShowsHorizontalScrollIndicator", "showsHorizontalScrollIndicator", UINibKeyBool },
	{ "UIShowsVerticalScrollIndicator", "showsVerticalScrollIndicator", UINibKeyBool },
	{ "UIIndicatorStyle", "indicatorStyle", UINibKeyInteger },
	{ "UIMinimumZoomScale", "minimumZoomScale", UINibKeyReal },
	{ "UIMaximumZoomScale", "maximumZoomScale", UINibKeyReal },
	{ "UIBouncesZoom", "bouncesZoom", UINibKeyBool },
	{ "UIDirectionalLockEnabled", "directionalLockEnabled", UINibKeyBool },
	{ "UIDelaysContentTouches", "delaysContentTouches", UINibKeyBool },
	{ "UICanCancelContentTouches", "canCancelContentTouches", UINibKeyBool },
	{ "UIKeyboardDismissMode", "keyboardDismissMode", UINibKeyInteger },
	{ "UIScrollsToTop", "scrollsToTop", UINibKeyBool },
	{ "UIContentInset", "contentInset", UINibKeyInsets },
	{ "UIContentSize", "contentSize", UINibKeySize },
	{ "UIScrollViewContentInsetAdjustmentBehavior", "contentInsetAdjustmentBehavior", UINibKeyInteger },
};

static const UINibKeyMapping pageControlKeys[] = {
	{ "UINumberOfPages", "numberOfPages", UINibKeyInteger },
	{ "UICurrentPage", "currentPage", UINibKeyInteger },
	{ "UIHidesForSinglePage", "hidesForSinglePage", UINibKeyBool },
	{ "UIDefersCurrentPageDisplay", "defersCurrentPageDisplay", UINibKeyBool },
	{ "UIPageIndicatorTintColor", "pageIndicatorTintColor", UINibKeyObject },
	{ "UICurrentPageIndicatorTintColor", "currentPageIndicatorTintColor", UINibKeyObject },
	{ "UIBackgroundStyle", "backgroundStyle", UINibKeyInteger },
};

static const UINibKeyMapping datePickerKeys[] = {
	{ "UIDatePickerMode", "datePickerMode", UINibKeyInteger },
	{ "UIPickerStyle", "preferredDatePickerStyle", UINibKeyInteger },
	{ "UILocale", "locale", UINibKeyObject },
	{ "UITimeZone", "timeZone", UINibKeyObject },
	{ "UIMinimumDate", "minimumDate", UINibKeyObject },
	{ "UIMaximumDate", "maximumDate", UINibKeyObject },
	{ "UIDate", "date", UINibKeyObject },
	{ "UICountDownDuration", "countDownDuration", UINibKeyReal },
};

static const UINibKeyMapping pickerKeys[] = {
	{ "UIShowsSelectionIndicator", "showsSelectionIndicator", UINibKeyBool },
};

static const UINibKeyMapping searchBarKeys[] = {
	{ "UIText", "text", UINibKeyObject },
	{ "UIPlaceholder", "placeholder", UINibKeyObject },
	{ "UIPrompt", "prompt", UINibKeyObject },
	{ "UIShowsCancelButton", "showsCancelButton", UINibKeyBool },
	{ "UIShowsScopeBar", "showsScopeBar", UINibKeyBool },
	{ "UIShowsBookmarkButton", "showsBookmarkButton", UINibKeyBool },
	{ "UIShowsSearchResultsButton", "showsSearchResultsButton", UINibKeyBool },
	{ "UIScopeButtonTitles", "scopeButtonTitles", UINibKeyObject },
	{ "UISelectedScopeButtonIndex", "selectedScopeButtonIndex", UINibKeyInteger },
	{ "UISearchBarStyle", "searchBarStyle", UINibKeyInteger },
	{ "UIBarStyle", "barStyle", UINibKeyInteger },
	{ "UIBarTintColor", "barTintColor", UINibKeyObject },
};

static const UINibKeyMapping windowKeys[] = {
	{ "UIWindowLevel", "windowLevel", UINibKeyReal },
};

static const UINibKeyMapping tableKeys[] = {
	{ "UIRowHeight", "rowHeight", UINibKeyReal },
	{ "UISectionHeaderHeight", "sectionHeaderHeight", UINibKeyReal },
	{ "UISectionFooterHeight", "sectionFooterHeight", UINibKeyReal },
	{ "UIEstimatedRowHeight", "estimatedRowHeight", UINibKeyReal },
	{ "UIEstimatedSectionHeaderHeight", "estimatedSectionHeaderHeight", UINibKeyReal },
	{ "UIEstimatedSectionFooterHeight", "estimatedSectionFooterHeight", UINibKeyReal },
	{ "UISeparatorStyle", "separatorStyle", UINibKeyInteger },
	{ "UISeparatorColor", "separatorColor", UINibKeyObject },
	{ "UISeparatorInset", "separatorInset", UINibKeyInsets },
	{ "UIAllowsSelection", "allowsSelection", UINibKeyBool },
	{ "UIAllowsMultipleSelection", "allowsMultipleSelection", UINibKeyBool },
	{ "UIAllowsSelectionDuringEditing", "allowsSelectionDuringEditing", UINibKeyBool },
	{ "UIAllowsMultipleSelectionDuringEditing", "allowsMultipleSelectionDuringEditing", UINibKeyBool },
	{ "UISectionIndexMinimumDisplayRowCount", "sectionIndexMinimumDisplayRowCount", UINibKeyInteger },
	{ "UISectionHeaderTopPadding", "sectionHeaderTopPadding", UINibKeyReal },
	{ "UIFillerRowHeight", "fillerRowHeight", UINibKeyReal },
};

static const UINibKeyMapping cellKeys[] = {
	{ "UISelectionStyle", "selectionStyle", UINibKeyInteger },
	{ "UIAccessoryType", "accessoryType", UINibKeyInteger },
	{ "UIEditingAccessoryType", "editingAccessoryType", UINibKeyInteger },
	{ "UIIndentationLevel", "indentationLevel", UINibKeyInteger },
	{ "UIIndentationWidth", "indentationWidth", UINibKeyReal },
	{ "UIShowsReorderControl", "showsReorderControl", UINibKeyBool },
	{ "UIShouldIndentWhileEditing", "shouldIndentWhileEditing", UINibKeyBool },
	{ "UISeparatorInset", "separatorInset", UINibKeyInsets },
	{ "UIFocusStyle", "focusStyle", UINibKeyInteger },
};

static const UINibKeyMapping collectionKeys[] = {
	{ "UIAllowsSelection", "allowsSelection", UINibKeyBool },
	{ "UIAllowsMultipleSelection", "allowsMultipleSelection", UINibKeyBool },
	{ "UIPrefetchingEnabled", "prefetchingEnabled", UINibKeyBool },
	{ "UICollectionViewPrefetchingEnabled", "prefetchingEnabled", UINibKeyBool },
};

static const UINibKeyMapping flowLayoutKeys[] = {
	{ "UIInteritemSpacing", "minimumInteritemSpacing", UINibKeyReal },
	{ "UILineSpacing", "minimumLineSpacing", UINibKeyReal },
	{ "UIItemSize", "itemSize", UINibKeySize },
	{ "UIEstimatedItemSize", "estimatedItemSize", UINibKeySize },
	{ "UISectionInset", "sectionInset", UINibKeyInsets },
	{ "UIScrollDirection", "scrollDirection", UINibKeyInteger },
	{ "UIHeaderReferenceSize", "headerReferenceSize", UINibKeySize },
	{ "UIFooterReferenceSize", "footerReferenceSize", UINibKeySize },
	{ "UISectionHeadersPinToVisibleBounds", "sectionHeadersPinToVisibleBounds", UINibKeyBool },
	{ "UISectionFootersPinToVisibleBounds", "sectionFootersPinToVisibleBounds", UINibKeyBool },
};

static const UINibKeyMapping gestureKeys[] = {
	{ "UIGestureRecognizer.disabled", "enabled", UINibKeyInverseBool },
	{ "UIGestureRecognizer.cancelsTouchesInView", "cancelsTouchesInView", UINibKeyBool },
	{ "UIGestureRecognizer.delaysTouchesBegan", "delaysTouchesBegan", UINibKeyBool },
	{ "UIGestureRecognizer.delaysTouchesEnded", "delaysTouchesEnded", UINibKeyBool },
	{ "UIGestureRecognizer.requiresExclusiveTouchType", "requiresExclusiveTouchType", UINibKeyBool },
	{ "UIGestureRecognizer.name", "name", UINibKeyObject },
	{ "UILongPressGestureRecognizer.minimumPressDuration", "minimumPressDuration", UINibKeyReal },
	{ "UILongPressGestureRecognizer.allowableMovement", "allowableMovement", UINibKeyReal },
	{ "UIPanGestureRecognizer.minimumNumberOfTouches", "minimumNumberOfTouches", UINibKeyInteger },
	{ "UIPanGestureRecognizer.maximumNumberOfTouches", "maximumNumberOfTouches", UINibKeyInteger },
	{ "UIPanGestureRecognizer.allowedScrollTypesMask", "allowedScrollTypesMask", UINibKeyInteger },
	{ "UISwipeGestureRecognizer.numberOfTouchesRequired", "numberOfTouchesRequired", UINibKeyInteger },
	{ "UISwipeGestureRecognizer.direction", "direction", UINibKeyInteger },
	{ "UIScreenEdgePanGestureRecognizer.edges", "edges", UINibKeyInteger },
	{ "UITapGestureRecognizer.buttonMaskRequired", "buttonMaskRequired", UINibKeyInteger },
};

static const UINibKeyMapping barKeys[] = {
	{ "UIBarStyle", "barStyle", UINibKeyInteger },
	{ "UIBarTintColor", "barTintColor", UINibKeyObject },
	{ "UIItems", "items", UINibKeyObject },
	{ "UIDelegate", "delegate", UINibKeyObject },
	{ "UIStandardAppearance", "standardAppearance", UINibKeyObject },
	{ "UIScrollEdgeAppearance", "scrollEdgeAppearance", UINibKeyObject },
	{ "UICompactAppearance", "compactAppearance", UINibKeyObject },
	{ "UIPrefersLargeTitles", "prefersLargeTitles", UINibKeyBool },
	{ "UIBarPrefersLargeTitles", "prefersLargeTitles", UINibKeyBool },
	{ "UISelectedItem", "selectedItem", UINibKeyObject },
	{ "UIItemPositioning", "itemPositioning", UINibKeyInteger },
	{ "UIUnselectedItemTintColor", "unselectedItemTintColor", UINibKeyObject },
};

static const UINibKeyMapping barItemKeys[] = {
	{ "UITitle", "title", UINibKeyObject },
	{ "UIImage", "image", UINibKeyObject },
	{ "UILandscapeImagePhone", "landscapeImagePhone", UINibKeyObject },
	{ "UILargeContentSizeImage", "largeContentSizeImage", UINibKeyObject },
	{ "UITag", "tag", UINibKeyInteger },
	{ "UIWidth", "width", UINibKeyReal },
	{ "UICustomView", "customView", UINibKeyObject },
	{ "UIPossibleTitles", "possibleTitles", UINibKeyObject },
	{ "UITintColor", "tintColor", UINibKeyObject },
	{ "UISelectedImage", "selectedImage", UINibKeyObject },
	{ "UIBadgeValue", "badgeValue", UINibKeyObject },
	{ "UIBadgeColor", "badgeColor", UINibKeyObject },
	{ "UIMenu", "menu", UINibKeyObject },
	{ "UIHidesSharedBG", "hidesSharedBackground", UINibKeyBool },
};

static const UINibKeyMapping navigationItemKeys[] = {
	{ "UITitle", "title", UINibKeyObject },
	{ "UIPrompt", "prompt", UINibKeyObject },
	{ "UIBackBarButtonItem", "backBarButtonItem", UINibKeyObject },
	{ "UIBackButtonTitle", "backButtonTitle", UINibKeyObject },
	{ "UITitleView", "titleView", UINibKeyObject },
	{ "UILeftBarButtonItems", "leftBarButtonItems", UINibKeyObject },
	{ "UIRightBarButtonItems", "rightBarButtonItems", UINibKeyObject },
	{ "UIHidesBackButton", "hidesBackButton", UINibKeyBool },
	{ "UILeftItemsSupplementBackButton", "leftItemsSupplementBackButton", UINibKeyBool },
	{ "UILargeTitleDisplayMode", "largeTitleDisplayMode", UINibKeyInteger },
	{ "UIStandardAppearance", "standardAppearance", UINibKeyObject },
	{ "UIScrollEdgeAppearance", "scrollEdgeAppearance", UINibKeyObject },
	{ "UICompactAppearance", "compactAppearance", UINibKeyObject },
	{ "UINavigationItemStyle", "style", UINibKeyInteger },
};

static const UINibKeyMapping controllerKeys[] = {
	{ "UITitle", "title", UINibKeyObject },
	{ "UIModalPresentationStyle", "modalPresentationStyle", UINibKeyInteger },
	{ "UIModalTransitionStyle", "modalTransitionStyle", UINibKeyInteger },
	{ "UIDefinesPresentationContext", "definesPresentationContext", UINibKeyBool },
	{ "UIProvidesPresentationContextTransitionStyle", "providesPresentationContextTransitionStyle", UINibKeyBool },
	{ "UIModalInPresentation", "modalInPresentation", UINibKeyBool },
	{ "UIPreferredContentSize", "preferredContentSize", UINibKeySize },
	{ "UIContentSizeForViewInPopover", "preferredContentSize", UINibKeySize },
	{ "UIHidesBottomBarWhenPushed", "hidesBottomBarWhenPushed", UINibKeyBool },
	{ "UIToolbarItems", "toolbarItems", UINibKeyObject },
	{ "UIRestorationIdentifier", "restorationIdentifier", UINibKeyObject },
	{ "UIEdgesForExtendedLayout", "edgesForExtendedLayout", UINibKeyInteger },
	{ "UIExtendedLayoutIncludesOpaqueBars", "extendedLayoutIncludesOpaqueBars", UINibKeyBool },
};

static const UINibKeyMapping splitKeys[] = {
	{ "UISplitViewControllerPreferredDisplayMode", "preferredDisplayMode", UINibKeyInteger },
	{ "UISplitViewControllerPreferredSplitBehavior", "preferredSplitBehavior", UINibKeyInteger },
	{ "UISplitViewControllerPrimaryEdge", "primaryEdge", UINibKeyInteger },
	{ "UISplitViewControllerPresentsWithGesture", "presentsWithGesture", UINibKeyBool },
	{ "UISplitViewControllerShowsSecondaryOnlyButton", "showsSecondaryOnlyButton", UINibKeyBool },
	{ "UISplitViewControllerPreferredPrimaryColumnWidthFraction", "preferredPrimaryColumnWidthFraction", UINibKeyReal },
};

#pragma mark - Views

static BOOL isDiscardedArchiveView(id object);

/* The frame an archived view had, from its bounds and centre. */
static CGRect archivedFrame(NSCoder *coder)
{
	CGRect bounds = [coder decodeCGRectForKey:@"UIBounds"];
	CGPoint center = [coder decodeCGPointForKey:@"UICenter"];
	return CGRectMake(center.x - bounds.size.width / 2, center.y - bounds.size.height / 2,
	                  bounds.size.width, bounds.size.height);
}

static void decodePriorities(UIView *view, NSCoder *coder, NSString *key, BOOL hugging)
{
	NSString *pair = [coder decodeObjectForKey:key];
	if (![pair isKindOfClass:[NSString class]])
		return;
	CGSize priorities = CGSizeFromString(pair);
	SEL setter = hugging ? @selector(setContentHuggingPriority:forAxis:)
	                     : @selector(setContentCompressionResistancePriority:forAxis:);
	if (![view respondsToSelector:setter])
		return;
	((void (*)(id, SEL, float, NSInteger))objc_msgSend)(view, setter, (float)priorities.width, 0);
	((void (*)(id, SEL, float, NSInteger))objc_msgSend)(view, setter, (float)priorities.height, 1);
}

void UINibDecodeView(UIView *view, NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return;
	if ([coder containsValueForKey:@"UIBounds"])
		[view setBounds:[coder decodeCGRectForKey:@"UIBounds"]];
	if ([coder containsValueForKey:@"UICenter"])
		[view setCenter:[coder decodeCGPointForKey:@"UICenter"]];
	/* Opaque is archived only when YES. */
	[view setOpaque:[coder decodeBoolForKey:@"UIOpaque"]];
	decodeMappings(view, coder, viewKeys, COUNT(viewKeys));
	if ([coder containsValueForKey:@"UITransform"])
		[view setTransform:[coder decodeCGAffineTransformForKey:@"UITransform"]];

	for (UIView *subview in [coder decodeObjectForKey:@"UISubviews"])
		if ([subview isKindOfClass:[UIView class]] && !isDiscardedArchiveView(subview) && [subview superview] != view)
			[view addSubview:subview];

	if ([coder decodeBoolForKey:@"UIViewDoesNotTranslateAutoresizingMaskIntoConstraints"])
		[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	decodePriorities(view, coder, @"UIViewContentHuggingPriority", YES);
	decodePriorities(view, coder, @"UIViewContentCompressionResistancePriority", NO);
	for (UILayoutGuide *guide in [coder decodeObjectForKey:@"UIViewLayoutGuides"])
		if ([guide isKindOfClass:[UILayoutGuide class]] && [guide owningView] != view)
			[view addLayoutGuide:guide];
	NSArray *constraints = [coder decodeObjectForKey:@"UIViewAutolayoutConstraints"];
	if ([constraints isKindOfClass:[NSArray class]] && [constraints count] > 0)
		[view addConstraints:constraints];
	for (UIGestureRecognizer *recognizer in [coder decodeObjectForKey:@"UIGestureRecognizers"])
		if ([recognizer isKindOfClass:[UIGestureRecognizer class]])
			[view addGestureRecognizer:recognizer];

	if ([view isKindOfClass:[UICollectionReusableView class]] && [coder containsValueForKey:@"UIReuseIdentifier"] &&
	    [view respondsToSelector:@selector(set_reuseIdentifier:)])
		[view performSelector:@selector(set_reuseIdentifier:) withObject:[coder decodeObjectForKey:@"UIReuseIdentifier"]];
}

void UINibEncodeView(UIView *view, NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return;
	[coder encodeCGRect:[view bounds] forKey:@"UIBounds"];
	[coder encodeCGPoint:[view center] forKey:@"UICenter"];
	if ([view isOpaque])
		[coder encodeBool:YES forKey:@"UIOpaque"];
	encodeMappings(view, coder, viewKeys, COUNT(viewKeys));
	if ([[view subviews] count] > 0)
		[coder encodeObject:[view subviews] forKey:@"UISubviews"];
	if (![view translatesAutoresizingMaskIntoConstraints])
		[coder encodeBool:YES forKey:@"UIViewDoesNotTranslateAutoresizingMaskIntoConstraints"];
	if ([[view constraints] count] > 0)
		[coder encodeObject:[view constraints] forKey:@"UIViewAutolayoutConstraints"];

	/* The class's own values. */
	static const struct { const char *cls; const UINibKeyMapping *keys; size_t count; } classes[] = {
		{ "UIControl", controlKeys, COUNT(controlKeys) },
		{ "UILabel", labelKeys, COUNT(labelKeys) },
		{ "UISwitch", switchKeys, COUNT(switchKeys) },
		{ "UISlider", sliderKeys, COUNT(sliderKeys) },
		{ "UIStepper", stepperKeys, COUNT(stepperKeys) },
		{ "UISegmentedControl", segmentedKeys, COUNT(segmentedKeys) },
		{ "UITextField", textFieldKeys, COUNT(textFieldKeys) },
		{ "UITextView", textViewKeys, COUNT(textViewKeys) },
		{ "UIProgressView", progressKeys, COUNT(progressKeys) },
		{ "UIActivityIndicatorView", activityKeys, COUNT(activityKeys) },
		{ "UIStackView", stackKeys, COUNT(stackKeys) },
		{ "UIScrollView", scrollKeys, COUNT(scrollKeys) },
		{ "UIPageControl", pageControlKeys, COUNT(pageControlKeys) },
		{ "UIDatePicker", datePickerKeys, COUNT(datePickerKeys) },
		{ "UIPickerView", pickerKeys, COUNT(pickerKeys) },
		{ "UISearchBar", searchBarKeys, COUNT(searchBarKeys) },
		{ "UITableView", tableKeys, COUNT(tableKeys) },
		{ "UITableViewCell", cellKeys, COUNT(cellKeys) },
		{ "UICollectionView", collectionKeys, COUNT(collectionKeys) },
		{ "UINavigationBar", barKeys, COUNT(barKeys) },
		{ "UIToolbar", barKeys, COUNT(barKeys) },
		{ "UITabBar", barKeys, COUNT(barKeys) },
	};
	for (size_t i = 0; i < COUNT(classes); i++) {
		Class cls = objc_getClass(classes[i].cls);
		if (cls != Nil && [view isKindOfClass:cls])
			encodeMappings(view, coder, classes[i].keys, classes[i].count);
	}
	if ([view conformsToProtocol:@protocol(UITextInputTraits)])
		encodeMappings(view, coder, textTraitKeys, COUNT(textTraitKeys));
	if ([view isKindOfClass:[UIButton class]])
		[coder encodeInteger:[(UIButton *)view buttonType] forKey:@"UIButtonType"];
}

void UINibDecodeControl(UIControl *control, NSCoder *coder)
{
	decodeMappings(control, coder, controlKeys, COUNT(controlKeys));
}

/* The archived title, image and colours of one button state. */
@interface UINibButtonContent : NSObject <NSCoding>
@property (nonatomic, strong) NSString *title;
@property (nonatomic, strong) NSAttributedString *attributedTitle;
@property (nonatomic, strong) UIImage *image;
@property (nonatomic, strong) UIImage *backgroundImage;
@property (nonatomic, strong) UIColor *titleColor;
@property (nonatomic, strong) UIColor *shadowColor;
@end

@implementation UINibButtonContent
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_title = [coder decodeObjectForKey:@"UITitle"];
		_attributedTitle = [coder decodeObjectForKey:@"UIAttributedTitle"];
		_image = [coder decodeObjectForKey:@"UIImage"];
		_backgroundImage = [coder decodeObjectForKey:@"UIBackgroundImage"];
		_titleColor = [coder decodeObjectForKey:@"UITitleColor"];
		_shadowColor = [coder decodeObjectForKey:@"UIShadowColor"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_title forKey:@"UITitle"];
	[coder encodeObject:_attributedTitle forKey:@"UIAttributedTitle"];
	[coder encodeObject:_image forKey:@"UIImage"];
	[coder encodeObject:_backgroundImage forKey:@"UIBackgroundImage"];
	[coder encodeObject:_titleColor forKey:@"UITitleColor"];
	[coder encodeObject:_shadowColor forKey:@"UIShadowColor"];
}
@end

static void callStateSetter(id object, SEL selector, id value, UIControlState state)
{
	if (value != nil && [object respondsToSelector:selector])
		((void (*)(id, SEL, id, UIControlState))objc_msgSend)(object, selector, value, state);
}

void UINibDecodeButton(UIButton *button, NSCoder *coder)
{
	UINibDecodeControl(button, coder);
	NSDictionary *content = [coder decodeObjectForKey:@"UIButtonStatefulContent"];
	if ([content isKindOfClass:[NSDictionary class]]) {
		for (NSNumber *state in content) {
			UINibButtonContent *entry = content[state];
			if (![entry isKindOfClass:[UINibButtonContent class]])
				continue;
			UIControlState s = [state unsignedIntegerValue];
			callStateSetter(button, @selector(setTitle:forState:), entry.title, s);
			callStateSetter(button, @selector(setAttributedTitle:forState:), entry.attributedTitle, s);
			callStateSetter(button, @selector(setImage:forState:), entry.image, s);
			callStateSetter(button, @selector(setBackgroundImage:forState:), entry.backgroundImage, s);
			callStateSetter(button, @selector(setTitleColor:forState:), entry.titleColor, s);
			callStateSetter(button, @selector(setTitleShadowColor:forState:), entry.shadowColor, s);
		}
	}
	UIFont *font = [coder decodeObjectForKey:@"UIFont"];
	if (font != nil && [button respondsToSelector:@selector(titleLabel)])
		[[button titleLabel] setFont:font];
	static const UINibKeyMapping keys[] = {
		{ "UIButtonConfiguration", "configuration", UINibKeyObject },
		{ "UIContentEdgeInsets", "contentEdgeInsets", UINibKeyInsets },
		{ "UITitleEdgeInsets", "titleEdgeInsets", UINibKeyInsets },
		{ "UIImageEdgeInsets", "imageEdgeInsets", UINibKeyInsets },
		{ "UIAdjustsImageWhenHighlighted", "adjustsImageWhenHighlighted", UINibKeyBool },
		{ "UIAdjustsImageWhenDisabled", "adjustsImageWhenDisabled", UINibKeyBool },
		{ "UIShowsTouchWhenHighlighted", "showsTouchWhenHighlighted", UINibKeyBool },
		{ "UIPointerInteractionEnabled", "pointerInteractionEnabled", UINibKeyBool },
		{ "UIShowsMenuAsPrimaryAction", "showsMenuAsPrimaryAction", UINibKeyBool },
		{ "UIContextMenuIsEnabled", "contextMenuInteractionEnabled", UINibKeyBool },
		{ "UIContextMenuIsPrimary", "showsMenuAsPrimaryAction", UINibKeyBool },
		{ "UIButtonMenu", "menu", UINibKeyObject },
		{ "UIMenu", "menu", UINibKeyObject },
	};
	decodeMappings(button, coder, keys, COUNT(keys));
}

void UINibDecodeLabel(UILabel *label, NSCoder *coder)
{
	decodeMappings(label, coder, labelKeys, COUNT(labelKeys));
}

void UINibDecodeSwitch(UISwitch *control, NSCoder *coder)
{
	UINibDecodeControl(control, coder);
	decodeMappings(control, coder, switchKeys, COUNT(switchKeys));
}

void UINibDecodeSlider(UISlider *control, NSCoder *coder)
{
	UINibDecodeControl(control, coder);
	decodeMappings(control, coder, sliderKeys, COUNT(sliderKeys));
}

void UINibDecodeStepper(UIStepper *control, NSCoder *coder)
{
	UINibDecodeControl(control, coder);
	decodeMappings(control, coder, stepperKeys, COUNT(stepperKeys));
}

/* One archived segment: a title or an image, with its width and state. */
@interface UINibSegment : NSObject <NSCoding>
@property (nonatomic, strong) id info;
@property (nonatomic) CGFloat width;
@property (nonatomic) BOOL disabled;
@end

@implementation UINibSegment
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_info = [coder decodeObjectForKey:@"UISegmentInfo"];
		_width = [coder decodeDoubleForKey:@"UISegmentWidth"];
		_disabled = [coder containsValueForKey:@"UISegmentEnabled"] && ![coder decodeBoolForKey:@"UISegmentEnabled"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_info forKey:@"UISegmentInfo"];
	if (_width != 0)
		[coder encodeDouble:_width forKey:@"UISegmentWidth"];
}
@end

void UINibDecodeSegmentedControl(UISegmentedControl *control, NSCoder *coder)
{
	UINibDecodeControl(control, coder);
	NSArray *segments = [coder decodeObjectForKey:@"UISegments"];
	if ([segments isKindOfClass:[NSArray class]]) {
		[control removeAllSegments];
		NSUInteger index = 0;
		for (UINibSegment *segment in segments) {
			if (![segment isKindOfClass:[UINibSegment class]])
				continue;
			if ([segment.info isKindOfClass:[UIImage class]])
				[control insertSegmentWithImage:segment.info atIndex:index animated:NO];
			else
				[control insertSegmentWithTitle:[segment.info isKindOfClass:[NSString class]] ? segment.info : @""
				                        atIndex:index animated:NO];
			if (segment.width != 0)
				[control setWidth:segment.width forSegmentAtIndex:index];
			if (segment.disabled)
				[control setEnabled:NO forSegmentAtIndex:index];
			index++;
		}
	}
	decodeMappings(control, coder, segmentedKeys, COUNT(segmentedKeys));
	if ([coder containsValueForKey:@"UISelectedSegmentIndex"])
		[control setSelectedSegmentIndex:[coder decodeIntegerForKey:@"UISelectedSegmentIndex"]];
}

void UINibDecodeTextField(UITextField *field, NSCoder *coder)
{
	UINibDecodeControl(field, coder);
	decodeMappings(field, coder, textFieldKeys, COUNT(textFieldKeys));
	decodeMappings(field, coder, textTraitKeys, COUNT(textTraitKeys));
}

void UINibDecodeTextView(UITextView *view, NSCoder *coder)
{
	decodeMappings(view, coder, textViewKeys, COUNT(textViewKeys));
	decodeMappings(view, coder, textTraitKeys, COUNT(textTraitKeys));
}

void UINibDecodeProgressView(UIProgressView *view, NSCoder *coder)
{
	decodeMappings(view, coder, progressKeys, COUNT(progressKeys));
}

/* Archives carry the iOS 13 style ("-Modern": medium 100, large 101) next
 * to the older one. */
void UINibDecodeActivityIndicatorView(UIActivityIndicatorView *view, NSCoder *coder)
{
	if ([coder containsValueForKey:@"UIActivityIndicatorViewStyle-Modern"])
		[view setActivityIndicatorViewStyle:[coder decodeIntegerForKey:@"UIActivityIndicatorViewStyle-Modern"]];
	else if ([coder containsValueForKey:@"UIActivityIndicatorViewStyle"])
		[view setActivityIndicatorViewStyle:[coder decodeIntegerForKey:@"UIActivityIndicatorViewStyle"]];
	decodeMappings(view, coder, activityKeys, COUNT(activityKeys));
	if ([coder decodeBoolForKey:@"UIAnimating"])
		[view startAnimating];
}

void UINibDecodeStackView(UIStackView *view, NSCoder *coder)
{
	decodeMappings(view, coder, stackKeys, COUNT(stackKeys));
	for (UIView *arranged in [coder decodeObjectForKey:@"UIStackViewArrangedSubviews"])
		if ([arranged isKindOfClass:[UIView class]])
			[view addArrangedSubview:arranged];
}

void UINibDecodeScrollView(UIScrollView *view, NSCoder *coder)
{
	decodeMappings(view, coder, scrollKeys, COUNT(scrollKeys));
}

void UINibDecodePageControl(UIPageControl *control, NSCoder *coder)
{
	UINibDecodeControl(control, coder);
	decodeMappings(control, coder, pageControlKeys, COUNT(pageControlKeys));
}

void UINibDecodeDatePicker(UIDatePicker *picker, NSCoder *coder)
{
	UINibDecodeControl(picker, coder);
	decodeMappings(picker, coder, datePickerKeys, COUNT(datePickerKeys));
	/* Zero means the default interval of one minute. */
	NSInteger interval = [coder decodeIntegerForKey:@"UIMinuteInterval"];
	if (interval > 0)
		[picker setMinuteInterval:interval];
}

void UINibDecodePickerView(UIPickerView *picker, NSCoder *coder)
{
	decodeMappings(picker, coder, pickerKeys, COUNT(pickerKeys));
}

void UINibDecodeSearchBar(UISearchBar *bar, NSCoder *coder)
{
	decodeMappings(bar, coder, searchBarKeys, COUNT(searchBarKeys));
	decodeMappings(bar, coder, textTraitKeys, COUNT(textTraitKeys));
}

/* The archived content view's subviews move into the effect view's own
 * content view. */
void UINibDecodeVisualEffectView(UIVisualEffectView *view, NSCoder *coder)
{
	UIVisualEffect *effect = [coder decodeObjectForKey:@"UIVisualEffectViewEffect"];
	if ([effect isKindOfClass:[UIVisualEffect class]])
		[view setEffect:effect];
	UIView *archived = [coder decodeObjectForKey:@"UIVisualEffectViewContentView"];
	if ([archived isKindOfClass:[UIView class]] && archived != [view contentView]) {
		for (UIView *subview in [[archived subviews] copy])
			[[view contentView] addSubview:subview];
		[archived removeFromSuperview];
	}
}

void UINibDecodeWindow(UIWindow *window, NSCoder *coder)
{
	decodeMappings(window, coder, windowKeys, COUNT(windowKeys));
}

#pragma mark - Tables and collections

/* Registers the nibs of the prototype cells, each with the external objects
 * its placeholders stand for (the segue templates of the cell). */
static void registerPrototypes(id view, NSDictionary *nibs, NSDictionary *externals, SEL registration)
{
	if (![nibs isKindOfClass:[NSDictionary class]])
		return;
	for (NSString *identifier in nibs) {
		UINib *nib = nibs[identifier];
		if (![nib isKindOfClass:[UINib class]])
			continue;
		NSDictionary *objects = [externals isKindOfClass:[NSDictionary class]] ? externals[identifier] : nil;
		if ([objects isKindOfClass:[NSDictionary class]] && [objects count] > 0)
			UINibSetPrototypeExternalObjects(nib, objects);
		((void (*)(id, SEL, id, id))objc_msgSend)(view, registration, nib, identifier);
	}
}

void UINibDecodeTableView(UITableView *table, NSCoder *coder)
{
	decodeMappings(table, coder, tableKeys, COUNT(tableKeys));
	registerPrototypes(table, [coder decodeObjectForKey:@"UITableViewCellPrototypeNibs"],
	                   [coder decodeObjectForKey:@"UITableViewCellPrototypeNibExternalObjects"],
	                   @selector(registerNib:forCellReuseIdentifier:));
	registerPrototypes(table, [coder decodeObjectForKey:@"UITableViewHeaderFooterViewPrototypeNibs"],
	                   [coder decodeObjectForKey:@"UITableViewHeaderFooterViewPrototypeNibExternalObjects"],
	                   @selector(registerNib:forHeaderFooterViewReuseIdentifier:));
	UIView *header = [coder decodeObjectForKey:@"UITableHeaderView"];
	if ([header isKindOfClass:[UIView class]])
		[table setTableHeaderView:header];
	UIView *footer = [coder decodeObjectForKey:@"UITableFooterView"];
	if ([footer isKindOfClass:[UIView class]])
		[table setTableFooterView:footer];
}

UIView *UINibCellArchivedView(NSCoder *coder, NSString *key)
{
	id view = [coder decodeObjectForKey:key];
	return [view isKindOfClass:[UIView class]] ? view : nil;
}

void UINibDecodeTableViewCell(UITableViewCell *cell, NSCoder *coder)
{
	decodeMappings(cell, coder, cellKeys, COUNT(cellKeys));
	if ([coder containsValueForKey:@"UIBackgroundColor"])
		[cell setBackgroundColor:[coder decodeObjectForKey:@"UIBackgroundColor"]];
	UIView *background = UINibCellArchivedView(coder, @"UIBackgroundView");
	if (background != nil)
		[cell setBackgroundView:background];
	UIView *selected = UINibCellArchivedView(coder, @"UISelectedBackgroundView");
	if (selected != nil)
		[cell setSelectedBackgroundView:selected];
	UIView *accessory = UINibCellArchivedView(coder, @"UIAccessoryView");
	if (accessory != nil)
		[cell setAccessoryView:accessory];
}

void UINibDecodeCollectionView(UICollectionView *view, NSCoder *coder)
{
	UICollectionViewLayout *layout = [coder decodeObjectForKey:@"UICollectionLayout"];
	if ([layout isKindOfClass:[UICollectionViewLayout class]])
		[view setCollectionViewLayout:layout];
	decodeMappings(view, coder, collectionKeys, COUNT(collectionKeys));
	if ([coder containsValueForKey:@"UIAllowsUserInitiatedMultipleSelection"] && ![coder containsValueForKey:@"UIAllowsMultipleSelection"])
		; /* only the interaction policy; selection stays single unless archived */
	registerPrototypes(view, [coder decodeObjectForKey:@"UICollectionViewCellNibDict"],
	                   [coder decodeObjectForKey:@"UICollectionViewCellPrototypeNibExternalObjects"],
	                   @selector(registerNib:forCellWithReuseIdentifier:));
	UIView *background = [coder decodeObjectForKey:@"UIBackgroundView"];
	if ([background isKindOfClass:[UIView class]])
		[view setBackgroundView:background];
}

void UINibDecodeCollectionViewCell(UICollectionViewCell *cell, NSCoder *coder)
{
	if ([coder containsValueForKey:@"UIBackgroundColor"])
		[cell setBackgroundColor:[coder decodeObjectForKey:@"UIBackgroundColor"]];
	UIView *archived = UINibCellArchivedView(coder, @"UIContentView");
	if (archived != nil && archived != [cell contentView]) {
		for (UIView *subview in [[archived subviews] copy])
			[[cell contentView] addSubview:subview];
		/* Constraints between the subviews stay; those to the archived content
		 * view itself move to the cell's own. */
		for (NSLayoutConstraint *constraint in [[archived constraints] copy]) {
			id first = [constraint firstItem] == archived ? [cell contentView] : [constraint firstItem];
			id second = [constraint secondItem] == archived ? [cell contentView] : [constraint secondItem];
			NSLayoutConstraint *moved = [NSLayoutConstraint constraintWithItem:first attribute:[constraint firstAttribute]
			                                                         relatedBy:[constraint relation]
			                                                            toItem:second attribute:[constraint secondAttribute]
			                                                        multiplier:[constraint multiplier]
			                                                          constant:[constraint constant]];
			[moved setPriority:[constraint priority]];
			[moved setIdentifier:[constraint identifier]];
			[[cell contentView] addConstraint:moved];
		}
		[archived removeFromSuperview];
	}
	UIView *background = UINibCellArchivedView(coder, @"UIBackgroundView");
	if (background != nil)
		[cell setBackgroundView:background];
	UIView *selected = UINibCellArchivedView(coder, @"UISelectedBackgroundView");
	if (selected != nil)
		[cell setSelectedBackgroundView:selected];
}

void UINibDecodeFlowLayout(UICollectionViewFlowLayout *layout, NSCoder *coder)
{
	decodeMappings(layout, coder, flowLayoutKeys, COUNT(flowLayoutKeys));
}

#pragma mark - Gesture recognizers

/* The tap counting part of a tap or long-press recognizer. */
@interface UINibTapRecognizerValues : NSObject <NSCoding>
@property (nonatomic) NSInteger numberOfTapsRequired;
@property (nonatomic) NSInteger numberOfTouchesRequired;
@property (nonatomic) BOOL hasTaps, hasTouches;
@end

@implementation UINibTapRecognizerValues
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_hasTaps = [coder containsValueForKey:@"UITapRecognizer.numberOfTapsRequired"];
		_numberOfTapsRequired = [coder decodeIntegerForKey:@"UITapRecognizer.numberOfTapsRequired"];
		_hasTouches = [coder containsValueForKey:@"UITapRecognizer.numberOfTouchesRequired"];
		_numberOfTouchesRequired = [coder decodeIntegerForKey:@"UITapRecognizer.numberOfTouchesRequired"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_numberOfTapsRequired forKey:@"UITapRecognizer.numberOfTapsRequired"];
	[coder encodeInteger:_numberOfTouchesRequired forKey:@"UITapRecognizer.numberOfTouchesRequired"];
}
@end

void UINibDecodeGestureRecognizer(UIGestureRecognizer *recognizer, NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return;
	decodeMappings(recognizer, coder, gestureKeys, COUNT(gestureKeys));
	/* The recognizer's tap counter, under the recognizer's own class name. */
	for (NSString *key in @[ @"UITapGestureRecognizer._imp", @"UILongPressGestureRecognizer._imp" ]) {
		UINibTapRecognizerValues *values = [coder decodeObjectForKey:key];
		if (![values isKindOfClass:[UINibTapRecognizerValues class]])
			continue;
		/* A long press counts taps before the press; zero is its default. */
		if (values.hasTaps && [recognizer respondsToSelector:@selector(setNumberOfTapsRequired:)])
			setNumber(recognizer, @selector(setNumberOfTapsRequired:), 0, values.numberOfTapsRequired, NO);
		if (values.hasTouches && [recognizer respondsToSelector:@selector(setNumberOfTouchesRequired:)])
			setNumber(recognizer, @selector(setNumberOfTouchesRequired:), 0, values.numberOfTouchesRequired, NO);
	}
}

#pragma mark - Layout guides

UILayoutGuide *UINibSystemLayoutGuideReplacement(NSCoder *coder)
{
	if (![coder allowsKeyedCoding])
		return nil;
	NSString *identifier = [coder decodeObjectForKey:@"UILayoutGuideIdentifier"];
	if (![identifier isKindOfClass:[NSString class]])
		return nil;
	BOOL safeArea = [identifier isEqualToString:@"UIViewSafeAreaLayoutGuide"];
	BOOL margins = [identifier isEqualToString:@"UIViewLayoutMarginsGuide"];
	BOOL content = [identifier isEqualToString:@"UIScrollView-contentLayoutGuide"];
	BOOL frame = [identifier isEqualToString:@"UIScrollView-frameLayoutGuide"];
	if (!safeArea && !margins && !content && !frame)
		return nil;
	UIView *owner = [coder decodeObjectForKey:@"UILayoutGuideOwningView"];
	if (![owner isKindOfClass:[UIView class]])
		return nil;
	if (content || frame) {
		if (![owner isKindOfClass:[UIScrollView class]])
			return nil;
		return content ? [(UIScrollView *)owner contentLayoutGuide] : [(UIScrollView *)owner frameLayoutGuide];
	}
	return safeArea ? [owner safeAreaLayoutGuide] : [owner layoutMarginsGuide];
}

#pragma mark - Controllers

void UIViewControllerDecodeNibValuesCommon(UIViewController *controller, NSCoder *coder)
{
	decodeMappings(controller, coder, controllerKeys, COUNT(controllerKeys));
	id item = [coder decodeObjectForKey:@"UINavigationItem"];
	if (item != nil && [controller respondsToSelector:@selector(_setNavigationItem:)])
		[controller performSelector:@selector(_setNavigationItem:) withObject:item];
	else if ([item isKindOfClass:[UINavigationItem class]])
		UINibCopyNavigationItem(item, [controller navigationItem]);
	id tabItem = [coder decodeObjectForKey:@"UITabBarItem"];
	if (tabItem != nil && [controller respondsToSelector:@selector(setTabBarItem:)])
		[controller performSelector:@selector(setTabBarItem:) withObject:tabItem];
}

void UIViewControllerEncodeNibValuesCommon(UIViewController *controller, NSCoder *coder)
{
	encodeMappings(controller, coder, controllerKeys, COUNT(controllerKeys));
}

void UINibDecodeTableViewController(UITableViewController *controller, NSCoder *coder)
{
	if ([coder containsValueForKey:@"UIClearsSelectionOnViewWillAppear"])
		[controller setClearsSelectionOnViewWillAppear:[coder decodeBoolForKey:@"UIClearsSelectionOnViewWillAppear"]];
}

void UINibDecodeCollectionViewController(UICollectionViewController *controller, NSCoder *coder)
{
	static const UINibKeyMapping keys[] = {
		{ "UIClearsSelectionOnViewWillAppear", "clearsSelectionOnViewWillAppear", UINibKeyBool },
		{ "UIInstallsStandardGestureForInteractiveMovement", "installsStandardGestureForInteractiveMovement", UINibKeyBool },
	};
	decodeMappings(controller, coder, keys, COUNT(keys));
}

static NSArray *archivedControllers(NSCoder *coder, NSString *key)
{
	NSMutableArray *result = [NSMutableArray array];
	for (id controller in [coder decodeObjectForKey:key])
		if ([controller isKindOfClass:[UIViewController class]])
			[result addObject:controller];
	return result;
}

void UINibDecodeNavigationController(UINavigationController *controller, NSCoder *coder)
{
	NSArray *controllers = archivedControllers(coder, @"UIViewControllers");
	if ([controllers count] > 0)
		[controller setViewControllers:controllers animated:NO];
	/* The archived bar's settings move to the controller's own bar. */
	UINavigationBar *archivedBar = [coder decodeObjectForKey:@"UINavigationBar"];
	if ([archivedBar isKindOfClass:[UINavigationBar class]]) {
		UINavigationBar *bar = [controller navigationBar];
		for (NSString *key in @[ @"barStyle", @"barTintColor", @"tintColor", @"prefersLargeTitles", @"translucent",
		                         @"standardAppearance", @"scrollEdgeAppearance", @"compactAppearance" ]) {
			if (![archivedBar respondsToSelector:NSSelectorFromString(key)] || ![bar respondsToSelector:setterFor([key UTF8String])])
				continue;
			id value = [archivedBar valueForKey:key];
			if (value != nil)
				[bar setValue:value forKey:key];
		}
	}
	if ([coder containsValueForKey:@"UINavigationBarHidden"])
		[controller setNavigationBarHidden:[coder decodeBoolForKey:@"UINavigationBarHidden"]];
	if ([coder containsValueForKey:@"UIToolbarShown"])
		[controller setToolbarHidden:![coder decodeBoolForKey:@"UIToolbarShown"]];
}

@interface UITabBarController (UINibDecoding)
- (void)_setTabControllers:(NSArray<UIViewController *> *)controllers;
@end

void UINibDecodeTabBarController(UITabBarController *controller, NSCoder *coder)
{
	/* The archived bar is the controller's bar: Interface Builder can give it
	 * a class of the program's own. */
	UITabBar *bar = [coder decodeObjectForKey:@"UITabBar"];
	if ([bar isKindOfClass:[UITabBar class]])
		[controller setValue:bar forKey:@"tabBar"];
	NSArray *controllers = archivedControllers(coder, @"UIViewControllers");
	if ([controllers count] > 0)
		[controller _setTabControllers:controllers];
	if ([coder containsValueForKey:@"UISelectedIndex"])
		[controller setSelectedIndex:[coder decodeIntegerForKey:@"UISelectedIndex"]];
}

/* A split view controller archives its columns as its children: primary
 * first, then secondary. */
void UINibDecodeSplitViewController(UISplitViewController *controller, NSCoder *coder)
{
	NSArray *controllers = archivedControllers(coder, @"UIViewControllers");
	if ([controllers count] == 0)
		controllers = archivedControllers(coder, @"UIChildViewControllers");
	if ([controllers count] > 0)
		[controller setViewControllers:controllers];
	decodeMappings(controller, coder, splitKeys, COUNT(splitKeys));
}

void UINibDecodePageViewController(UIPageViewController *controller, NSCoder *coder)
{
	(void)controller;
	(void)coder;
}

#pragma mark - Bar items

static void decodeBarItem(id item, NSCoder *coder)
{
	decodeMappings(item, coder, barItemKeys, COUNT(barItemKeys));
	/* Enabled is archived only when YES. */
	if ([item respondsToSelector:@selector(setEnabled:)])
		setNumber(item, @selector(setEnabled:), 0, [coder decodeBoolForKey:@"UIEnabled"], NO);
	/* Archives number the plain style 1 (the old bordered style); done is 2. */
	if ([coder containsValueForKey:@"UIStyle"] && [item respondsToSelector:@selector(setStyle:)]) {
		NSInteger style = [coder decodeIntegerForKey:@"UIStyle"];
		setNumber(item, @selector(setStyle:), 0, style == 2 ? UIBarButtonItemStyleDone : UIBarButtonItemStylePlain, NO);
	}
}

@implementation UIBarItem (UINibCoding)
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init]))
		decodeBarItem(self, coder);
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeMappings(self, coder, barItemKeys, COUNT(barItemKeys));
}
@end

@implementation UIBarButtonItemGroup (UINibCoding)
- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithBarButtonItems:[coder decodeObjectForKey:@"UIBarButtonItems"] ?: @[]
	                 representativeItem:[coder decodeObjectForKey:@"UIRepresentativeItem"]];
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[self barButtonItems] forKey:@"UIBarButtonItems"];
	[coder encodeObject:[self representativeItem] forKey:@"UIRepresentativeItem"];
}
@end

@implementation UIBarButtonItem (UINibCoding)
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ([coder decodeBoolForKey:@"UIIsSystemItem"])
		self = [self initWithBarButtonSystemItem:[coder decodeIntegerForKey:@"UISystemItem"] target:nil action:NULL];
	else
		self = [self init];
	if (self != nil)
		decodeBarItem(self, coder);
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeMappings(self, coder, barItemKeys, COUNT(barItemKeys));
	if ([self isEnabled])
		[coder encodeBool:YES forKey:@"UIEnabled"];
	[coder encodeInteger:[self style] == UIBarButtonItemStyleDone ? 2 : 1 forKey:@"UIStyle"];
}
@end

@implementation UITabBarItem (UINibCoding)
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ([coder containsValueForKey:@"UISystemItem"])
		self = [self initWithTabBarSystemItem:[coder decodeIntegerForKey:@"UISystemItem"]
		                                  tag:[coder decodeIntegerForKey:@"UITag"]];
	else
		self = [self init];
	if (self != nil)
		decodeBarItem(self, coder);
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeMappings(self, coder, barItemKeys, COUNT(barItemKeys));
	if ([self isEnabled])
		[coder encodeBool:YES forKey:@"UIEnabled"];
}
@end

@implementation UINavigationItem (UINibCoding)
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self initWithTitle:@""]) != nil) {
		[self setTitle:nil];
		decodeMappings(self, coder, navigationItemKeys, COUNT(navigationItemKeys));
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeMappings(self, coder, navigationItemKeys, COUNT(navigationItemKeys));
}
@end

void UINibCopyNavigationItem(UINavigationItem *from, UINavigationItem *to)
{
	if (from == nil || to == nil || from == to)
		return;
	[to setTitle:[from title]];
	[to setPrompt:[from prompt]];
	[to setBackBarButtonItem:[from backBarButtonItem]];
	[to setLeftBarButtonItems:[from leftBarButtonItems]];
	[to setRightBarButtonItems:[from rightBarButtonItems]];
	[to setTitleView:[from titleView]];
	[to setHidesBackButton:[from hidesBackButton]];
	if ([to respondsToSelector:@selector(setLargeTitleDisplayMode:)])
		[to setLargeTitleDisplayMode:[from largeTitleDisplayMode]];
}

#pragma mark - Views without an initWithCoder: of their own

/* The class's own initializer, with the archived frame; then the view's
 * archived values. */
#define VIEW_CODING(cls, ...)                                               \
	@implementation cls (UINibCoding)                                       \
	-(instancetype)initWithCoder : (NSCoder *)coder                         \
	{                                                                       \
		if ((self = [self initWithFrame:archivedFrame(coder)]) != nil) {    \
			UINibDecodeView(self, coder);                                   \
			__VA_ARGS__;                                                    \
		}                                                                   \
		return self;                                                        \
	}                                                                       \
	-(void)encodeWithCoder : (NSCoder *)coder                               \
	{                                                                       \
		UINibEncodeView(self, coder);                                       \
	}                                                                       \
	@end

VIEW_CODING(UIImageView, {
	static const UINibKeyMapping keys[] = {
		{ "UIImage", "image", UINibKeyObject },
		{ "UIHighlightedImage", "highlightedImage", UINibKeyObject },
		{ "UIHighlighted", "highlighted", UINibKeyBool },
		{ "UIPreferredSymbolConfiguration", "preferredSymbolConfiguration", UINibKeyObject },
	};
	decodeMappings(self, coder, keys, COUNT(keys));
})

/* The bars set up their parts in initWithFrame:, so an archived bar is made
 * with it rather than with UIView's initWithCoder:. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
VIEW_CODING(UINavigationBar, {
	decodeMappings(self, coder, barKeys, COUNT(barKeys));
	/* Translucence 2 is "not translucent". */
	if ([coder containsValueForKey:@"UIBarTranslucence"] && [self respondsToSelector:@selector(setTranslucent:)])
		setNumber(self, @selector(setTranslucent:), 0, [coder decodeIntegerForKey:@"UIBarTranslucence"] != 2, NO);
})

VIEW_CODING(UIToolbar, {
	decodeMappings(self, coder, barKeys, COUNT(barKeys));
	if ([coder containsValueForKey:@"UIBarTranslucence"] && [self respondsToSelector:@selector(setTranslucent:)])
		setNumber(self, @selector(setTranslucent:), 0, [coder decodeIntegerForKey:@"UIBarTranslucence"] != 2, NO);
})

VIEW_CODING(UITabBar, {
	decodeMappings(self, coder, barKeys, COUNT(barKeys));
	if ([coder containsValueForKey:@"UIBarTranslucence"] && [self respondsToSelector:@selector(setTranslucent:)])
		setNumber(self, @selector(setTranslucent:), 0, [coder decodeIntegerForKey:@"UIBarTranslucence"] != 2, NO);
})
#pragma clang diagnostic pop


#pragma mark - Gesture recognizers without an initWithCoder: of their own

#define GESTURE_CODING(cls)                                                  \
	@implementation cls (UINibCoding)                                        \
	-(instancetype)initWithCoder : (NSCoder *)coder                          \
	{                                                                        \
		if ((self = [super initWithCoder:coder]) != nil)                     \
			UINibDecodeGestureRecognizer(self, coder);                       \
		return self;                                                         \
	}                                                                        \
	@end

GESTURE_CODING(UITapGestureRecognizer)
GESTURE_CODING(UILongPressGestureRecognizer)
GESTURE_CODING(UIPanGestureRecognizer)
GESTURE_CODING(UISwipeGestureRecognizer)
GESTURE_CODING(UIPinchGestureRecognizer)
GESTURE_CODING(UIRotationGestureRecognizer)
GESTURE_CODING(UIHoverGestureRecognizer)
GESTURE_CODING(UIScreenEdgePanGestureRecognizer)

#pragma mark - Colours, effects and images

/* Gray and alpha, or RGB and alpha: the count of the components. */
static int decodeComponents(NSCoder *coder, CGFloat c[4])
{
	NSInteger count = [coder decodeIntegerForKey:@"UIColorComponentCount"];
	CGFloat alpha = [coder containsValueForKey:@"UIAlpha"] ? [coder decodeDoubleForKey:@"UIAlpha"] : 1;
	if (count == 2 || ([coder containsValueForKey:@"UIWhite"] && ![coder containsValueForKey:@"UIRed"])) {
		c[0] = [coder decodeDoubleForKey:@"UIWhite"];
		c[1] = alpha;
		return 2;
	}
	/* The "-Double" keys keep the precision the float ones lose. */
	c[0] = [coder containsValueForKey:@"UIRed-Double"] ? [coder decodeDoubleForKey:@"UIRed-Double"] : [coder decodeDoubleForKey:@"UIRed"];
	c[1] = [coder containsValueForKey:@"UIGreen-Double"] ? [coder decodeDoubleForKey:@"UIGreen-Double"] : [coder decodeDoubleForKey:@"UIGreen"];
	c[2] = [coder containsValueForKey:@"UIBlue-Double"] ? [coder decodeDoubleForKey:@"UIBlue-Double"] : [coder decodeDoubleForKey:@"UIBlue"];
	c[3] = [coder containsValueForKey:@"UIAlpha-Double"] ? [coder decodeDoubleForKey:@"UIAlpha-Double"] : alpha;
	return 4;
}

@interface UIColor (DarlingSystemColorNames)
+ (UIColor *)_darlingSystemColorNamed:(NSString *)name;
@end

@implementation UIColor (UINibCoding)
+ (BOOL)supportsSecureCoding { return YES; }

/* A named system colour decodes as that colour (dynamic where UIKit's is); a
 * colour of an asset catalog as the catalog's colour (from the nib's bundle,
 * or the main bundle's); otherwise from its archived components, which
 * Interface Builder stores with both as a fallback. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *catalogName = [coder decodeObjectOfClass:[NSString class] forKey:@"UIDynamicCatalogName"];
	if ([catalogName isKindOfClass:[NSString class]]) {
		NSBundle *bundle = [coder decodeBoolForKey:@"UIDynamicCatalogUseNibBundle"]
			? [UINibInstantiationContext current].bundle : nil;
		UIColor *color = [UIColor colorNamed:catalogName inBundle:bundle ?: [NSBundle mainBundle]
		       compatibleWithTraitCollection:nil];
		if (color != nil)
			return color;
	}
	NSString *systemName = [coder decodeObjectOfClass:[NSString class] forKey:@"UISystemColorName"];
	if ([systemName isKindOfClass:[NSString class]]) {
		UIColor *color = [UIColor _darlingSystemColorNamed:systemName];
		if (color != nil)
			return color;
	}
	CGFloat c[4];
	int count = decodeComponents(coder, c);
	/* The dark half of a dynamic color; the components are the light one. */
	UIColor *dark = [coder decodeObjectOfClass:[UIColor class] forKey:@"DarlingDarkColor"];
	if (dark != nil && object_getClass(dark) == [UIColor class]) {
		UIColor *light = count == 2 ? [UIColor colorWithWhite:c[0] alpha:c[1]] : [UIColor colorWithRed:c[0] green:c[1] blue:c[2] alpha:c[3]];
		return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *traits) {
			return traits.userInterfaceStyle == UIUserInterfaceStyleDark ? dark : light;
		}];
	}
	/* On self: an application's subclass goes on with the result. */
	return count == 2 ? [self initWithWhite:c[0] alpha:c[1]] : [self initWithRed:c[0] green:c[1] blue:c[2] alpha:c[3]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	CGFloat r = 0, g = 0, b = 0, a = 0, w = 0;
	if ([self getWhite:&w alpha:&a]) {
		[coder encodeInteger:2 forKey:@"UIColorComponentCount"];
		[coder encodeDouble:w forKey:@"UIWhite"];
		[coder encodeDouble:a forKey:@"UIAlpha"];
	} else if ([self getRed:&r green:&g blue:&b alpha:&a]) {
		[coder encodeInteger:4 forKey:@"UIColorComponentCount"];
		[coder encodeDouble:r forKey:@"UIRed"];
		[coder encodeDouble:g forKey:@"UIGreen"];
		[coder encodeDouble:b forKey:@"UIBlue"];
		[coder encodeDouble:a forKey:@"UIAlpha"];
	}
}

@end

@implementation UIBlurEffect (UINibCoding)
/* The material style when there is one (iOS 13 styles), else the older. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSInteger style = [coder containsValueForKey:@"UIBlurEffectMaterialStyle"]
		? [coder decodeIntegerForKey:@"UIBlurEffectMaterialStyle"] : [coder decodeIntegerForKey:@"UIBlurEffectStyle"];
	return [UIBlurEffect effectWithStyle:style];
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

/* An image named in Interface Builder: a system symbol, or an image of the
 * nib's bundle (an asset catalog's or a file's). */
@interface UINibImageReference : NSObject <NSCoding>
@end

@implementation UINibImageReference
- (id)initWithCoder:(NSCoder *)coder
{
	NSString *symbol = [coder decodeObjectForKey:@"UISystemSymbolResourceName"];
	NSString *name = [coder decodeObjectForKey:@"UIResourceName"];
	UIImage *image = nil;
	if ([symbol isKindOfClass:[NSString class]] && [UIImage respondsToSelector:@selector(systemImageNamed:)])
		image = [UIImage systemImageNamed:symbol];
	if (image == nil && [name isKindOfClass:[NSString class]]) {
		NSBundle *bundle = [UINibInstantiationContext current].bundle ?: [NSBundle mainBundle];
		SEL inBundle = @selector(imageNamed:inBundle:compatibleWithTraitCollection:);
		if ([UIImage respondsToSelector:inBundle])
			image = ((id (*)(id, SEL, id, id, id))objc_msgSend)([UIImage class], inBundle, name, bundle, nil);
		if (image == nil)
			image = [UIImage imageNamed:name];
	}
	id configuration = [coder decodeObjectForKey:@"UISymbolImageConfiguration"];
	if (image != nil && configuration != nil && [image respondsToSelector:@selector(imageWithConfiguration:)])
		image = [image imageWithConfiguration:configuration];
	return (id)image;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

/* A font archived by name and size, or as the system font with traits, or
 * by text style. */
@interface UINibFontReference : NSObject <NSCoding>
@end

@implementation UINibFontReference
- (id)initWithCoder:(NSCoder *)coder
{
	CGFloat size = [coder decodeDoubleForKey:@"UIFontPointSize"];
	/* A dynamic text style set in Interface Builder, or the style a custom
	 * font scales with. */
	NSString *style = [coder decodeObjectForKey:@"UIIBTextStyle"]
		?: [coder decodeObjectForKey:@"UIFontTextStyleForScaling"];
	NSString *name = [coder decodeObjectForKey:@"UIFontName"];
	UIFont *font = nil;
	if ([style isKindOfClass:[NSString class]] && [UIFont respondsToSelector:@selector(preferredFontForTextStyle:)])
		font = [UIFont preferredFontForTextStyle:style];
	if (font == nil && [coder decodeBoolForKey:@"UISystemFont"]) {
		NSInteger traits = [coder decodeIntegerForKey:@"UIFontTraits"];
		/* Bold 2, italic 1 (UIFontDescriptorSymbolicTraits low bits). */
		if (traits & 2)
			font = [UIFont boldSystemFontOfSize:size];
		else if (traits & 1)
			font = [UIFont italicSystemFontOfSize:size];
		else
			font = [UIFont systemFontOfSize:size];
	}
	if (font == nil && [name isKindOfClass:[NSString class]])
		font = [UIFont fontWithName:name size:size];
	if (font == nil)
		font = [UIFont systemFontOfSize:size > 0 ? size : 17];
	return (id)font;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

#pragma mark - Archive views that UIKit makes itself

/* Views an archive holds that the owning view creates on its own (the
 * separator of a table cell, a cell's system background): decoded so the
 * archive reads, then left out of the view hierarchy. */
@interface UINibDiscardedView : UIView
@end

@implementation UINibDiscardedView
@end

static BOOL isDiscardedArchiveView(id object)
{
	return [object isKindOfClass:[UINibDiscardedView class]];
}

/* The objects with private class names in archives. */
void UINibRegisterViewArchiveClasses(NSCoder *coder)
{
	static const struct { const char *archived; const char *ours; } map[] = {
		{ "UIButtonContent", "UINibButtonContent" },
		{ "UISegment", "UINibSegment" },
		{ "UITapRecognizer", "UINibTapRecognizerValues" },
		{ "UIImageNibPlaceholder", "UINibImageReference" },
		{ "UIFont", "UINibFontReference" },
		{ "UITableViewCellContentView", "UIView" },
		{ "UICollectionViewCellContentView", "UIView" },
		{ "UITableViewLabel", "UILabel" },
		{ "_UIVisualEffectContentView", "UIView" },
		{ "_UITableViewCellSeparatorView", "UINibDiscardedView" },
		{ "_UISystemBackgroundView", "UINibDiscardedView" },
		{ "_UIScrollerImpContainerView", "UINibDiscardedView" },
		{ "UITableViewDataSource", "UINibStaticDataSource" },
		{ "UITableViewSection", "UINibStaticSection" },
		{ "UITableViewRow", "UINibStaticRow" },
		{ "UICustomObject", "UINibCustomObject" },
	};
	for (size_t i = 0; i < COUNT(map); i++) {
		Class cls = objc_getClass(map[i].ours);
		if (cls != Nil && [coder respondsToSelector:@selector(setClass:forClassName:)])
			[(id)coder setClass:cls forClassName:@(map[i].archived)];
	}
}
