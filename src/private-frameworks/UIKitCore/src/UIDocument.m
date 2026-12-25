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
/*
 * UIDocument: coordinated reading and writing of a file on a background queue,
 * change tracking with autosave, and the file presenter protocol, over
 * Foundation's NSFileCoordinator and NSFileVersion.
 */
#import "UIKitPrivate.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

NSNotificationName const UIDocumentStateChangedNotification = @"UIDocumentStateChangedNotification";
NSNotificationName const UIDocumentDidMoveToWritableLocationNotification = @"UIDocumentDidMoveToWritableLocationNotification";
NSString *const UIDocumentDidMoveToWritableLocationOldURLKey = @"UIDocumentDidMoveToWritableLocationOldURLKey";
UIDocumentCreationIntent const UIDocumentCreationIntentDefault = @"UIDocumentCreationIntentDefault";

/* UIKit documents periodic autosaving but no interval; this one is Darling's
 * choice. */
static const NSTimeInterval autosaveInterval = 15;

@implementation UIDocument {
	NSURL *_fileURL;
	NSString *_fileType;
	NSDate *_fileModificationDate;
	UIDocumentState _state;
	NSUndoManager *_undoManager;
	NSInteger _changeCount;
	NSInteger _savedChangeCount;
	NSOperationQueue *_accessQueue;
	NSOperationQueue *_presenterQueue;
	NSTimer *_autosaveTimer;
	NSUInteger _editingDisabled;
	BOOL _presenting;
	NSUserActivity *_userActivity;
}

- (instancetype)initWithFileURL:(NSURL *)url
{
	if (url == nil || ![url isFileURL])
		[NSException raise:NSInvalidArgumentException format:@"UIDocument requires a file URL"];
	if ((self = [super init])) {
		_fileURL = [url copy];
		_state = UIDocumentStateClosed;
		_accessQueue = [[NSOperationQueue alloc] init];
		[_accessQueue setMaxConcurrentOperationCount:1];
		[_accessQueue setName:@"UIDocument file access"];
		_presenterQueue = [[NSOperationQueue alloc] init];
		[_presenterQueue setMaxConcurrentOperationCount:1];
		NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
		[center addObserver:self selector:@selector(_applicationWillResign:)
		               name:UIApplicationWillResignActiveNotification object:nil];
		[center addObserver:self selector:@selector(_applicationWillResign:)
		               name:UIApplicationWillTerminateNotification object:nil];
	}
	return self;
}

- (void)dealloc
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	[_autosaveTimer invalidate];
}

- (NSURL *)fileURL
{
	@synchronized(self) { return _fileURL; }
}

- (void)_setFileURL:(NSURL *)url
{
	@synchronized(self) { _fileURL = [url copy]; }
}

- (NSString *)localizedName
{
	return [[[self fileURL] lastPathComponent] stringByDeletingPathExtension];
}

- (NSString *)fileType
{
	if (_fileType != nil)
		return _fileType;
	NSString *extension = [[self fileURL] pathExtension];
	return [extension length] > 0 ? [[UTType typeWithFilenameExtension:extension] identifier] : nil;
}

- (NSDate *)fileModificationDate { return _fileModificationDate; }
- (void)setFileModificationDate:(NSDate *)date { _fileModificationDate = [date copy]; }
- (NSProgress *)progress { return nil; }

#pragma mark - State

- (UIDocumentState)documentState
{
	@synchronized(self) { return _state; }
}

- (void)_setState:(UIDocumentState)set clear:(UIDocumentState)clear
{
	@synchronized(self) {
		UIDocumentState state = (_state | set) & ~clear;
		if (state == _state)
			return;
		_state = state;
	}
	void (^post)(void) = ^{
		[[NSNotificationCenter defaultCenter] postNotificationName:UIDocumentStateChangedNotification object:self];
	};
	if ([NSThread isMainThread])
		post();
	else
		dispatch_async(dispatch_get_main_queue(), post);
}

- (void)disableEditing
{
	_editingDisabled++;
	[self _setState:UIDocumentStateEditingDisabled clear:0];
}

