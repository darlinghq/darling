/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

@interface SimDiskImageManager : NSObject {
    NSString *_developerDirectory;
@private
    NSMutableDictionary *_diskImagesUpdatedHandlers;
    unsigned long long _nextDiskImagesUpdatedToken;
}

+ (instancetype)sharedManager;

@property (copy) NSString *developerDirectory;

// There are no simulator disk images: the handler runs on the queue (a global queue when nil) with no images and no error.
- (void)listDiskImagesOnCompletionQueue:(dispatch_queue_t)queue completionHandler:(id)completionHandler;
- (unsigned long long)registerDiskImagesUpdatedHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler;
- (BOOL)unregisterDiskImagesUpdatedHandler:(unsigned long long)token error:(NSError **)error;

@end
