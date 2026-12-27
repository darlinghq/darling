/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreSuggestionsUI/CoreSuggestionsUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreSuggestionsUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

CORESUGGESTIONSUI_EXPORT NSString * const SGDissectOrderSuggestionNotification = @"com.apple.coresuggestions.SGDissectOrderSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const SGUIAccessibilityIdentifierActionButton = @"SGBanner.actionButton";
CORESUGGESTIONSUI_EXPORT NSString * const SGUIAccessibilityIdentifierCloseButton = @"SGBanner.closeButton";
CORESUGGESTIONSUI_EXPORT NSString * const SGUIAccessibilityIdentifierSubtitleLabel = @"SGBanner.subtitleLabel";
CORESUGGESTIONSUI_EXPORT NSString * const SGUIAccessibilityIdentifierTitleLabel = @"SGBanner.titleLabel";
CORESUGGESTIONSUI_EXPORT NSString * const SGUICompositeImageNSCompositeOperationKey = @"CompositeImageNSCompositeOperation";
CORESUGGESTIONSUI_EXPORT NSString * const SGUICompositeImageNSImageKey = @"CompositeImageNSImage";
CORESUGGESTIONSUI_EXPORT NSString * const SGUICompositeImageNSRectKey = @"CompositeImageNSRect";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategoryCollaborationsId = @"CKCollaborationNoticeSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategoryContactsId = @"com.apple.suggestions.SGContactSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategoryEventsId = @"com.apple.suggestions.SGEventSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategoryRadarsId = @"com.apple.suggestions.SGRadarSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategoryRemindersId = @"com.apple.suggestions.SGReminderSuggestion";
CORESUGGESTIONSUI_EXPORT NSString * const kSGSuggestionCategorySubscriptionsId = @"Subscriptions";

static inline void CoreSuggestionsUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define CORESUGGESTIONSUI_FWD_CLASS(Cls) \
	CORESUGGESTIONSUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CoreSuggestionsUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CoreSuggestionsUIForwardInvocation(self, inv); } \
	@end

CORESUGGESTIONSUI_FWD_CLASS(SGBannerDividerParameter)
CORESUGGESTIONSUI_FWD_CLASS(SGBannerUtility)
CORESUGGESTIONSUI_FWD_CLASS(SGContactSuggestionHelpers)
CORESUGGESTIONSUI_FWD_CLASS(SGEventSuggestionBase)
CORESUGGESTIONSUI_FWD_CLASS(SGExtractedOrderSuggestion)
CORESUGGESTIONSUI_FWD_CLASS(SGFoundInSuggestionGuardedData)
CORESUGGESTIONSUI_FWD_CLASS(SGList)
CORESUGGESTIONSUI_FWD_CLASS(SGSuggestionAction)
CORESUGGESTIONSUI_FWD_CLASS(SGSuggestionPresenter)
CORESUGGESTIONSUI_FWD_CLASS(SGUIDateFormatting)
CORESUGGESTIONSUI_FWD_CLASS(SGUIIconSupport)
CORESUGGESTIONSUI_FWD_CLASS(SGWalletOrderSuggestionHelpers)
CORESUGGESTIONSUI_FWD_CLASS(SGWalletPassViewManager)
CORESUGGESTIONSUI_FWD_CLASS(SGBannerView)
CORESUGGESTIONSUI_FWD_CLASS(SGEventSuggestion)
CORESUGGESTIONSUI_FWD_CLASS(SGFoundInSuggestionPresenter)
CORESUGGESTIONSUI_FWD_CLASS(SGFoundInSuggestionViewController)
CORESUGGESTIONSUI_FWD_CLASS(SGSuggestionSection)
CORESUGGESTIONSUI_FWD_CLASS(SGSuggestionStore)
CORESUGGESTIONSUI_FWD_CLASS(SGSuggestionsPagingPopoverViewController)
CORESUGGESTIONSUI_FWD_CLASS(SGUIConfirmButtonTextValueTransformer)
CORESUGGESTIONSUI_FWD_CLASS(SGUIDetailsTextValueTransformer)
CORESUGGESTIONSUI_FWD_CLASS(SGUISuggestedEventPopoverViewController)
CORESUGGESTIONSUI_FWD_CLASS(_SGUICompositeImageRep)

#undef CORESUGGESTIONSUI_FWD_CLASS
