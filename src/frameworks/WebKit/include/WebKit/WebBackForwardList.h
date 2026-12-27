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

@class WebHistoryItem;
@class WebBackForwardListPrivate;

@interface WebBackForwardList : NSObject {
@private
    WebBackForwardListPrivate *_private;
}
- (void)addItem:(WebHistoryItem *)item;
- (void)goBack;
- (void)goForward;
- (void)goToItem:(WebHistoryItem *)item;
- (WebHistoryItem *)backItem;
- (WebHistoryItem *)currentItem;
- (WebHistoryItem *)forwardItem;
- (NSArray *)backListWithLimit:(int)limit;
- (NSArray *)forwardListWithLimit:(int)limit;
- (int)backListCount;
- (int)forwardListCount;
- (BOOL)containsItem:(WebHistoryItem *)item;
- (WebHistoryItem *)itemAtIndex:(int)index;
- (int)capacity;
- (void)setCapacity:(int)capacity;
@end
