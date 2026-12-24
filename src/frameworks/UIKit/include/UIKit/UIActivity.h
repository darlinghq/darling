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
#ifndef UIKIT_UIACTIVITY_H
#define UIKIT_UIACTIVITY_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

@class UIActivityViewController;

typedef NSString * UIActivityType NS_TYPED_EXTENSIBLE_ENUM;

UIKIT_EXTERN UIActivityType const UIActivityTypePostToFacebook;
UIKIT_EXTERN UIActivityType const UIActivityTypePostToTwitter;
UIKIT_EXTERN UIActivityType const UIActivityTypePostToWeibo;
UIKIT_EXTERN UIActivityType const UIActivityTypeMessage;
UIKIT_EXTERN UIActivityType const UIActivityTypeMail;
UIKIT_EXTERN UIActivityType const UIActivityTypePrint;
UIKIT_EXTERN UIActivityType const UIActivityTypeCopyToPasteboard;
UIKIT_EXTERN UIActivityType const UIActivityTypeAssignToContact;
UIKIT_EXTERN UIActivityType const UIActivityTypeSaveToCameraRoll;
UIKIT_EXTERN UIActivityType const UIActivityTypeAddToReadingList;
UIKIT_EXTERN UIActivityType const UIActivityTypePostToFlickr;
UIKIT_EXTERN UIActivityType const UIActivityTypePostToVimeo;
UIKIT_EXTERN UIActivityType const UIActivityTypePostToTencentWeibo;
UIKIT_EXTERN UIActivityType const UIActivityTypeAirDrop;
UIKIT_EXTERN UIActivityType const UIActivityTypeOpenInIBooks;
UIKIT_EXTERN UIActivityType const UIActivityTypeMarkupAsPDF;
UIKIT_EXTERN UIActivityType const UIActivityTypeSharePlay;
UIKIT_EXTERN UIActivityType const UIActivityTypeCollaborationInviteWithLink;
UIKIT_EXTERN UIActivityType const UIActivityTypeCollaborationCopyLink;
UIKIT_EXTERN UIActivityType const UIActivityTypeAddToHomeScreen;

typedef NS_ENUM(NSInteger, UIActivityCategory) {
	UIActivityCategoryAction,
	UIActivityCategoryShare,
};

@interface UIActivity : NSObject
@property (class, nonatomic, readonly) UIActivityCategory activityCategory;
@property (nullable, nonatomic, readonly) UIActivityType activityType;
@property (nullable, nonatomic, readonly) NSString *activityTitle;
@property (nullable, nonatomic, readonly) UIImage *activityImage;
- (BOOL)canPerformWithActivityItems:(NSArray *)activityItems;
- (void)prepareWithActivityItems:(NSArray *)activityItems;
@property (nullable, nonatomic, readonly) UIViewController *activityViewController;
- (void)performActivity;
- (void)activityDidFinish:(BOOL)completed;
@end

@protocol UIActivityItemSource <NSObject>
@required
- (id)activityViewControllerPlaceholderItem:(UIActivityViewController *)activityViewController;
- (nullable id)activityViewController:(UIActivityViewController *)activityViewController itemForActivityType:(nullable UIActivityType)activityType;
@optional
- (NSString *)activityViewController:(UIActivityViewController *)activityViewController subjectForActivityType:(nullable UIActivityType)activityType;
- (NSString *)activityViewController:(UIActivityViewController *)activityViewController dataTypeIdentifierForActivityType:(nullable UIActivityType)activityType;
- (nullable UIImage *)activityViewController:(UIActivityViewController *)activityViewController thumbnailImageForActivityType:(nullable UIActivityType)activityType suggestedSize:(CGSize)size;
@end

@interface UIActivityItemProvider : NSOperation <UIActivityItemSource>
- (instancetype)initWithPlaceholderItem:(id)placeholderItem;
@property (nullable, nonatomic, readonly, strong) id placeholderItem;
@property (nullable, nonatomic, readonly) UIActivityType activityType;
@property (nonatomic, readonly, strong) id item;
@end

typedef NSString * UIActivityItemsConfigurationMetadataKey NS_TYPED_EXTENSIBLE_ENUM;
UIKIT_EXTERN UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyTitle;
UIKIT_EXTERN UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyMessageBody;
UIKIT_EXTERN UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyLinkPresentationMetadata;
UIKIT_EXTERN UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyShareRecipients;
UIKIT_EXTERN UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyCollaborationModeRestrictions;

typedef NSString * UIActivityItemsConfigurationPreviewIntent NS_TYPED_EXTENSIBLE_ENUM;
UIKIT_EXTERN UIActivityItemsConfigurationPreviewIntent const UIActivityItemsConfigurationPreviewIntentFullSize;
UIKIT_EXTERN UIActivityItemsConfigurationPreviewIntent const UIActivityItemsConfigurationPreviewIntentThumbnail;

typedef NSString * UIActivityItemsConfigurationInteraction NS_TYPED_EXTENSIBLE_ENUM;
UIKIT_EXTERN UIActivityItemsConfigurationInteraction const UIActivityItemsConfigurationInteractionShare;
UIKIT_EXTERN UIActivityItemsConfigurationInteraction const UIActivityItemsConfigurationInteractionCopy;

typedef NS_OPTIONS(NSUInteger, UIActivitySectionTypes) {
	UIActivitySectionTypesNone = 0,
	UIActivitySectionTypesPeopleSuggestions = 1 << 0,
};

typedef void (^UIActivityViewControllerCompletionHandler)(UIActivityType _Nullable activityType, BOOL completed);

