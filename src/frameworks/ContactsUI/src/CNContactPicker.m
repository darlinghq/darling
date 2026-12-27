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

#import <ContactsUI/CNContactPicker.h>
#import <ContactsUI/CNContactViewController.h>
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#import "CNContactText.h"

#if __LP64__

// A popover with a search field and a list. With displayedKeys, a click on a contact opens it and the values are chosen.
// Documented: https://developer.apple.com/documentation/contactsui/cncontactpicker
// QUIRK: the content is 419 x 456, -close tells the delegate both times before it returns, a second -close does
// nothing, and a view without a window raises NSInvalidArgumentException.
// Undocumented; black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/contactsui_picker.m
// GUESS: the popover closes after a choice, unless the delegate has shown it again, and when the user clicks elsewhere. It is not
// shown from -contactPickerWillClose:, and where the delegate shows it from -contactPickerDidClose: wins. The list is Darling's own.
// Typing in the search field needs a popover that can have the keyboard, which AppKit does not have yet.
@interface CNContactPicker () <NSPopoverDelegate, NSTableViewDataSource, NSTableViewDelegate, NSSearchFieldDelegate>
@end

@implementation CNContactPicker {
	NSArray *_displayedKeys;
	id _delegate; // weak
	NSPopover *_popover;
	NSTableView *_table;
	NSArray *_contacts; // all, sorted
	NSArray *_rows; // what the list shows: CNContact, or CNContactProperty below its contact
	NSString *_search;
	NSString *_openContact; // identifier
	NSSearchField *_searchField;
	NSUInteger _showings;
	BOOL _keptAlive; // retains itself while it is shown
	BOOL _closing;
}

- (void)dealloc
{
	[_popover setDelegate:nil];
	[_searchField setDelegate:nil];
	[_searchField release];
	[_table setDataSource:nil];
	[_table setDelegate:nil];
	[_table setTarget:nil];
	[_popover release];
	[_table release];
	[_displayedKeys release];
	[_contacts release];
	[_rows release];
	[_search release];
	[_openContact release];
	objc_storeWeak(&_delegate, nil);
	[super dealloc];
}

- (NSArray *)displayedKeys
{
	return [[_displayedKeys retain] autorelease];
}

- (void)setDisplayedKeys:(NSArray *)keys
{
	NSArray *copy = [keys copy];
	[_displayedKeys release];
	_displayedKeys = copy;
}

- (id<CNContactPickerDelegate>)delegate
{
	return objc_loadWeak(&_delegate);
}

- (void)setDelegate:(id<CNContactPickerDelegate>)delegate
{
	objc_storeWeak(&_delegate, delegate);
}

- (void)_loadContacts
{
	NSMutableArray *keys = [NSMutableArray arrayWithObjects:[CNContactFormatter descriptorForRequiredKeysForStyle:CNContactFormatterStyleFullName],
		[CNContact descriptorForAllComparatorKeys], CNContactEmailAddressesKey, CNContactPhoneNumbersKey, nil];
	for (NSString *key in _displayedKeys)
		if ([CNContact localizedStringForKey:key] != nil)
			[keys addObject:key];
	CNContactFetchRequest *request = [[[CNContactFetchRequest alloc] initWithKeysToFetch:keys] autorelease];
	[request setSortOrder:CNContactSortOrderUserDefault];
	NSMutableArray *contacts = [NSMutableArray array];
	NSError *error = nil;
	if (![[[[CNContactStore alloc] init] autorelease] enumerateContactsWithFetchRequest:request error:&error usingBlock:^(CNContact *contact, BOOL *stop) {
		[contacts addObject:contact];
	}])
		NSLog(@"CNContactPicker: the contacts cannot be read: %@", error);
	[_contacts release];
	_contacts = [contacts copy];
}

- (void)_updateRows
{
	NSMutableArray *rows = [NSMutableArray array];
	for (CNContact *contact in _contacts)
	{
		if ([_search length] && [CNUINameOfContact(contact) rangeOfString:_search options:NSCaseInsensitiveSearch | NSDiacriticInsensitiveSearch].location == NSNotFound)
			continue;
		[rows addObject:contact];
		if ([[contact identifier] isEqual:_openContact])
			for (NSString *key in _displayedKeys)
				[rows addObjectsFromArray:CNUIPropertiesOfContact(contact, key)];
	}
	[_rows release];
	_rows = [rows copy];
	[_table deselectAll:nil];
	[_table reloadData];
}

