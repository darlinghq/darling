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

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class CKContainer;
@class CKRecordID;
@class CKShare;

// Reports what the system sharing UI did with a share of a container. Darling has no system sharing UI and no
// iCloud sharing service, so nothing is ever shared or unshared that way: the blocks are kept but never called.
@interface CKSystemSharingUIObserver : NSObject {
@private
    CKContainer *_container;
    void (^_systemSharingUIDidSaveShareBlock)(CKRecordID *, CKShare * _Nullable, NSError * _Nullable);
    void (^_systemSharingUIDidStopSharingBlock)(CKRecordID *, NSError * _Nullable);
}

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)initWithContainer:(CKContainer *)container NS_DESIGNATED_INITIALIZER;

@property (copy, nullable) void (^systemSharingUIDidSaveShareBlock)(CKRecordID *recordID, CKShare * _Nullable share, NSError * _Nullable error) NS_REFINED_FOR_SWIFT;
@property (copy, nullable) void (^systemSharingUIDidStopSharingBlock)(CKRecordID *recordID, NSError * _Nullable error) NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END
