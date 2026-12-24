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
#ifndef UIKIT_UIDOCUMENT_H
#define UIKIT_UIDOCUMENT_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIBars.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIDocumentChangeKind) {
	UIDocumentChangeDone,
	UIDocumentChangeUndone,
	UIDocumentChangeRedone,
	UIDocumentChangeCleared,
};

typedef NS_ENUM(NSInteger, UIDocumentSaveOperation) {
	UIDocumentSaveForCreating,
	UIDocumentSaveForOverwriting,
};

typedef NS_OPTIONS(NSUInteger, UIDocumentState) {
	UIDocumentStateNormal            = 0,
	UIDocumentStateClosed            = 1 << 0,
	UIDocumentStateInConflict        = 1 << 1,
	UIDocumentStateSavingError       = 1 << 2,
	UIDocumentStateEditingDisabled   = 1 << 3,
	UIDocumentStateProgressAvailable = 1 << 4,
};

UIKIT_EXTERN NSNotificationName const UIDocumentStateChangedNotification;
/* Posted when a read-only document moves to a writable location.  Darling's
 * documents are not opened read-only from such locations, so it is not posted. */
UIKIT_EXTERN NSNotificationName const UIDocumentDidMoveToWritableLocationNotification;
UIKIT_EXTERN NSString *const UIDocumentDidMoveToWritableLocationOldURLKey;

typedef NSString *UIDocumentCreationIntent NS_EXTENSIBLE_STRING_ENUM;
UIKIT_EXTERN UIDocumentCreationIntent const UIDocumentCreationIntentDefault;

@interface UIDocument : NSObject <NSFilePresenter, NSProgressReporting>
- (instancetype)initWithFileURL:(NSURL *)url NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@property (readonly) NSURL *fileURL;
@property (readonly, copy) NSString *localizedName;
@property (nullable, readonly, copy) NSString *fileType;
@property (nullable, copy) NSDate *fileModificationDate;
@property (readonly) UIDocumentState documentState;
@property (nullable, readonly) NSProgress *progress;

- (void)openWithCompletionHandler:(void (^ __nullable)(BOOL success))completionHandler;
- (void)closeWithCompletionHandler:(void (^ __nullable)(BOOL success))completionHandler;
- (BOOL)loadFromContents:(id)contents ofType:(nullable NSString *)typeName error:(NSError **)outError;
- (nullable id)contentsForType:(NSString *)typeName error:(NSError **)outError;
- (void)disableEditing;
- (void)enableEditing;

@property (null_resettable, strong) NSUndoManager *undoManager;
@property (nonatomic, readonly) BOOL hasUnsavedChanges;
- (void)updateChangeCount:(UIDocumentChangeKind)change;
- (id)changeCountTokenForSaveOperation:(UIDocumentSaveOperation)saveOperation;
- (void)updateChangeCountWithToken:(id)changeCountToken forSaveOperation:(UIDocumentSaveOperation)saveOperation;

- (void)saveToURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation completionHandler:(void (^ __nullable)(BOOL success))completionHandler;
- (void)autosaveWithCompletionHandler:(void (^ __nullable)(BOOL success))completionHandler;
@property (nullable, readonly) NSString *savingFileType;
- (NSString *)fileNameExtensionForType:(nullable NSString *)typeName saveOperation:(UIDocumentSaveOperation)saveOperation;
- (BOOL)writeContents:(id)contents andAttributes:(nullable NSDictionary *)additionalFileAttributes safelyToURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation error:(NSError **)outError;
- (BOOL)writeContents:(id)contents toURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation originalContentsURL:(nullable NSURL *)originalContentsURL error:(NSError **)outError;
- (nullable NSDictionary *)fileAttributesToWriteToURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation error:(NSError **)outError;
- (BOOL)readFromURL:(NSURL *)url error:(NSError **)outError;
- (void)performAsynchronousFileAccessUsingBlock:(void (^)(void))block;
- (void)revertToContentsOfURL:(NSURL *)url completionHandler:(void (^ __nullable)(BOOL success))completionHandler;

- (void)handleError:(NSError *)error userInteractionPermitted:(BOOL)userInteractionPermitted;
- (void)finishedHandlingError:(NSError *)error recovered:(BOOL)recovered;
- (void)userInteractionNoLongerPermittedForError:(NSError *)error;

@property (nullable, nonatomic, strong) NSUserActivity *userActivity;
- (void)updateUserActivityState:(NSUserActivity *)userActivity;
- (void)restoreUserActivityState:(NSUserActivity *)userActivity;
@end

/* A document whose contents are a Core Data store. */
@class NSManagedObjectContext, NSManagedObjectModel;

@interface UIManagedDocument : UIDocument
@property (class, nonatomic, readonly) NSString *persistentStoreName;
@property (nonatomic, readonly, strong) NSManagedObjectContext *managedObjectContext;
@property (nonatomic, readonly, strong) NSManagedObjectModel *managedObjectModel;
@property (nullable, nonatomic, copy) NSDictionary *persistentStoreOptions;
@property (nullable, nonatomic, copy) NSString *modelConfiguration;
- (BOOL)configurePersistentStoreCoordinatorForURL:(NSURL *)storeURL ofType:(NSString *)fileType modelConfiguration:(nullable NSString *)configuration storeOptions:(nullable NSDictionary *)storeOptions error:(NSError **)error;
- (NSString *)persistentStoreTypeForFileType:(NSString *)fileType;
- (BOOL)readAdditionalContentFromURL:(NSURL *)absoluteURL error:(NSError **)error;
- (nullable id)additionalContentForURL:(NSURL *)absoluteURL error:(NSError **)error;
- (BOOL)writeAdditionalContent:(id)content toURL:(NSURL *)absoluteURL originalContentsURL:(nullable NSURL *)absoluteOriginalContentsURL error:(NSError **)error;
@end

@interface UIDocumentViewController : UIViewController
- (instancetype)initWithDocument:(nullable UIDocument *)document;
@property (nullable, nonatomic, strong) UIDocument *document;
- (void)openDocumentWithCompletionHandler:(void (^ __nullable)(BOOL success))completionHandler;
- (void)documentDidOpen;
- (void)navigationItemDidUpdate;
@end

@interface UIDocumentProperties : NSObject
- (instancetype)initWithURL:(NSURL *)url;
/* metadata is an LPLinkMetadata. */
- (instancetype)initWithMetadata:(id)metadata;
@property (nullable, nonatomic, copy) NSURL *url;
@property (nullable, nonatomic, strong) id metadata;
@property (nullable, nonatomic, copy) NSArray *(^dragItemsProvider)(id session);
@property (nullable, nonatomic, copy) id (^activityViewControllerProvider)(void);
/* The title bar shows no document icon under Darling; the value is kept. */
@property (nonatomic) BOOL wantsIconRepresentation;
@end

@interface UINavigationItem (UIDocumentProperties)
@property (nullable, nonatomic, strong) UIDocumentProperties *documentProperties;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDOCUMENT_H */