- (void)enableEditing
{
	if (_editingDisabled > 0 && --_editingDisabled == 0)
		[self _setState:0 clear:UIDocumentStateEditingDisabled];
}

- (void)_updateConflictState
{
	BOOL conflicts = [[NSFileVersion unresolvedConflictVersionsOfItemAtURL:[self fileURL]] count] > 0;
	[self _setState:conflicts ? UIDocumentStateInConflict : 0 clear:conflicts ? 0 : UIDocumentStateInConflict];
}

#pragma mark - Change tracking

- (BOOL)hasUnsavedChanges
{
	return _changeCount != _savedChangeCount;
}

- (void)updateChangeCount:(UIDocumentChangeKind)change
{
	switch (change) {
	case UIDocumentChangeDone:
	case UIDocumentChangeRedone:
		_changeCount++;
		break;
	case UIDocumentChangeUndone:
		_changeCount--;
		break;
	case UIDocumentChangeCleared:
		_savedChangeCount = _changeCount;
		break;
	}
}

- (id)changeCountTokenForSaveOperation:(UIDocumentSaveOperation)saveOperation
{
	return [NSNumber numberWithInteger:_changeCount];
}

- (void)updateChangeCountWithToken:(id)token forSaveOperation:(UIDocumentSaveOperation)saveOperation
{
	_savedChangeCount = [token integerValue];
}

- (NSUndoManager *)undoManager
{
	if (_undoManager == nil)
		[self setUndoManager:[[NSUndoManager alloc] init]];
	return _undoManager;
}

- (void)setUndoManager:(NSUndoManager *)manager
{
	NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
	NSArray *names = [NSArray arrayWithObjects:NSUndoManagerDidCloseUndoGroupNotification,
	                                           NSUndoManagerDidUndoChangeNotification,
	                                           NSUndoManagerDidRedoChangeNotification, nil];
	if (_undoManager != nil)
		for (NSString *name in names)
			[center removeObserver:self name:name object:_undoManager];
	_undoManager = manager;
	if (manager != nil)
		for (NSString *name in names)
			[center addObserver:self selector:@selector(_undoManagerDidChange:) name:name object:manager];
}

- (void)_undoManagerDidChange:(NSNotification *)notification
{
	NSUndoManager *manager = [notification object];
	if ([[notification name] isEqualToString:NSUndoManagerDidUndoChangeNotification])
		[self updateChangeCount:UIDocumentChangeUndone];
	else if ([[notification name] isEqualToString:NSUndoManagerDidRedoChangeNotification])
		[self updateChangeCount:UIDocumentChangeRedone];
	/* A top-level group closing is one change. */
	else if (![manager isUndoing] && ![manager isRedoing] && [manager groupingLevel] == 0)
		[self updateChangeCount:UIDocumentChangeDone];
}

#pragma mark - Overridable reading and writing

- (id)contentsForType:(NSString *)typeName error:(NSError **)outError
{
	[NSException raise:NSInternalInconsistencyException
	            format:@"%@ must override -contentsForType:error:", [self class]];
	return nil;
}

- (BOOL)loadFromContents:(id)contents ofType:(NSString *)typeName error:(NSError **)outError
{
	[NSException raise:NSInternalInconsistencyException
	            format:@"%@ must override -loadFromContents:ofType:error:", [self class]];
	return NO;
}

- (NSString *)savingFileType
{
	return [self fileType];
}

- (NSString *)fileNameExtensionForType:(NSString *)typeName saveOperation:(UIDocumentSaveOperation)saveOperation
{
	return typeName != nil ? [[UTType typeWithIdentifier:typeName] preferredFilenameExtension] : nil;
}

- (NSDictionary *)fileAttributesToWriteToURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation
                                       error:(NSError **)outError
{
	return [NSDictionary dictionary];
}

/* Reads the file and hands its contents to -loadFromContents:ofType:error: on
 * the main thread. */
