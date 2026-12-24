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
#ifndef UIKIT_UIDOCUMENTBROWSERVIEWCONTROLLER_H
#define UIKIT_UIDOCUMENTBROWSERVIEWCONTROLLER_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIBars.h>

NS_ASSUME_NONNULL_BEGIN

@class UTType, UIDocumentBrowserViewController;

typedef NS_ENUM(NSUInteger, UIDocumentBrowserImportMode) {
	UIDocumentBrowserImportModeNone,
	UIDocumentBrowserImportModeCopy,
	UIDocumentBrowserImportModeMove,
};

UIKIT_EXTERN NSErrorDomain const UIDocumentBrowserErrorDomain;

@protocol UIDocumentBrowserViewControllerDelegate <NSObject>
@optional
- (void)documentBrowser:(UIDocumentBrowserViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)documentURLs;
- (void)documentBrowser:(UIDocumentBrowserViewController *)controller didPickDocumentURLs:(NSArray<NSURL *> *)documentURLs;
- (void)documentBrowser:(UIDocumentBrowserViewController *)controller didRequestDocumentCreationWithHandler:(void (^)(NSURL * _Nullable urlToImport, UIDocumentBrowserImportMode importMode))importHandler;
- (void)documentBrowser:(UIDocumentBrowserViewController *)controller didImportDocumentAtURL:(NSURL *)sourceURL toDestinationURL:(NSURL *)destinationURL;
- (void)documentBrowser:(UIDocumentBrowserViewController *)controller failedToImportDocumentAtURL:(NSURL *)documentURL error:(nullable NSError *)error;
@end

@interface UIDocumentBrowserViewController : UIViewController
- (instancetype)initForOpeningContentTypes:(nullable NSArray<UTType *> *)contentTypes;
- (instancetype)initForOpeningFilesWithContentTypes:(nullable NSArray<NSString *> *)allowedContentTypes;
@property (nullable, nonatomic, weak) id<UIDocumentBrowserViewControllerDelegate> delegate;
@property (nonatomic) BOOL allowsDocumentCreation;
@property (nonatomic) BOOL allowsPickingMultipleItems;
@property (nullable, nonatomic, readonly, copy) NSArray<NSString *> *allowedContentTypes;
@property (nullable, nonatomic, readonly, copy) NSArray<NSString *> *recentDocumentsContentTypes;
@property (nonatomic, copy) NSArray<UIBarButtonItem *> *additionalLeadingNavigationBarButtonItems;
@property (nonatomic, copy) NSArray<UIBarButtonItem *> *additionalTrailingNavigationBarButtonItems;
- (void)revealDocumentAtURL:(NSURL *)url importIfNeeded:(BOOL)importIfNeeded completion:(void (^ __nullable)(NSURL * _Nullable revealedDocumentURL, NSError * _Nullable error))completion;
- (void)importDocumentAtURL:(NSURL *)documentURL nextToDocumentAtURL:(NSURL *)neighbourURL mode:(UIDocumentBrowserImportMode)importMode completionHandler:(void (^)(NSURL * _Nullable, NSError * _Nullable))completion;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDOCUMENTBROWSERVIEWCONTROLLER_H */
