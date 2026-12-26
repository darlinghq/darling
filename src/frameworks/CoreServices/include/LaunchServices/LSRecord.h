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

#ifndef LSRECORD_H_
#define LSRECORD_H_
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Record classes of the LaunchServices database. They are not in the macOS SDK (Apple callers may send selectors these
// lack); here a record is read from the bundle on disk: it is made for a bundle that exists, and its values are those of
// the bundle's Info.plist. Include this header for them: the LaunchServices umbrella leaves it out, because it imports
// Foundation, whose headers import CoreServices.

@interface LSRecord : NSObject <NSSecureCoding, NSCopying>
{
@private
	// declared here: the 32-bit Objective-C runtime has no instance variables in an @implementation block
	NSURL *_URL;
}
@property (nonatomic, readonly, copy) NSURL *URL;
// An opaque identifier of the record that stays the same across processes while its bundle stays registered. nil for a
// record that is not registered, and for every record class other than LSApplicationRecord.
@property (nonatomic, readonly, nullable) NSData *persistentIdentifier;
- (instancetype)init NS_UNAVAILABLE;
@end

// Values of a property list that are checked for their class
@interface LSPropertyList : NSObject
{
@private
	NSDictionary *_dictionary;
}
// nil when the value has another class; Nil accepts any
- (nullable id)objectForKey:(NSString *)key ofClass:(nullable Class)valueClass;
@end

@interface LSBundleRecord : LSRecord
{
@private
	LSPropertyList *_entitlements;
}
// A new LSApplicationRecord of the main bundle for each call, and nil when that isn't an application
+ (nullable LSBundleRecord *)bundleRecordForCurrentProcess;
@property (nonatomic, readonly, nullable, copy) NSString *bundleIdentifier;
@property (nonatomic, readonly, nullable, copy) NSString *bundleVersion;
@property (nonatomic, readonly, nullable, copy) NSURL *executableURL;
@property (nonatomic, readonly, nullable, copy) NSString *minimumSystemVersion;
// The file name of the bundle without its extension (as -[LSBundleProxy localizedName])
@property (nonatomic, readonly, copy) NSString *localizedName;
// The entitlements the executable is signed with; an empty list when it has none
@property (nonatomic, readonly) LSPropertyList *entitlements;
@end

@interface LSApplicationRecord : LSBundleRecord
{
@private
	// declared here, like _URL, for the 32-bit Objective-C runtime
	NSData *_persistentIdentifier;
}
// nil with NSOSStatusErrorDomain kLSApplicationNotFoundErr when no application has the identifier. For a URL: nil with
// fnfErr when nothing exists there, kLSNotAnApplicationErr when the item is not an .app directory, and no error for a
// URL that is not a file URL.
- (nullable instancetype)initWithBundleIdentifier:(NSString *)bundleIdentifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError * _Nullable *)outError;
- (nullable instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError * _Nullable *)outError;
// Placeholders (applications being installed) do not exist here
@property (nonatomic, readonly) BOOL isPlaceholder;
// nil when the identifier is not one of a registered application
- (nullable instancetype)initWithPersistentIdentifier:(NSData *)identifier;
// The extensions in the PlugIns directory of an application that is registered
- (NSArray *)applicationExtensionRecords;
@end

@interface LSApplicationExtensionRecord : LSBundleRecord
{
@private
	LSApplicationRecord *_containingBundleRecord;
}
@property (nonatomic, readonly, nullable) LSApplicationRecord *containingBundleRecord;
@property (nonatomic, readonly, nullable) NSString *effectiveBundleIdentifier;
// nil with kLSApplicationNotFoundErr when the URL or the identifier is not that of an extension of a registered application
- (nullable instancetype)initWithURL:(NSURL *)url error:(NSError * _Nullable *)error;
- (nullable instancetype)initWithURL:(NSURL *)url requireValid:(BOOL)requireValid error:(NSError * _Nullable *)error;
- (nullable instancetype)initWithBundleIdentifier:(NSString *)identifier error:(NSError * _Nullable *)error;
- (nullable instancetype)initWithBundleIdentifier:(NSString *)identifier requireValid:(BOOL)requireValid error:(NSError * _Nullable *)error;
@end

NS_ASSUME_NONNULL_END

#endif
