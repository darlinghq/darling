/*
 * This file is part of Darling.
 *
 * Copyright (C) 2023 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import <CloudKit/CKContainer.h>
#import <CloudKit/CKContainerID.h>
#import <CloudKit/CKContainerOptions.h>

typedef void (^CKContainerDeviceIDCompletionHandler)(NSString* deviceID, NSError* error);

@interface CKContainer (Private)

- (instancetype)initWithContainerID:(CKContainerID *)containerID options:(CKContainerOptions *)options;
@property (nonatomic, readonly, strong) CKContainerID *containerID;
@property (nonatomic, readonly, strong) CKContainerOptions *options;

- (void)fetchCurrentDeviceIDWithCompletionHandler: (CKContainerDeviceIDCompletionHandler)completionHandler;

@end
