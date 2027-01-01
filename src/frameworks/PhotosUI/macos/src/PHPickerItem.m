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

#import "PHPickerInternal.h"
#import "PHPickerItem.h"
#import <CoreServices/CoreServices.h>

@implementation _PHPickerItem
@end

static _PHPickerItem *ItemOfFile(NSURL *url, PHPickerFilter *filter)
{
    NSNumber *directory = nil;
    if (url.pathExtension.length == 0 || ([url getResourceValue:&directory forKey:NSURLIsDirectoryKey error:NULL] && directory.boolValue))
        return nil;
    NSString *type = CFBridgingRelease(UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, (__bridge CFStringRef)url.pathExtension, NULL));
    if (type == nil)
        return nil;
    BOOL image = UTTypeConformsTo((__bridge CFStringRef)type, kUTTypeImage);
    BOOL video = UTTypeConformsTo((__bridge CFStringRef)type, kUTTypeMovie);
    if (!(image || video) || (filter != nil && ![filter _matchesImage:image video:video]))
        return nil;
    NSDate *date = nil;
    [url getResourceValue:&date forKey:NSURLContentModificationDateKey error:NULL];
    _PHPickerItem *item = [_PHPickerItem new];
    item->_url = url;
    item->_type = type;
    item->_date = date ?: NSDate.distantPast;
    item->_video = video;
    return item;
}

NSArray<_PHPickerItem *> *PHPickerItemsInFolder(NSURL *folder, PHPickerFilter *filter, NSProgress *progress)
{
    NSMutableArray *items = [NSMutableArray array];
    NSDirectoryEnumerator *files = [NSFileManager.defaultManager enumeratorAtURL:folder
                                                      includingPropertiesForKeys:@[NSURLIsDirectoryKey, NSURLContentModificationDateKey]
                                                                         options:NSDirectoryEnumerationSkipsHiddenFiles | NSDirectoryEnumerationSkipsPackageDescendants
                                                                    errorHandler:^BOOL(NSURL *url, NSError *error) { return YES; }];
    for (BOOL more = YES; more && !progress.cancelled;) {
        @autoreleasepool {
            NSURL *url = files.nextObject;
            _PHPickerItem *item = url ? ItemOfFile(url, filter) : nil;
            if (item != nil)
                [items addObject:item];
            more = url != nil;
        }
    }
    [items sortUsingComparator:^(_PHPickerItem *a, _PHPickerItem *b) { return [b->_date compare:a->_date]; }];
    return items;
}
