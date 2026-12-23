/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <Foundation/Foundation.h>

@class ITLibArtwork;
@class ITLibMediaItem;
@class ITLibPlaylist;

// Numbers as in Apple's public declaration.
typedef NS_ENUM(NSUInteger, ITLibInitOptions) {
    ITLibInitOptionNone = 0,
    ITLibInitOptionLazyLoadData = 1,
} API_UNAVAILABLE(ios);

extern NSNotificationName const ITLibraryDidChangeNotification;

API_AVAILABLE(macos(10.13))
@interface ITLibrary : NSObject

// Unavailable as in Apple's public declaration.
- (nonnull instancetype)init NS_UNAVAILABLE;

+ (nullable instancetype)libraryWithAPIVersion:(nonnull NSString *)requestedAPIVersion
    error:(NSError * _Nullable * _Nullable)error;
+ (nullable instancetype)libraryWithAPIVersion:(nonnull NSString *)requestedAPIVersion
    options:(ITLibInitOptions)options error:(NSError * _Nullable * _Nullable)error API_AVAILABLE(macos(10.14));

- (nullable instancetype)initWithAPIVersion:(nonnull NSString *)requestedAPIVersion
    error:(NSError * _Nullable * _Nullable)error;
- (nullable instancetype)initWithAPIVersion:(nonnull NSString *)requestedAPIVersion
    options:(ITLibInitOptions)options error:(NSError * _Nullable * _Nullable)error
    API_AVAILABLE(macos(10.14)) NS_DESIGNATED_INITIALIZER;

@property (nonatomic, retain, readonly, nonnull) NSArray<ITLibMediaItem *> *allMediaItems;
@property (nonatomic, retain, readonly, nonnull) NSArray<ITLibPlaylist *> *allPlaylists;
@property (nonatomic, copy, readonly, nullable) NSURL *mediaFolderLocation;

- (BOOL)reloadData;
- (void)unloadData API_AVAILABLE(macos(10.14));
- (nullable ITLibArtwork *)artworkForMediaFile:(nonnull NSURL *)mediaFileURL;

@end
