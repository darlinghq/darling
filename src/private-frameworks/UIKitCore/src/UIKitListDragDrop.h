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
#import "UIKitListsPrivate.h"

NS_ASSUME_NONNULL_BEGIN

/* Connects the drag and drop delegates of a table or collection view to the
 * drag and drop interactions of the view. */
@interface _UIKitListDragDrop : NSObject <UIDragInteractionDelegate, UIDropInteractionDelegate>
- (instancetype)initWithView:(UIScrollView *)view;
@property (nullable, nonatomic, weak) id dragDelegate;
@property (nullable, nonatomic, weak) id dropDelegate;
@property (nonatomic) BOOL dragInteractionEnabled;
@property (nonatomic, readonly) BOOL hasActiveDrag;
@property (nonatomic, readonly) BOOL hasActiveDrop;
@end

NS_ASSUME_NONNULL_END
