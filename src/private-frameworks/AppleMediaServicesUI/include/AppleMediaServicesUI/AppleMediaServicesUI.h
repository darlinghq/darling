/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef APPLEMEDIASERVICESUI_H
#define APPLEMEDIASERVICESUI_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef APPLEMEDIASERVICESUI_EXPORT
#define APPLEMEDIASERVICESUI_EXPORT __attribute__((visibility("default")))
#endif

APPLEMEDIASERVICESUI_EXPORT extern NSString * const AMSUIDynamicClientOptionsKeyMarketingItemQueryParams;
APPLEMEDIASERVICESUI_EXPORT extern NSString * const AMSUIEngagementTaskErrorDomain;
APPLEMEDIASERVICESUI_EXPORT extern NSString * const AMSUIWebPluginPurchaseContentTypeApp;

/* GUESS: signatures unknown. */
APPLEMEDIASERVICESUI_EXPORT void *AMSStringFromSize(void);
APPLEMEDIASERVICESUI_EXPORT void *AMSUIPaymentRemoteHostInterface(void);
APPLEMEDIASERVICESUI_EXPORT void *AMSUIPaymentViewServiceInterface(void);

APPLEMEDIASERVICESUI_EXPORT @interface AMSEngagementOfflineBag : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSPaymentVerificationTokenResult : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIActionContext : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIActionRunner : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAlertDialogTask : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAlertDialogWithInfoViewFactory : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAppearance : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAssetLoader : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAuthenticateTask : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBubbleTipInlineAnchorInfo : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICGRectHelper : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonDynamicColor : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonNavigationItem : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDynamicImpressionItem : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDynamicImpressionMetrics : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDynamicImpressionMetricsIdentifier : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIEngagementContentRecord : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIEngagementTask : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIImageLoader : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMessageRequest : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMessagingActionContext : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMessagingActionRunner : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMessagingTemporaryActionDataProvider : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIOnboardingFeature : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIPurchaseTask : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIRegulatoryAgeVerificationResult : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIRegulatoryAgeVerificationTask : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIReviewContext : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIReviewCoordinator : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUISceneBundleIdentifierRequest : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUISceneIdentifierRequest : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIWebAppearance : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIWindowRequest : NSObject @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAccountMessageAppearance : AMSUIAppearance @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBannerAppearance : AMSUIAppearance @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBaseMessageViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBubbleTipAppearance : AMSUIAppearance @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICodeRedeemerViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonButton : NSButton @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonCollectionView : NSCollectionView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonCollectionViewCell : NSCollectionViewItem @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonControl : NSControl @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonImageView : NSImageView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonLabel : NSTextField @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonScreen : NSScreen @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonStackView : NSStackView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonTextView : NSTextView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonView : NSView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonVisualEffectView : NSVisualEffectView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDashboardMessageAppearance : AMSUIAppearance @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIInlineDialogViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIOnboardingViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUISpyglassViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUISpyglassWrapperViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUISubscriptionsViewController : NSViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIToastAppearance : AMSUIAppearance @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAccountMessageViewController : AMSUIBaseMessageViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIAddFundsViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBannerMessageViewController : AMSUIBaseMessageViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBubbleTipViewController : AMSUIBaseMessageViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonBarButtonItem : AMSUICommonView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonNavigationBar : AMSUICommonView @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUICommonNavigationController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDashboardMessageViewController : AMSUIBaseMessageViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIDynamicViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIEngagementTaskViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIEngagementViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMessageLoadingViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIToastViewController : AMSUIBaseMessageViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIWebViewController : AMSUICommonViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIBundleViewController : AMSUIDynamicViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIMarketingItemViewController : AMSUIDynamicViewController @end
APPLEMEDIASERVICESUI_EXPORT @interface AMSUIRegulatoryAgeVerificationController : AMSUIWebViewController @end

#endif
