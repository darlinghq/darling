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
// the bundle's Info.plist.

@interface LSRecord : NSObject <NSSecureCoding, NSCopying>
{
@private
	// declared here: the 32-bit Objective-C runtime has no instance variables in an @implementation block
	NSURL *_URL;
}
@property (nonatomic, readonly, copy) NSURL *URL;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface LSBundleRecord : LSRecord
@property (nonatomic, readonly, nullable, copy) NSString *bundleIdentifier;
@property (nonatomic, readonly, nullable, copy) NSString *bundleVersion;
@property (nonatomic, readonly, nullable, copy) NSURL *executableURL;
@property (nonatomic, readonly, nullable, copy) NSString *minimumSystemVersion;
// The file name of the bundle without its extension (as -[LSBundleProxy localizedName])
@property (nonatomic, readonly, copy) NSString *localizedName;
@end

@interface LSApplicationRecord : LSBundleRecord
// nil with NSOSStatusErrorDomain kLSApplicationNotFoundErr when no application has the identifier or the URL is not one
- (nullable instancetype)initWithBundleIdentifier:(NSString *)bundleIdentifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError * _Nullable *)outError;
- (nullable instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError * _Nullable *)outError;
// Placeholders (applications being installed) do not exist here
@property (nonatomic, readonly) BOOL isPlaceholder;
@end

NS_ASSUME_NONNULL_END

#endif
