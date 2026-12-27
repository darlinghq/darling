/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <AppKit/NSView.h>
#import <ContactsUI/CNContactPickerDelegate.h>

NS_ASSUME_NONNULL_BEGIN

// A popover to choose a contact, or one of its values.
API_AVAILABLE(macos(10.11))
@interface CNContactPicker : NSObject

// The values to choose from. Without any, a contact is chosen.
@property (copy) NSArray<NSString *> *displayedKeys;
@property (weak, nullable) id<CNContactPickerDelegate> delegate;

- (void)showRelativeToRect:(NSRect)positioningRect ofView:(NSView *)positioningView preferredEdge:(NSRectEdge)preferredEdge;
- (void)close;

@end

NS_ASSUME_NONNULL_END