- (BOOL)readFromURL:(NSURL *)url error:(NSError **)outError
{
	__block BOOL success = NO;
	__block NSError *failure = nil;
	NSFileCoordinator *coordinator = [[NSFileCoordinator alloc] initWithFilePresenter:self];
	NSError *coordinationError = nil;
	[coordinator coordinateReadingItemAtURL:url options:0 error:&coordinationError byAccessor:^(NSURL *newURL) {
		NSError *error = nil;
		BOOL directory = NO;
		id contents = nil;
		if ([[NSFileManager defaultManager] fileExistsAtPath:[newURL path] isDirectory:&directory] && directory)
			contents = [[NSFileWrapper alloc] initWithURL:newURL options:NSFileWrapperReadingImmediate error:&error];
		else
			contents = [NSData dataWithContentsOfURL:newURL options:0 error:&error];
		if (contents != nil) {
			NSDictionary *attributes = [[NSFileManager defaultManager] attributesOfItemAtPath:[newURL path] error:NULL];
			void (^load)(void) = ^{
				NSError *loadError = nil;
				success = [self loadFromContents:contents ofType:[self fileType] error:&loadError];
				failure = loadError;
				[self setFileModificationDate:[attributes fileModificationDate]];
			};
			if ([NSThread isMainThread])
				load();
			else
				dispatch_sync(dispatch_get_main_queue(), load);
		} else {
			failure = error;
		}
	}];
	if (!success && outError != NULL)
		*outError = failure ?: coordinationError;
	return success;
}

- (BOOL)writeContents:(id)contents toURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation
  originalContentsURL:(NSURL *)originalContentsURL error:(NSError **)outError
{
	if ([contents isKindOfClass:[NSFileWrapper class]])
		return [contents writeToURL:url options:NSFileWrapperWritingAtomic
		        originalContentsURL:originalContentsURL error:outError];
	if ([contents isKindOfClass:[NSData class]])
		return [contents writeToURL:url options:NSDataWritingAtomic error:outError];
	if (outError != NULL)
		*outError = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil];
	return NO;
}

/* Writes beside the destination and replaces it, so that a failed save leaves
 * the previous file. */
- (BOOL)writeContents:(id)contents andAttributes:(NSDictionary *)additionalFileAttributes safelyToURL:(NSURL *)url
     forSaveOperation:(UIDocumentSaveOperation)saveOperation error:(NSError **)outError
{
	NSFileManager *manager = [NSFileManager defaultManager];
	NSURL *target = url;
	BOOL replacing = saveOperation == UIDocumentSaveForOverwriting && [manager fileExistsAtPath:[url path]];
	if (replacing) {
		NSString *name = [NSString stringWithFormat:@".%@.%@", [url lastPathComponent], [[NSUUID UUID] UUIDString]];
		target = [[url URLByDeletingLastPathComponent] URLByAppendingPathComponent:name];
	}
	BOOL success = [self writeContents:contents toURL:target forSaveOperation:saveOperation
	               originalContentsURL:replacing ? url : nil error:outError];
	if (success && [additionalFileAttributes count] > 0)
		success = [manager setAttributes:additionalFileAttributes ofItemAtPath:[target path] error:outError];
	if (success && replacing)
		success = [manager replaceItemAtURL:url withItemAtURL:target backupItemName:nil options:0
		                   resultingItemURL:NULL error:outError];
	if (!success && replacing)
		[manager removeItemAtURL:target error:NULL];
	return success;
}

#pragma mark - Errors

- (void)handleError:(NSError *)error userInteractionPermitted:(BOOL)userInteractionPermitted
{
	[self finishedHandlingError:error recovered:NO];
}

- (void)finishedHandlingError:(NSError *)error recovered:(BOOL)recovered {}
- (void)userInteractionNoLongerPermittedForError:(NSError *)error {}

- (void)_report:(NSError *)error
{
	if (error != nil)
		[self handleError:error userInteractionPermitted:YES];
}

#pragma mark - User activity

- (NSUserActivity *)userActivity { return _userActivity; }

- (void)setUserActivity:(NSUserActivity *)activity
{
	_userActivity = activity;
	if (activity != nil)
		[self updateUserActivityState:activity];
}

