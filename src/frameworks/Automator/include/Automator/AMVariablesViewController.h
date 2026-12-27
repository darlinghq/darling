/*
 This file is part of Darling.

 Copyright (C) 2026 Darling contributors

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

#import <AppKit/AppKit.h>

@interface AMVariablesViewController : NSViewController <NSTokenFieldCellDelegate>
{
    NSTableView *__tableView;
    NSArrayController *__arrayController;
}

@property (assign) NSTableView *_tableView;
@property (assign) NSArrayController *_arrayController;
@property (readonly, assign) NSArrayController *arrayController;
@property (readonly, assign, nonatomic) id variableController;

- (void)reloadData;
- (void)selectVariable:(id)sender;
- (void)doDoubleClickInTableView:(id)sender;
- (void)makeNewVariable:(id)sender;

@end
