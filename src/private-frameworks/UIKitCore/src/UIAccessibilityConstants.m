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
#import "UIKitPrivate.h"

/* The values below were read from a Mac Catalyst process on macOS 27.3; the
 * documentation gives only the names. */
const UIAccessibilityTraits UIAccessibilityTraitNone = 0x0;
const UIAccessibilityTraits UIAccessibilityTraitButton = 0x1;
const UIAccessibilityTraits UIAccessibilityTraitLink = 0x2;
const UIAccessibilityTraits UIAccessibilityTraitHeader = 0x10000;
const UIAccessibilityTraits UIAccessibilityTraitSearchField = 0x400;
const UIAccessibilityTraits UIAccessibilityTraitImage = 0x4;
const UIAccessibilityTraits UIAccessibilityTraitSelected = 0x8;
const UIAccessibilityTraits UIAccessibilityTraitPlaysSound = 0x10;
const UIAccessibilityTraits UIAccessibilityTraitKeyboardKey = 0x20;
const UIAccessibilityTraits UIAccessibilityTraitStaticText = 0x40;
const UIAccessibilityTraits UIAccessibilityTraitSummaryElement = 0x80;
const UIAccessibilityTraits UIAccessibilityTraitNotEnabled = 0x100;
const UIAccessibilityTraits UIAccessibilityTraitUpdatesFrequently = 0x200;
const UIAccessibilityTraits UIAccessibilityTraitStartsMediaSession = 0x800;
const UIAccessibilityTraits UIAccessibilityTraitAdjustable = 0x1000;
const UIAccessibilityTraits UIAccessibilityTraitAllowsDirectInteraction = 0x2000;
const UIAccessibilityTraits UIAccessibilityTraitCausesPageTurn = 0x4000;
const UIAccessibilityTraits UIAccessibilityTraitTabBar = 0x8000;
const UIAccessibilityTraits UIAccessibilityTraitToggleButton = 0x20000000000000;
const UIAccessibilityTraits UIAccessibilityTraitSupportsZoom = 0x400000000000;

const UIAccessibilityNotifications UIAccessibilityScreenChangedNotification = 1000;
const UIAccessibilityNotifications UIAccessibilityLayoutChangedNotification = 1001;
const UIAccessibilityNotifications UIAccessibilityAnnouncementNotification = 1008;
const UIAccessibilityNotifications UIAccessibilityPageScrolledNotification = 1009;
const UIAccessibilityNotifications UIAccessibilityPauseAssistiveTechnologyNotification = 1033;
const UIAccessibilityNotifications UIAccessibilityResumeAssistiveTechnologyNotification = 1034;

NSNotificationName const UIAccessibilityAnnouncementDidFinishNotification = @"UIAccessibilityAnnouncementDidFinishNotification";
NSNotificationName const UIAccessibilityElementFocusedNotification = @"UIAccessibilityElementFocusedNotification";
NSNotificationName const UILargeContentViewerInteractionEnabledStatusDidChangeNotification = @"UILargeContentViewerInteractionEnabledStatusDidChangeNotification";
NSString *const UIAccessibilityAnnouncementKeyStringValue = @"UIAccessibilityAnnouncementKeyStringValue";
NSString *const UIAccessibilityAnnouncementKeyWasSuccessful = @"UIAccessibilityAnnouncementKeyWasSuccessful";
NSString *const UIAccessibilityFocusedElementKey = @"UIAccessibilityFocusedElementKey";
NSString *const UIAccessibilityUnfocusedElementKey = @"UIAccessibilityUnfocusedElementKey";
NSString *const UIAccessibilityAssistiveTechnologyKey = @"UIAccessibilityAssistiveTechnologyKey";
NSString *const UIAccessibilityNotificationSwitchControlIdentifier = @"UIAccessibilityNotificationSwitchControlIdentifier";
NSString *const UIAccessibilityNotificationVoiceOverIdentifier = @"UIAccessibilityNotificationVoiceOverIdentifier";
NSString *const UIAccessibilityCustomActionCategoryEdit = @"UIAccessibilityCustomActionCategoryEdit";
NSString *const UIGuidedAccessErrorDomain = @"UIGuidedAccessErrorDomain";
NSString *const UIAccessibilityTextualContextWordProcessing = @"UIAccessibilityTextualContextWordProcessing";
NSString *const UIAccessibilityTextualContextNarrative = @"UIAccessibilityTextualContextNarrative";
NSString *const UIAccessibilityTextualContextMessaging = @"UIAccessibilityTextualContextMessaging";
NSString *const UIAccessibilityTextualContextSpreadsheet = @"UIAccessibilityTextualContextSpreadsheet";
NSString *const UIAccessibilityTextualContextFileSystem = @"UIAccessibilityTextualContextFileSystem";
NSString *const UIAccessibilityTextualContextSourceCode = @"UIAccessibilityTextualContextSourceCode";
NSString *const UIAccessibilityTextualContextConsole = @"UIAccessibilityTextualContextConsole";
NSString *const UIAccessibilityPriorityHigh = @"UIAccessibilityPriorityHigh";
NSString *const UIAccessibilityPriorityDefault = @"UIAccessibilityPriorityDefault";
NSString *const UIAccessibilityPriorityLow = @"UIAccessibilityPriorityLow";
NSAttributedStringKey const UIAccessibilitySpeechAttributePunctuation = @"UIAccessibilitySpeechAttributePunctuation";
NSAttributedStringKey const UIAccessibilitySpeechAttributeLanguage = @"UIAccessibilitySpeechAttributeLanguage";
NSAttributedStringKey const UIAccessibilitySpeechAttributePitch = @"UIAccessibilitySpeechAttributePitch";
NSAttributedStringKey const UIAccessibilitySpeechAttributeQueueAnnouncement = @"UIAccessibilitySpeechAttributeQueueAnnouncement";
NSAttributedStringKey const UIAccessibilitySpeechAttributeAnnouncementPriority = @"UIAccessibilitySpeechAttributeAnnouncementPriority";
NSAttributedStringKey const UIAccessibilitySpeechAttributeIPANotation = @"UIAccessibilitySpeechAttributeIPANotation";
NSAttributedStringKey const UIAccessibilitySpeechAttributeSpellOut = @"UIAccessibilitySpeechAttributeSpellOut";
NSAttributedStringKey const UIAccessibilityTextAttributeHeadingLevel = @"UIAccessibilityTextAttributeHeadingLevel";
NSAttributedStringKey const UIAccessibilityTextAttributeCustom = @"UIAccessibilityTextAttributeCustom";
NSAttributedStringKey const UIAccessibilityTextAttributeContext = @"UIAccessibilityTextAttributeContext";
NSNotificationName const UIAccessibilityVoiceOverStatusDidChangeNotification = @"UIAccessibilityVoiceOverTouchStatusChanged";
NSNotificationName const UIAccessibilityMonoAudioStatusDidChangeNotification = @"UIAccessibilityMonoAudioStatusChanged";
NSNotificationName const UIAccessibilityClosedCaptioningStatusDidChangeNotification = @"UIAccessibilityClosedCaptioningChanged";
NSNotificationName const UIAccessibilityInvertColorsStatusDidChangeNotification = @"UIAccessibilityInvertColorsChanged";
NSNotificationName const UIAccessibilityGuidedAccessStatusDidChangeNotification = @"UIAccessibilityGuidedAccessStateChanged";
NSNotificationName const UIAccessibilityBoldTextStatusDidChangeNotification = @"UIAccessibilityBoldTextStatusDidChangeNotification";
NSNotificationName const UIAccessibilityButtonShapesEnabledStatusDidChangeNotification = @"UIAccessibilityButtonShapesEnabledStatusDidChangeNotification";
NSNotificationName const UIAccessibilityGrayscaleStatusDidChangeNotification = @"UIAccessibilityGrayscaleStatusDidChangeNotification";
NSNotificationName const UIAccessibilityReduceTransparencyStatusDidChangeNotification = @"UIAccessibilityReduceTransparencyStatusDidChangeNotification";
NSNotificationName const UIAccessibilityReduceMotionStatusDidChangeNotification = @"UIAccessibilityReduceMotionStatusDidChangeNotification";
NSNotificationName const UIAccessibilityPrefersCrossFadeTransitionsStatusDidChangeNotification = @"UIAccessibilityPrefersCrossFadeTransitionsStatusDidChangeNotification";
NSNotificationName const UIAccessibilityVideoAutoplayStatusDidChangeNotification = @"UIAccessibilityVideoAutoplayStatusDidChangeNotification";
NSNotificationName const UIAccessibilityDarkerSystemColorsStatusDidChangeNotification = @"UIAccessibilityDarkerSystemColorsStatusDidChangeNotification";
NSNotificationName const UIAccessibilitySwitchControlStatusDidChangeNotification = @"UIAccessibilitySwitchControlStatusDidChangeNotification";
NSNotificationName const UIAccessibilitySpeakSelectionStatusDidChangeNotification = @"UIAccessibilitySpeakSelectionStatusDidChangeNotification";
NSNotificationName const UIAccessibilitySpeakScreenStatusDidChangeNotification = @"UIAccessibilitySpeakScreenStatusDidChangeNotification";
NSNotificationName const UIAccessibilityShakeToUndoDidChangeNotification = @"UIAccessibilityShakeToUndoDidChangeNotification";
NSNotificationName const UIAccessibilityAssistiveTouchStatusDidChangeNotification = @"UIAccessibilityAssistiveTouchStatusDidChangeNotification";
NSNotificationName const UIAccessibilityShouldDifferentiateWithoutColorDidChangeNotification = @"UIAccessibilityShouldDifferentiateWithoutColorDidChangeNotification";
NSNotificationName const UIAccessibilityOnOffSwitchLabelsDidChangeNotification = @"UIAccessibilityOnOffSwitchLabelsDidChangeNotification";
NSNotificationName const UIAccessibilityHearingDevicePairedEarDidChangeNotification = @"UIAccessibilityHearingDevicePairedEarDidChangeNotification";
NSString *const UIAccessibilityVoiceOverStatusChanged = @"UIAccessibilityVoiceOverTouchStatusChanged";