/* The document puts its URL into the activity, under Foundation's
 * NSUserActivityDocumentURLKey (Darling's Foundation lacks the constant). */
- (void)updateUserActivityState:(NSUserActivity *)userActivity
{
	[userActivity addUserInfoEntriesFromDictionary:
		[NSDictionary dictionaryWithObject:[self fileURL] forKey:@"NSUserActivityDocumentURL"]];
}

- (void)restoreUserActivityState:(NSUserActivity *)userActivity {}

#pragma mark - Opening, saving, closing

- (void)performAsynchronousFileAccessUsingBlock:(void (^)(void))block
{
	[_accessQueue addOperationWithBlock:block];
}

static NSOperationQueue *callerQueue(void)
{
	return [NSOperationQueue currentQueue] ?: [NSOperationQueue mainQueue];
}

- (void)_becomeOpen
{
	[self _setState:0 clear:UIDocumentStateClosed | UIDocumentStateSavingError];
	if (!_presenting) {
		_presenting = YES;
		[NSFileCoordinator addFilePresenter:self];
	}
	[self _updateConflictState];
	if (_autosaveTimer == nil) {
		__weak UIDocument *weakSelf = self;
		_autosaveTimer = [NSTimer timerWithTimeInterval:autosaveInterval repeats:YES block:^(NSTimer *timer) {
			[weakSelf autosaveWithCompletionHandler:nil];
		}];
		[[NSRunLoop mainRunLoop] addTimer:_autosaveTimer forMode:NSRunLoopCommonModes];
	}
}

- (void)openWithCompletionHandler:(void (^)(BOOL success))completionHandler
{
	NSOperationQueue *queue = callerQueue();
	[self performAsynchronousFileAccessUsingBlock:^{
		NSError *error = nil;
		BOOL success = [self readFromURL:[self fileURL] error:&error];
		[queue addOperationWithBlock:^{
			if (success)
				[self _becomeOpen];
			else
				[self _report:error];
			if (completionHandler != nil)
				completionHandler(success);
		}];
	}];
}

- (void)revertToContentsOfURL:(NSURL *)url completionHandler:(void (^)(BOOL success))completionHandler
{
	NSOperationQueue *queue = callerQueue();
	[self performAsynchronousFileAccessUsingBlock:^{
		NSError *error = nil;
		BOOL success = [self readFromURL:url error:&error];
		[queue addOperationWithBlock:^{
			if (success) {
				[self->_undoManager removeAllActions];
				[self updateChangeCount:UIDocumentChangeCleared];
			} else {
				[self _report:error];
			}
			if (completionHandler != nil)
				completionHandler(success);
		}];
	}];
}

- (void)saveToURL:(NSURL *)url forSaveOperation:(UIDocumentSaveOperation)saveOperation
  completionHandler:(void (^)(BOOL success))completionHandler
{
	NSOperationQueue *queue = callerQueue();
	id token = [self changeCountTokenForSaveOperation:saveOperation];
	NSError *error = nil;
	id contents = [self contentsForType:[self savingFileType] error:&error];
	NSDictionary *attributes = contents != nil
		? [self fileAttributesToWriteToURL:url forSaveOperation:saveOperation error:&error] : nil;
	void (^finish)(BOOL, NSError *) = ^(BOOL success, NSError *failure) {
		if (success) {
			[self updateChangeCountWithToken:token forSaveOperation:saveOperation];
			[self _setFileURL:url];
			NSDictionary *written = [[NSFileManager defaultManager] attributesOfItemAtPath:[url path] error:NULL];
			[self setFileModificationDate:[written fileModificationDate]];
			if (self->_userActivity != nil)
				[self updateUserActivityState:self->_userActivity];
			[self _becomeOpen];
		} else {
			[self _setState:UIDocumentStateSavingError clear:0];
			[self _report:failure];
		}
		if (completionHandler != nil)
			completionHandler(success);
	};
	if (contents == nil || attributes == nil) {
		[queue addOperationWithBlock:^{ finish(NO, error); }];
		return;
	}
	[self performAsynchronousFileAccessUsingBlock:^{
		__block BOOL success = NO;
		__block NSError *failure = nil;
		NSFileCoordinator *coordinator = [[NSFileCoordinator alloc] initWithFilePresenter:self];
		NSError *coordinationError = nil;
		NSFileCoordinatorWritingOptions options =
			saveOperation == UIDocumentSaveForOverwriting ? NSFileCoordinatorWritingForReplacing : 0;
		[coordinator coordinateWritingItemAtURL:url options:options error:&coordinationError
		                             byAccessor:^(NSURL *newURL) {
			NSError *writeError = nil;
			success = [self writeContents:contents andAttributes:attributes safelyToURL:newURL
			             forSaveOperation:saveOperation error:&writeError];
			failure = writeError;
		}];
		[queue addOperationWithBlock:^{ finish(success, failure ?: coordinationError); }];
	}];
}