- (NSViewController *)_content
{
	NSView *view = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 419, 456)] autorelease];
	[_searchField setDelegate:nil];
	[_searchField release];
	NSSearchField *search = _searchField = [[NSSearchField alloc] initWithFrame:NSMakeRect(12, 422, 395, 22)];
	[search setAutoresizingMask:NSViewWidthSizable | NSViewMinYMargin];
	[search setDelegate:self];
	[view addSubview:search];
	NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, 419, 410)] autorelease];
	[scroll setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
	[scroll setHasVerticalScroller:YES];
	[_table setDataSource:nil];
	[_table setDelegate:nil];
	[_table release];
	_table = [[NSTableView alloc] initWithFrame:NSMakeRect(0, 0, 400, 410)];
	NSTableColumn *column = [[[NSTableColumn alloc] initWithIdentifier:@"text"] autorelease];
	[column setWidth:400];
	[column setEditable:NO];
	[_table addTableColumn:column];
	[_table setHeaderView:nil];
	[_table setRowHeight:22];
	[_table setAllowsEmptySelection:YES];
	[_table setDataSource:self];
	[_table setDelegate:self];
	[_table setTarget:self];
	[_table setAction:@selector(_choose:)];
	[scroll setDocumentView:_table];
	[view addSubview:scroll];
	NSViewController *controller = [[[NSViewController alloc] initWithNibName:nil bundle:nil] autorelease];
	[controller setView:view];
	return controller;
}

- (void)showRelativeToRect:(NSRect)rect ofView:(NSView *)view preferredEdge:(NSRectEdge)edge
{
	if ([view window] == nil)
		[NSException raise:NSInvalidArgumentException format:@"The contact picker needs a view in a window."];
	[self close];
	if ([_popover isShown])
		return; // it is closing, or the delegate has shown it again
	[_search release];
	_search = nil;
	[_openContact release];
	_openContact = nil;
	if (_popover == nil)
	{
		_popover = [[NSPopover alloc] init];
		[_popover setBehavior:NSPopoverBehaviorTransient];
		[_popover setDelegate:self];
	}
	[_popover setContentViewController:[self _content]];
	[_popover setContentSize:NSMakeSize(419, 456)];
	[self _loadContacts];
	[self _updateRows];
	_showings++;
	if (!_keptAlive)
	{
		[self retain]; // until -popoverDidClose:
		_keptAlive = YES;
	}
	[_popover showRelativeToRect:rect ofView:view preferredEdge:edge];
}

- (void)close
{
	if (!_closing)
		[_popover close];
}

- (void)popoverWillClose:(NSNotification *)notification
{
	_closing = YES;
	id<CNContactPickerDelegate> delegate = [self delegate];
	@try
	{
		if ([delegate respondsToSelector:@selector(contactPickerWillClose:)])
			[delegate contactPickerWillClose:self];
	}
	@catch (id exception)
	{
		_closing = NO; // the popover is still shown
		@throw;
	}
}

- (void)popoverDidClose:(NSNotification *)notification
{
	_closing = NO;
	if (_keptAlive)
	{
		_keptAlive = NO;
		[self autorelease];
	}
	id<CNContactPickerDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(contactPickerDidClose:)])
		[delegate contactPickerDidClose:self];
}

- (void)controlTextDidChange:(NSNotification *)notification
{
	[_search release];
	_search = [[[notification object] stringValue] copy];
	[self _updateRows];
}

- (void)_choose:(id)sender
{
	// The delegate may release the picker or show it again, which replaces the rows and the table.
	[[self retain] autorelease];
	[[_table retain] autorelease];
	NSInteger row = [_table clickedRow];
	if (row >= 0 && row < (NSInteger)[_rows count])
		[self _chooseRow:[[[_rows objectAtIndex:row] retain] autorelease]];
}

- (void)_chooseRow:(id)row
{
	NSUInteger showing = _showings;
	id<CNContactPickerDelegate> delegate = [self delegate];
	if ([row isKindOfClass:[CNContactProperty class]])
	{
		if ([delegate respondsToSelector:@selector(contactPicker:didSelectContactProperty:)])
			[delegate contactPicker:self didSelectContactProperty:row];
		if (showing == _showings)
			[self close];
	}
	else if ([_displayedKeys count] != 0)
	{
		NSString *open = [[row identifier] isEqual:_openContact] ? nil : [[row identifier] copy];
		[_openContact release];
		_openContact = open;
		[self _updateRows];
	}
	else
	{
		// The list has only the names; the delegate gets the contact with everything the card shows.
		CNContact *contact = [[[[CNContactStore alloc] init] autorelease] unifiedContactWithIdentifier:[row identifier]
			keysToFetch:@[[CNContactViewController descriptorForRequiredKeys]] error:NULL];
		if ([delegate respondsToSelector:@selector(contactPicker:didSelectContact:)])
			[delegate contactPicker:self didSelectContact:contact ?: row];
		if (showing == _showings)
			[self close];
	}
}

- (NSInteger)numberOfRowsInTableView:(NSTableView *)table
{
	return [_rows count];
}

- (id)tableView:(NSTableView *)table objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	id item = [_rows objectAtIndex:row];
	if (![item isKindOfClass:[CNContactProperty class]])
		return CNUINameOfContact(item);
	NSString *text = [[CNUITextOfProperty(item) componentsSeparatedByString:@"\n"] componentsJoinedByString:@", "];
	return [NSString stringWithFormat:@"      %@: %@", CNUITitleOfProperty(item), text];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#else

// The properties and methods of the public header have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation CNContactPicker

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif
