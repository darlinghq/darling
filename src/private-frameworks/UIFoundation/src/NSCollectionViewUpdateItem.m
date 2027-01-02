/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/NSCollectionViewUpdateItem.h>
#import "NSCollectionViewLayoutPrivate.h"

@implementation NSCollectionViewUpdateItem

@synthesize indexPathBeforeUpdate = _indexPathBeforeUpdate;
@synthesize indexPathAfterUpdate = _indexPathAfterUpdate;
@synthesize updateAction = _updateAction;

- (instancetype) init {
    return [self _initWithAction: NSCollectionUpdateActionInsert before: nil after: nil];
}

- (instancetype) _initWithAction: (NSCollectionUpdateAction) action
                          before: (NSIndexPath *) before after: (NSIndexPath *) after {
    if ((self = [super init])) {
        _updateAction = action;
        _indexPathBeforeUpdate = [before copy];
        _indexPathAfterUpdate = [after copy];
    }
    return self;
}

- (void) dealloc {
    [_indexPathBeforeUpdate release];
    [_indexPathAfterUpdate release];
    [super dealloc];
}

@end