typedef NS_ENUM(NSInteger, UIActivityCollaborationMode) {
	UIActivityCollaborationModeSendCopy,
	UIActivityCollaborationModeCollaborate,
};

/* Says why one of the two ways of sharing is not offered. */
@interface UIActivityCollaborationModeRestriction : NSObject <NSSecureCoding, NSCopying>
@property (nonatomic, readonly) UIActivityCollaborationMode disabledMode;
@property (nullable, nonatomic, readonly, copy) NSString *alertTitle;
@property (nullable, nonatomic, readonly, copy) NSString *alertMessage;
@property (nullable, nonatomic, readonly, copy) NSString *alertDismissButtonTitle;
@property (nullable, nonatomic, readonly, copy) NSString *alertRecoverySuggestionButtonTitle;
@property (nullable, nonatomic, readonly, copy) NSURL *alertRecoverySuggestionButtonLaunchURL;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)disabledMode;
- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)disabledMode alertTitle:(NSString *)alertTitle
                        alertMessage:(NSString *)alertMessage;
- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)disabledMode alertTitle:(NSString *)alertTitle
                        alertMessage:(NSString *)alertMessage alertDismissButtonTitle:(NSString *)alertDismissButtonTitle;
- (instancetype)initWithDisabledMode:(UIActivityCollaborationMode)disabledMode alertTitle:(NSString *)alertTitle
                        alertMessage:(NSString *)alertMessage alertDismissButtonTitle:(NSString *)alertDismissButtonTitle
  alertRecoverySuggestionButtonTitle:(NSString *)alertRecoverySuggestionButtonTitle
alertRecoverySuggestionButtonLaunchURL:(NSURL *)alertRecoverySuggestionButtonLaunchURL;
@end

@protocol UIActivityItemsConfigurationReading <NSObject>
@property (nonatomic, readonly, copy) NSArray<NSItemProvider *> *itemProvidersForActivityItemsConfiguration;
@optional
- (BOOL)activityItemsConfigurationSupportsInteraction:(NSString *)interaction;
- (nullable id)activityItemsConfigurationMetadataForKey:(UIActivityItemsConfigurationMetadataKey)key;
- (nullable id)activityItemsConfigurationMetadataForItemAtIndex:(NSInteger)index key:(UIActivityItemsConfigurationMetadataKey)key;
- (nullable NSItemProvider *)activityItemsConfigurationPreviewForItemAtIndex:(NSInteger)index
    intent:(UIActivityItemsConfigurationPreviewIntent)intent suggestedSize:(CGSize)suggestedSize;
@property (nonatomic, readonly, nullable, copy) NSArray<UIActivity *> *applicationActivitiesForActivityItemsConfiguration;
@end

@protocol UIActivityItemsConfigurationProviding <NSObject>
@property (nonatomic, nullable, readonly, strong) id<UIActivityItemsConfigurationReading> activityItemsConfiguration;
@end

@interface UIActivityItemsConfiguration : NSObject <UIActivityItemsConfigurationReading>
- (instancetype)initWithObjects:(NSArray *)objects;
- (instancetype)initWithItemProviders:(NSArray<NSItemProvider *> *)itemProviders;
+ (instancetype)activityItemsConfigurationWithObjects:(NSArray *)objects;
+ (instancetype)activityItemsConfigurationWithItemProviders:(NSArray<NSItemProvider *> *)itemProviders;
@property (nonatomic, copy) NSArray<NSString *> *supportedInteractions;
/* An object of the application's own, kept with the configuration. */
@property (nullable, nonatomic, strong) id localObject;
@property (nullable, nonatomic, strong) id _Nullable (^metadataProvider)(NSString *key);
@property (nullable, nonatomic, strong) id _Nullable (^perItemMetadataProvider)(NSInteger index, NSString *key);
@property (nullable, nonatomic, strong) NSItemProvider * _Nullable (^previewProvider)(NSInteger index, NSString *intent, CGSize suggestedSize);
@property (nullable, nonatomic, strong) NSArray<UIActivity *> * _Nonnull (^applicationActivitiesProvider)(void);
@end

typedef NS_OPTIONS(NSUInteger, UIActivitySectionTypes) {
	UIActivitySectionTypesNone = 0,
	UIActivitySectionTypesPeopleSuggestions = 1 << 0,
};

typedef void (^UIActivityViewControllerCompletionHandler)(UIActivityType _Nullable activityType, BOOL completed);
typedef void (^UIActivityViewControllerCompletionWithItemsHandler)(UIActivityType _Nullable activityType, BOOL completed, NSArray * _Nullable returnedItems, NSError * _Nullable activityError);

@interface UIActivityViewController : UIViewController
- (instancetype)initWithActivityItems:(NSArray *)activityItems applicationActivities:(nullable NSArray<__kindof UIActivity *> *)applicationActivities;
- (instancetype)initWithActivityItemsConfiguration:(id<UIActivityItemsConfigurationReading>)activityItemsConfiguration;
@property (nullable, nonatomic, copy) UIActivityViewControllerCompletionWithItemsHandler completionWithItemsHandler;
@property (nullable, nonatomic, copy) NSArray<UIActivityType> *excludedActivityTypes;
@property (nonatomic) BOOL allowsProminentActivity;
/* Deprecated in favour of completionWithItemsHandler. */
@property (nullable, nonatomic, copy) UIActivityViewControllerCompletionHandler completionHandler;
/* There are no suggestion sections on a Mac, so this only keeps the value. */
@property (nonatomic) UIActivitySectionTypes excludedActivitySectionTypes;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACTIVITY_H */