- (void)autosaveWithCompletionHandler:(void (^)(BOOL success))completionHandler
{
	UIDocumentState state = [self documentState];
	if ((state & UIDocumentStateClosed) == 0 && [self hasUnsavedChanges]) {
		[self saveToURL:[self fileURL] forSaveOperation:UIDocumentSaveForOverwriting
		    completionHandler:completionHandler];
	} else if (completionHandler != nil) {
		[callerQueue() addOperationWithBlock:^{ completionHandler(YES); }];
	}
}

- (void)closeWithCompletionHandler:(void (^)(BOOL success))completionHandler
{
	[self autosaveWithCompletionHandler:^(BOOL success) {
		[self->_autosaveTimer invalidate];
		self->_autosaveTimer = nil;
		if (self->_presenting) {
			self->_presenting = NO;
			[NSFileCoordinator removeFilePresenter:self];
		}
		[self _setState:UIDocumentStateClosed clear:0];
		if (completionHandler != nil)
			completionHandler(success);
	}];
}

- (void)_applicationWillResign:(NSNotification *)notification
{
	[self autosaveWithCompletionHandler:nil];
}

#pragma mark - NSFilePresenter

- (NSURL *)presentedItemURL { return [self fileURL]; }
- (NSOperationQueue *)presentedItemOperationQueue { return _presenterQueue; }

- (void)savePresentedItemChangesWithCompletionHandler:(void (^)(NSError *errorOrNil))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{
		[self autosaveWithCompletionHandler:^(BOOL success) {
			completionHandler(success ? nil : [NSError errorWithDomain:NSCocoaErrorDomain
			                                                      code:NSFileWriteUnknownError userInfo:nil]);
		}];
	});
}

- (void)accommodatePresentedItemDeletionWithCompletionHandler:(void (^)(NSError *errorOrNil))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{
		/* The file is going: discard changes instead of writing it back. */
		[self updateChangeCount:UIDocumentChangeCleared];
		[self closeWithCompletionHandler:^(BOOL success) { completionHandler(nil); }];
	});
}

- (void)presentedItemDidMoveToURL:(NSURL *)newURL
{
	[self _setFileURL:newURL];
}

/* Another writer changed the file: read it again. */
- (void)presentedItemDidChange
{
	dispatch_async(dispatch_get_main_queue(), ^{
		NSDictionary *attributes = [[NSFileManager defaultManager]
			attributesOfItemAtPath:[[self fileURL] path] error:NULL];
		NSDate *date = [attributes fileModificationDate];
		if (date != nil && ![date isEqualToDate:[self fileModificationDate]]
		    && ([self documentState] & UIDocumentStateClosed) == 0)
			[self revertToContentsOfURL:[self fileURL] completionHandler:nil];
	});
}

- (void)presentedItemDidGainVersion:(NSFileVersion *)version { [self _updateConflictState]; }
- (void)presentedItemDidLoseVersion:(NSFileVersion *)version { [self _updateConflictState]; }
- (void)presentedItemDidResolveConflictVersion:(NSFileVersion *)version { [self _updateConflictState]; }

@end
