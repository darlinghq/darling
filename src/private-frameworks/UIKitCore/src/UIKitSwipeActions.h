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

typedef UISwipeActionsConfiguration * _Nullable (^_UIKitSwipeProvider)(NSIndexPath *path, BOOL leading);

@interface UITableViewRowAction (UIKitLists)
- (void (^)(UITableViewRowAction *, NSIndexPath *))_rowHandler;
@end

/* Swipe actions of the rows of one table or collection view. */
@interface _UIKitSwipeController : NSObject
- (instancetype)initWithView:(UIScrollView *)view provider:(_UIKitSwipeProvider)provider;
/* Shows a configuration's actions on a cell without a gesture. */
- (void)open:(UISwipeActionsConfiguration *)configuration atIndexPath:(NSIndexPath *)path leading:(BOOL)leading;
- (void)close;
@property (nullable, nonatomic, readonly) NSIndexPath *openIndexPath;
/* Called with the path whose swipe began or ended. */
@property (nullable, nonatomic, copy) void (^willBegin)(NSIndexPath *path);
@property (nullable, nonatomic, copy) void (^didEnd)(NSIndexPath * _Nullable path);
@end

NS_ASSUME_NONNULL_END
