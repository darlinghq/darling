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
#ifndef UIKIT_UIDOCUMENTLEGACY_H
#define UIKIT_UIDOCUMENTLEGACY_H

/* The deprecated document menu and picker extension controllers, and the
 * launch options of the document view controller. */
#import <UIKit/UIDocument.h>
#import <UIKit/UIDocumentPicker.h>
#import <UIKit/UIAction.h>
#import <UIKit/UIListContent.h>

NS_ASSUME_NONNULL_BEGIN

@class UIDocumentBrowserViewController, UIDocumentMenuViewController;

typedef NS_ENUM(NSUInteger, UIDocumentMenuOrder) {
	UIDocumentMenuOrderFirst,
	UIDocumentMenuOrderLast,
};

@protocol UIDocumentMenuDelegate <NSObject>
- (void)documentMenu:(UIDocumentMenuViewController *)documentMenu didPickDocumentPicker:(UIDocumentPickerViewController *)documentPicker;
@optional
- (void)documentMenuWasCancelled:(UIDocumentMenuViewController *)documentMenu;
@end

@interface UIDocumentMenuViewController : UIViewController
- (instancetype)initWithDocumentTypes:(NSArray<NSString *> *)allowedUTIs inMode:(UIDocumentPickerMode)mode;
- (instancetype)initWithURL:(NSURL *)url inMode:(UIDocumentPickerMode)mode;
- (void)addOptionWithTitle:(NSString *)title image:(nullable UIImage *)image order:(UIDocumentMenuOrder)order handler:(void (^)(void))handler;
@property (nullable, nonatomic, weak) id<UIDocumentMenuDelegate> delegate;
@end

/* Darling hosts no document provider extensions. */
@interface UIDocumentPickerExtensionViewController : UIViewController
- (void)dismissGrantingAccessToURL:(nullable NSURL *)url;
- (void)prepareForPresentationInMode:(UIDocumentPickerMode)mode;
@property (nonatomic, readonly) UIDocumentPickerMode documentPickerMode;
@property (nullable, nonatomic, readonly, copy) NSURL *originalURL;
@property (nullable, nonatomic, readonly, copy) NSArray<NSString *> *validTypes;
@property (nonatomic, readonly, copy) NSString *providerIdentifier;
@property (nullable, nonatomic, readonly, copy) NSURL *documentStorageURL;
@end

@interface UIDocumentViewControllerLaunchOptions : NSObject
@property (nonatomic, strong) UIDocumentBrowserViewController *browserViewController;
@property (nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIAction *primaryAction;
@property (nullable, nonatomic, copy) UIAction *secondaryAction;
@property (nullable, nonatomic, strong) UIView *documentTargetView;
@property (nullable, nonatomic, strong) UIView *foregroundAccessoryView;
@property (nullable, nonatomic, strong) UIView *backgroundAccessoryView;
@property (nonatomic, strong) UIBackgroundConfiguration *background;
+ (UIAction *)createDocumentActionWithIntent:(UIDocumentCreationIntent)intent;
@end

@interface UIDocumentViewController (UIDocumentLaunch)
@property (nonatomic, strong) UIDocumentViewControllerLaunchOptions *launchOptions;
/* Undo and redo of the document's undo manager. */
@property (nonatomic, readonly) UIBarButtonItemGroup *undoRedoItemGroup;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDOCUMENTLEGACY_H */
