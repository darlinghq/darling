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

#import <PhotosUI/PHPicker.h>

// A file that the picker shows.
@interface _PHPickerItem : NSObject {
@public
    NSURL *_url;
    NSString *_type;
    NSDate *_date;
    BOOL _video;
    NSImage *_thumbnail;
    BOOL _thumbnailRequested;
}
@end

// The image and video files in the folder and below it that match the filter, newest first. Stops when the progress is
// cancelled.
NSArray<_PHPickerItem *> *PHPickerItemsInFolder(NSURL *folder, PHPickerFilter *filter, NSProgress *progress);
