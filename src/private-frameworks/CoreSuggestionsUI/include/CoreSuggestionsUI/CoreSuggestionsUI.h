/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CORESUGGESTIONSUI_H
#define CORESUGGESTIONSUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef CORESUGGESTIONSUI_EXPORT
#define CORESUGGESTIONSUI_EXPORT __attribute__((visibility("default")))
#endif

CORESUGGESTIONSUI_EXPORT extern NSString * const SGDissectOrderSuggestionNotification;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUIAccessibilityIdentifierActionButton;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUIAccessibilityIdentifierCloseButton;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUIAccessibilityIdentifierSubtitleLabel;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUIAccessibilityIdentifierTitleLabel;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUICompositeImageNSCompositeOperationKey;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUICompositeImageNSImageKey;
CORESUGGESTIONSUI_EXPORT extern NSString * const SGUICompositeImageNSRectKey;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategoryCollaborationsId;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategoryContactsId;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategoryEventsId;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategoryRadarsId;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategoryRemindersId;
CORESUGGESTIONSUI_EXPORT extern NSString * const kSGSuggestionCategorySubscriptionsId;

/* GUESS: signatures unknown. */
CORESUGGESTIONSUI_EXPORT void *SGClearSuggestionViewControllerPresenter(void);
CORESUGGESTIONSUI_EXPORT void *currentUIContext(void);
CORESUGGESTIONSUI_EXPORT void *dateStringForDate(void);
CORESUGGESTIONSUI_EXPORT void *dispatchInContext(void);
CORESUGGESTIONSUI_EXPORT void *getContactSuggestion(void);
CORESUGGESTIONSUI_EXPORT void *getRealtimeSuggestion(void);
CORESUGGESTIONSUI_EXPORT void *getReminderSuggestion(void);
CORESUGGESTIONSUI_EXPORT void *isMultiDayEvent(void);
CORESUGGESTIONSUI_EXPORT void *timeStringForDate(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
CORESUGGESTIONSUI_EXPORT extern id (^const SGSuggestionEventTrailingComparator)(void);
CORESUGGESTIONSUI_EXPORT extern const void *_suggestionViewControllerPresenter;

/* GUESS: type and value of the version symbols; placeholders matching this stub's version 1.0.0. */
CORESUGGESTIONSUI_EXPORT extern const double CoreSuggestionsUIVersionNumber;
CORESUGGESTIONSUI_EXPORT extern const unsigned char CoreSuggestionsUIVersionString[];

CORESUGGESTIONSUI_EXPORT @interface SGBannerDividerParameter : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGBannerUtility : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGContactSuggestionHelpers : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGEventSuggestionBase : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGExtractedOrderSuggestion : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGFoundInSuggestionGuardedData : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGList : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGSuggestionAction : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGSuggestionPresenter : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGUIDateFormatting : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGUIIconSupport : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGWalletOrderSuggestionHelpers : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGWalletPassViewManager : NSObject @end
CORESUGGESTIONSUI_EXPORT @interface SGBannerView : NSView @end
CORESUGGESTIONSUI_EXPORT @interface SGEventSuggestion : SGEventSuggestionBase @end
CORESUGGESTIONSUI_EXPORT @interface SGFoundInSuggestionPresenter : SGSuggestionPresenter @end
CORESUGGESTIONSUI_EXPORT @interface SGFoundInSuggestionViewController : NSViewController @end
CORESUGGESTIONSUI_EXPORT @interface SGSuggestionSection : SGList @end
CORESUGGESTIONSUI_EXPORT @interface SGSuggestionStore : SGList @end
CORESUGGESTIONSUI_EXPORT @interface SGSuggestionsPagingPopoverViewController : NSViewController @end
CORESUGGESTIONSUI_EXPORT @interface SGUIConfirmButtonTextValueTransformer : NSValueTransformer @end
CORESUGGESTIONSUI_EXPORT @interface SGUIDetailsTextValueTransformer : NSValueTransformer @end
CORESUGGESTIONSUI_EXPORT @interface SGUISuggestedEventPopoverViewController : NSViewController @end
CORESUGGESTIONSUI_EXPORT @interface _SGUICompositeImageRep : NSImageRep @end

#endif
