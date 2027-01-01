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
 * UIManagedDocument: a UIDocument package holding a Core Data store.  UIKitCore
 * does not link CoreData; the classes are looked up at run time.
 */
#import "UIKitPrivate.h"
#import <CoreData/CoreData.h>

#define CD(name) NSClassFromString(@#name)

@implementation UIManagedDocument {
	NSManagedObjectContext *_context;
	NSManagedObjectModel *_model;
	NSString *_modelConfiguration;
	NSDictionary *_storeOptions;
	NSPersistentStore *_store;
}

+ (NSString *)persistentStoreName
{
	return @"persistentStore";
}

- (NSManagedObjectModel *)managedObjectModel
{
	if (_model == nil)
		_model = [CD(NSManagedObjectModel) mergedModelFromBundles:nil];
	return _model;
}

- (NSManagedObjectContext *)managedObjectContext
{
	if (_context == nil && CD(NSManagedObjectContext) != nil) {
		NSPersistentStoreCoordinator *coordinator = [[CD(NSPersistentStoreCoordinator) alloc]
			initWithManagedObjectModel:[self managedObjectModel]];
		_context = [[CD(NSManagedObjectContext) alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
		[_context setPersistentStoreCoordinator:coordinator];
		[_context setUndoManager:[self undoManager]];
	}
	return _context;
}

- (NSDictionary *)persistentStoreOptions { return _storeOptions; }
- (void)setPersistentStoreOptions:(NSDictionary *)options { _storeOptions = [options copy]; }
- (NSString *)modelConfiguration { return _modelConfiguration; }
- (void)setModelConfiguration:(NSString *)configuration { _modelConfiguration = [configuration copy]; }

- (NSString *)persistentStoreTypeForFileType:(NSString *)fileType
{
	/* The value of NSSQLiteStoreType, without linking CoreData. */
	return @"SQLite";
}

- (BOOL)configurePersistentStoreCoordinatorForURL:(NSURL *)storeURL ofType:(NSString *)fileType
                               modelConfiguration:(NSString *)configuration
                                     storeOptions:(NSDictionary *)storeOptions error:(NSError **)error
{
	_store = [[[self managedObjectContext] persistentStoreCoordinator]
		addPersistentStoreWithType:[self persistentStoreTypeForFileType:fileType]
		             configuration:configuration URL:storeURL options:storeOptions error:error];
	return _store != nil;
}

- (NSURL *)_storeURLInDocument:(NSURL *)url
{
	return [[url URLByAppendingPathComponent:@"StoreContent"]
		URLByAppendingPathComponent:[[self class] persistentStoreName]];
}

- (BOOL)_openStoreAtDocumentURL:(NSURL *)url error:(NSError **)outError
{
	if (_store != nil)
		return YES;
	return [self configurePersistentStoreCoordinatorForURL:[self _storeURLInDocument:url] ofType:[self fileType]
	                                    modelConfiguration:_modelConfiguration storeOptions:_storeOptions
	                                                 error:outError];
}

- (BOOL)readFromURL:(NSURL *)url error:(NSError **)outError
{
	__block BOOL success = NO;
	__block NSError *failure = nil;
	void (^open)(void) = ^{
		NSError *error = nil;
		success = [self _openStoreAtDocumentURL:url error:&error]
		          && [self readAdditionalContentFromURL:url error:&error];
		failure = error;
	};
	if ([NSThread isMainThread])
		open();
	else
		dispatch_sync(dispatch_get_main_queue(), open);
	if (!success && outError != NULL)
		*outError = failure;
	return success;
}

/* Subclasses keep content outside Core Data in the document package. */
- (BOOL)readAdditionalContentFromURL:(NSURL *)absoluteURL error:(NSError **)error { return YES; }
- (id)additionalContentForURL:(NSURL *)absoluteURL error:(NSError **)error { return nil; }

- (BOOL)writeAdditionalContent:(id)content toURL:(NSURL *)absoluteURL
           originalContentsURL:(NSURL *)absoluteOriginalContentsURL error:(NSError **)error
{
	return YES;
}

- (id)contentsForType:(NSString *)typeName error:(NSError **)outError
{
	/* Core Data writes the store itself; without additional content this
	 * is only a token. */
	return [self additionalContentForURL:[self fileURL] error:outError] ?: [NSNull null];
}

- (BOOL)loadFromContents:(id)contents ofType:(NSString *)typeName error:(NSError **)outError
{
	return YES;
}

- (BOOL)writeContents:(id)contents andAttributes:(NSDictionary *)attributes safelyToURL:(NSURL *)url
     forSaveOperation:(UIDocumentSaveOperation)saveOperation error:(NSError **)outError
{
	__block BOOL success = NO;
	__block NSError *failure = nil;
	void (^save)(void) = ^{
		NSError *error = nil;
		NSURL *directory = [url URLByAppendingPathComponent:@"StoreContent"];
		success = [[NSFileManager defaultManager] createDirectoryAtURL:directory withIntermediateDirectories:YES
		                                                     attributes:nil error:&error]
		          && [self _openStoreAtDocumentURL:url error:&error]
		          && [[self managedObjectContext] save:&error]
		          && (contents == [NSNull null]
		              || [self writeAdditionalContent:contents toURL:url
		                          originalContentsURL:[self fileURL] error:&error]);
		failure = error;
	};
	if ([NSThread isMainThread])
		save();
	else
		dispatch_sync(dispatch_get_main_queue(), save);
	if (success && [attributes count] > 0)
		success = [[NSFileManager defaultManager] setAttributes:attributes ofItemAtPath:[url path] error:&failure];
	if (!success && outError != NULL)
		*outError = failure;
	return success;
}

@end
