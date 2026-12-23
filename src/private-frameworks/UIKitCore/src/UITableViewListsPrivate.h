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
#import "UIKitSwipeActions.h"

NS_ASSUME_NONNULL_BEGIN

/* The parts of UITableView that UITableView.m hooks into; the state is in
 * UITableView+Lists.m. */
@interface UITableView (ListsHooks)
/* A cell that dequeue should hand back while it is being reconfigured. */
- (nullable UITableViewCell *)_reconfiguringCellFor:(NSString *)identifier indexPath:(NSIndexPath *)path;
/* A cell made from a registered nib, or nil. */
- (nullable id)_nibViewFor:(NSString *)identifier header:(BOOL)header;
- (void)_configureCell:(UITableViewCell *)cell atIndexPath:(NSIndexPath *)path;
- (void)_layoutLists;
- (void)_editingChanged:(BOOL)animated;
@end

@interface UITableViewCell (ListsEditing)
/* Shows or hides the editing controls; path is nil when not shown in a table. */
- (void)_setEditingStyle:(UITableViewCellEditingStyle)style reorder:(BOOL)reorder indent:(BOOL)indent table:(nullable UITableView *)table;
@end

NS_ASSUME_NONNULL_END
