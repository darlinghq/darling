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

#import <AXRuntime/AXRuntime.h>

NSString * const kAXXCAttributeAbsoluteValue = @"kAXXCAttributeAbsoluteValue";
NSString * const kAXXCAttributeActiveKeyboard = @"kAXXCAttributeActiveKeyboard";
NSString * const kAXXCAttributeApplication = @"kAXXCAttributeApplication";
NSString * const kAXXCAttributeApplicationOrientation = @"kAXXCAttributeApplicationOrientation";
NSString * const kAXXCAttributeAutomationType = @"kAXXCAttributeAutomationType";
NSString * const kAXXCAttributeAvailableKeyplanes = @"kAXXCAttributeAvailableKeyplanes";
NSString * const kAXXCAttributeBannerIsStickyAttribute = @"kAXXCAttributeBannerIsStickyAttribute";
NSString * const kAXXCAttributeCallState = @"kAXXCAttributeCallState";
NSString * const kAXXCAttributeCenterPoint = @"kAXXCAttributeCenterPoint";
NSString * const kAXXCAttributeChildren = @"kAXXCAttributeChildren";
NSString * const kAXXCAttributeChildrenCount = @"kAXXCAttributeChildrenCount";
NSString * const kAXXCAttributeCustomActions = @"kAXXCAttributeCustomActions";
NSString * const kAXXCAttributeDatePickerComponentType = @"kAXXCAttributeDatePickerComponentType";
NSString * const kAXXCAttributeDatePickerPossibleValues = @"kAXXCAttributeDatePickerPossibleValues";
NSString * const kAXXCAttributeElementBaseType = @"kAXXCAttributeElementBaseType";
NSString * const kAXXCAttributeElementType = @"kAXXCAttributeElementType";
NSString * const kAXXCAttributeFauxCollectionViewCellsDisabled = @"kAXXCAttributeFauxCollectionViewCellsDisabled";
NSString * const kAXXCAttributeFocusedApplications = @"kAXXCAttributeFocusedApplications";
NSString * const kAXXCAttributeFrame = @"kAXXCAttributeFrame";
NSString * const kAXXCAttributeHasNativeFocus = @"kAXXCAttributeHasNativeFocus";
NSString * const kAXXCAttributeHasVariantKeys = @"kAXXCAttributeHasVariantKeys";
NSString * const kAXXCAttributeHeaderElements = @"kAXXCAttributeHeaderElements";
NSString * const kAXXCAttributeHorizontalSizeClass = @"kAXXCAttributeHorizontalSizeClass";
NSString * const kAXXCAttributeIdentifier = @"kAXXCAttributeIdentifier";
NSString * const kAXXCAttributeInputIdentifier = @"kAXXCAttributeInputIdentifier";
NSString * const kAXXCAttributeIsAppSwitcherVisible = @"kAXXCAttributeIsAppSwitcherVisible";
NSString * const kAXXCAttributeIsComboBox = @"kAXXCAttributeIsComboBox";
NSString * const kAXXCAttributeIsElement = @"kAXXCAttributeIsElement";
NSString * const kAXXCAttributeIsOpaqueElementProvider = @"kAXXCAttributeIsOpaqueElementProvider";
NSString * const kAXXCAttributeIsRemoteElement = @"kAXXCAttributeIsRemoteElement";
NSString * const kAXXCAttributeIsStarkElement = @"kAXXCAttributeIsStarkElement";
NSString * const kAXXCAttributeIsUserInteractionEnabled = @"kAXXCAttributeIsUserInteractionEnabled";
NSString * const kAXXCAttributeIsValid = @"kAXXCAttributeIsValid";
NSString * const kAXXCAttributeIsVisible = @"kAXXCAttributeIsVisible";
NSString * const kAXXCAttributeKeyboardKeyRepresentedString = @"kAXXCAttributeKeyboardKeyRepresentedString";
NSString * const kAXXCAttributeLabel = @"kAXXCAttributeLabel";
NSString * const kAXXCAttributeLanguage = @"kAXXCAttributeLanguage";
NSString * const kAXXCAttributeLocalizationBundleID = @"kAXXCAttributeLocalizationBundleID";
NSString * const kAXXCAttributeLocalizationBundlePath = @"kAXXCAttributeLocalizationBundlePath";
NSString * const kAXXCAttributeLocalizedStringKey = @"kAXXCAttributeLocalizedStringKey";
NSString * const kAXXCAttributeLocalizedStringTableName = @"kAXXCAttributeLocalizedStringTableName";
NSString * const kAXXCAttributeMainWindow = @"kAXXCAttributeMainWindow";
NSString * const kAXXCAttributeMaxScrubberPosition = @"kAXXCAttributeMaxScrubberPosition";
NSString * const kAXXCAttributeMaxValue = @"kAXXCAttributeMaxValue";
NSString * const kAXXCAttributeMinScrubberPosition = @"kAXXCAttributeMinScrubberPosition";
NSString * const kAXXCAttributeMinValue = @"kAXXCAttributeMinValue";
NSString * const kAXXCAttributeOpaqueElementParent = @"kAXXCAttributeOpaqueElementParent";
NSString * const kAXXCAttributeParent = @"kAXXCAttributeParent";
NSString * const kAXXCAttributePassiveEventListenMode = @"kAXXCAttributePassiveEventListenMode";
NSString * const kAXXCAttributePassiveEventListenModeEventDelay = @"kAXXCAttributePassiveEventListenModeEventDelay";
NSString * const kAXXCAttributePath = @"kAXXCAttributePath";
NSString * const kAXXCAttributePickerType = @"kAXXCAttributePickerType";
NSString * const kAXXCAttributePictureInPictureWindow = @"kAXXCAttributePictureInPictureWindow";
NSString * const kAXXCAttributePlaceholderValue = @"kAXXCAttributePlaceholderValue";
NSString * const kAXXCAttributeResponderElement = @"kAXXCAttributeResponderElement";
NSString * const kAXXCAttributeRunningApplications = @"kAXXCAttributeRunningApplications";
NSString * const kAXXCAttributeScrollStatus = @"kAXXCAttributeScrollStatus";
NSString * const kAXXCAttributeSelectedTextRange = @"kAXXCAttributeSelectedTextRange";
NSString * const kAXXCAttributeSideAppDivider = @"kAXXCAttributeSideAppDivider";
NSString * const kAXXCAttributeSystemAppApplication = @"kAXXCAttributeSystemAppApplication";
NSString * const kAXXCAttributeSystemAutomationProperties = @"kAXXCAttributeSystemAutomationProperties";
NSString * const kAXXCAttributeTraits = @"kAXXCAttributeTraits";
NSString * const kAXXCAttributeTruncatedValue = @"kAXXCAttributeTruncatedValue";
NSString * const kAXXCAttributeURL = @"kAXXCAttributeURL";
NSString * const kAXXCAttributeUserTestingActions = @"kAXXCAttributeUserTestingActions";
NSString * const kAXXCAttributeUserTestingElements = @"kAXXCAttributeUserTestingElements";
NSString * const kAXXCAttributeUserTestingSnapshot = @"kAXXCAttributeUserTestingSnapshot";
NSString * const kAXXCAttributeValidBackingElement = @"kAXXCAttributeValidBackingElement";
NSString * const kAXXCAttributeValue = @"kAXXCAttributeValue";
NSString * const kAXXCAttributeVariantKeys = @"kAXXCAttributeVariantKeys";
NSString * const kAXXCAttributeVerticalSizeClass = @"kAXXCAttributeVerticalSizeClass";
NSString * const kAXXCAttributeViewControllerClassName = @"kAXXCAttributeViewControllerClassName";
NSString * const kAXXCAttributeViewControllerTitle = @"kAXXCAttributeViewControllerTitle";
NSString * const kAXXCAttributeVisibleCells = @"kAXXCAttributeVisibleCells";
NSString * const kAXXCAttributeVisibleFrame = @"kAXXCAttributeVisibleFrame";
NSString * const kAXXCAttributeVisibleHorizontalScrollArea = @"kAXXCAttributeVisibleHorizontalScrollArea";
NSString * const kAXXCAttributeVisiblePoint = @"kAXXCAttributeVisiblePoint";
NSString * const kAXXCAttributeVisibleSections = @"kAXXCAttributeVisibleSections";
NSString * const kAXXCAttributeVisibleVerticalScrollArea = @"kAXXCAttributeVisibleVerticalScrollArea";
NSString * const kAXXCAttributeWindowContextId = @"kAXXCAttributeWindowContextId";
NSString * const kAXXCAttributeWindowDisplayId = @"kAXXCAttributeWindowDisplayId";
NSString * const kAXXCParameterizedAttributeApplicationForPosition = @"kAXXCParameterizedAttributeApplicationForPosition";
NSString * const kAXXCParameterizedAttributeApplicationState = @"kAXXCParameterizedAttributeApplicationState";
NSString * const kAXXCParameterizedAttributeChildrenWithRange = @"kAXXCParameterizedAttributeChildrenWithRange";
NSString * const kAXXCParameterizedAttributeContextIdForPoint = @"kAXXCParameterizedAttributeContextIdForPoint";
NSString * const kAXXCParameterizedAttributeContextIdForPointWithDisplayId = @"kAXXCParameterizedAttributeContextIdForPointWithDisplayId";
NSString * const kAXXCParameterizedAttributeConvertHostedViewFrame = @"kAXXCParameterizedAttributeConvertHostedViewFrame";
NSString * const kAXXCParameterizedAttributeConvertHostedViewPosition = @"kAXXCParameterizedAttributeConvertHostedViewPosition";
NSString * const kAXXCParameterizedAttributeConvertHostedViewPositionFromContext = @"kAXXCParameterizedAttributeConvertHostedViewPositionFromContext";
NSString * const kAXXCParameterizedAttributeConvertPositionToContext = @"kAXXCParameterizedAttributeConvertPositionToContext";
NSString * const kAXXCParameterizedAttributeKeyboardKeyForString = @"kAXXCParameterizedAttributeKeyboardKeyForString";
NSString * const kAXXCParameterizedAttributeUserTestingSnapshotParameterized = @"kAXXCParameterizedAttributeUserTestingSnapshotParameterized";
NSString * const UIAccessibilityTokenAnnouncementPriority = @"UIAccessibilityTokenAnnouncementPriority";
NSString * const UIAccessibilityTokenLowPitch = @"UIAccessibilityTokenLowPitch";

void *AXAttributeForXCAttribute(void)
{
    return NULL;
}

int AXRequestingClient(void)
{
	return 0;
}
