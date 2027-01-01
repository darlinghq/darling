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

#import <Foundation/Foundation.h>

@interface NSString (AXAttributedString)
@property (nonatomic, readonly) BOOL isAXAttributedString;
@end

@interface AXAttributedString : NSMutableString {
	NSMutableAttributedString *_string;
}
+ (instancetype)axAttributedStringWithString:(NSString *)string;
- (instancetype)initWithString:(NSString *)string;
- (instancetype)initWithCFAttributedString:(CFAttributedStringRef)string;
- (void)setAttribute:(id)value forKey:(NSString *)key;
- (void)setAttribute:(id)value forKey:(NSString *)key withRange:(NSRange)range;
- (void)setAttributes:(NSDictionary *)attributes;
- (void)setAttributes:(NSDictionary *)attributes withRange:(NSRange)range;
- (void)removeAttributes:(id<NSFastEnumeration>)keys;
- (BOOL)hasAttribute:(NSString *)key;
- (id)attributeValueForKey:(NSString *)key;
- (NSDictionary *)attributesAtIndex:(NSUInteger)index effectiveRange:(NSRange *)range;
- (void)enumerateAttributesUsingBlock:(void (^)(NSDictionary *attributes, NSRange range, BOOL *stop))block;
- (NSDictionary *)coalescedAttributes;
- (void)appendAXAttributedString:(AXAttributedString *)string;
- (NSString *)string;
- (NSAttributedString *)attributedString;
- (CFAttributedStringRef)cfAttributedString;
@end


FOUNDATION_EXPORT NSString * const kAXXCAttributeAbsoluteValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeActiveKeyboard;
FOUNDATION_EXPORT NSString * const kAXXCAttributeApplication;
FOUNDATION_EXPORT NSString * const kAXXCAttributeApplicationOrientation;
FOUNDATION_EXPORT NSString * const kAXXCAttributeAutomationType;
FOUNDATION_EXPORT NSString * const kAXXCAttributeAvailableKeyplanes;
FOUNDATION_EXPORT NSString * const kAXXCAttributeBannerIsStickyAttribute;
FOUNDATION_EXPORT NSString * const kAXXCAttributeCallState;
FOUNDATION_EXPORT NSString * const kAXXCAttributeCenterPoint;
FOUNDATION_EXPORT NSString * const kAXXCAttributeChildren;
FOUNDATION_EXPORT NSString * const kAXXCAttributeChildrenCount;
FOUNDATION_EXPORT NSString * const kAXXCAttributeCustomActions;
FOUNDATION_EXPORT NSString * const kAXXCAttributeDatePickerComponentType;
FOUNDATION_EXPORT NSString * const kAXXCAttributeDatePickerPossibleValues;
FOUNDATION_EXPORT NSString * const kAXXCAttributeElementBaseType;
FOUNDATION_EXPORT NSString * const kAXXCAttributeElementType;
FOUNDATION_EXPORT NSString * const kAXXCAttributeFauxCollectionViewCellsDisabled;
FOUNDATION_EXPORT NSString * const kAXXCAttributeFocusedApplications;
FOUNDATION_EXPORT NSString * const kAXXCAttributeFrame;
FOUNDATION_EXPORT NSString * const kAXXCAttributeHasNativeFocus;
FOUNDATION_EXPORT NSString * const kAXXCAttributeHasVariantKeys;
FOUNDATION_EXPORT NSString * const kAXXCAttributeHeaderElements;
FOUNDATION_EXPORT NSString * const kAXXCAttributeHorizontalSizeClass;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIdentifier;
FOUNDATION_EXPORT NSString * const kAXXCAttributeInputIdentifier;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsAppSwitcherVisible;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsComboBox;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsElement;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsOpaqueElementProvider;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsRemoteElement;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsStarkElement;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsUserInteractionEnabled;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsValid;
FOUNDATION_EXPORT NSString * const kAXXCAttributeIsVisible;
FOUNDATION_EXPORT NSString * const kAXXCAttributeKeyboardKeyRepresentedString;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLabel;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLanguage;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLocalizationBundleID;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLocalizationBundlePath;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLocalizedStringKey;
FOUNDATION_EXPORT NSString * const kAXXCAttributeLocalizedStringTableName;
FOUNDATION_EXPORT NSString * const kAXXCAttributeMainWindow;
FOUNDATION_EXPORT NSString * const kAXXCAttributeMaxScrubberPosition;
FOUNDATION_EXPORT NSString * const kAXXCAttributeMaxValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeMinScrubberPosition;
FOUNDATION_EXPORT NSString * const kAXXCAttributeMinValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeOpaqueElementParent;
FOUNDATION_EXPORT NSString * const kAXXCAttributeParent;
FOUNDATION_EXPORT NSString * const kAXXCAttributePassiveEventListenMode;
FOUNDATION_EXPORT NSString * const kAXXCAttributePassiveEventListenModeEventDelay;
FOUNDATION_EXPORT NSString * const kAXXCAttributePath;
FOUNDATION_EXPORT NSString * const kAXXCAttributePickerType;
FOUNDATION_EXPORT NSString * const kAXXCAttributePictureInPictureWindow;
FOUNDATION_EXPORT NSString * const kAXXCAttributePlaceholderValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeResponderElement;
FOUNDATION_EXPORT NSString * const kAXXCAttributeRunningApplications;
FOUNDATION_EXPORT NSString * const kAXXCAttributeScrollStatus;
FOUNDATION_EXPORT NSString * const kAXXCAttributeSelectedTextRange;
FOUNDATION_EXPORT NSString * const kAXXCAttributeSideAppDivider;
FOUNDATION_EXPORT NSString * const kAXXCAttributeSystemAppApplication;
FOUNDATION_EXPORT NSString * const kAXXCAttributeSystemAutomationProperties;
FOUNDATION_EXPORT NSString * const kAXXCAttributeTraits;
FOUNDATION_EXPORT NSString * const kAXXCAttributeTruncatedValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeURL;
FOUNDATION_EXPORT NSString * const kAXXCAttributeUserTestingActions;
FOUNDATION_EXPORT NSString * const kAXXCAttributeUserTestingElements;
FOUNDATION_EXPORT NSString * const kAXXCAttributeUserTestingSnapshot;
FOUNDATION_EXPORT NSString * const kAXXCAttributeValidBackingElement;
FOUNDATION_EXPORT NSString * const kAXXCAttributeValue;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVariantKeys;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVerticalSizeClass;
FOUNDATION_EXPORT NSString * const kAXXCAttributeViewControllerClassName;
FOUNDATION_EXPORT NSString * const kAXXCAttributeViewControllerTitle;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisibleCells;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisibleFrame;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisibleHorizontalScrollArea;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisiblePoint;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisibleSections;
FOUNDATION_EXPORT NSString * const kAXXCAttributeVisibleVerticalScrollArea;
FOUNDATION_EXPORT NSString * const kAXXCAttributeWindowContextId;
FOUNDATION_EXPORT NSString * const kAXXCAttributeWindowDisplayId;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeApplicationForPosition;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeApplicationState;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeChildrenWithRange;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeContextIdForPoint;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeContextIdForPointWithDisplayId;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeConvertHostedViewFrame;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeConvertHostedViewPosition;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeConvertHostedViewPositionFromContext;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeConvertPositionToContext;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeKeyboardKeyForString;
FOUNDATION_EXPORT NSString * const kAXXCParameterizedAttributeUserTestingSnapshotParameterized;
FOUNDATION_EXPORT NSString * const UIAccessibilityTokenAnnouncementPriority;
FOUNDATION_EXPORT NSString * const UIAccessibilityTokenLowPitch;
// Stub: returns NULL; behaviour not established.
FOUNDATION_EXPORT void *AXAttributeForXCAttribute(void);
// The assistive program that is asking right now. 0: none.
FOUNDATION_EXPORT int AXRequestingClient(void);
