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

#import <ContactsUI/CNContactViewController.h>
#import <AppKit/AppKit.h>
#import <darling-stub-forwarding.h>
#import "CNContactText.h"

#if __LP64__

__attribute__((visibility("hidden")))
@interface DarlingContactCardView : NSView
@end

@implementation DarlingContactCardView

- (BOOL)isFlipped
{
	return YES;
}

@end

static NSArray *cardKeys(void)
{
	return @[CNContactPhoneNumbersKey, CNContactEmailAddressesKey, CNContactPostalAddressesKey, CNContactUrlAddressesKey, CNContactSocialProfilesKey,
		CNContactInstantMessageAddressesKey, CNContactBirthdayKey, CNContactNonGregorianBirthdayKey, CNContactDatesKey, CNContactRelationsKey];
}

// One text of the card, which can be selected and wraps. Returns where the next one starts.
static CGFloat addText(NSView *card, NSString *text, NSFont *font, NSColor *color, CGFloat x, CGFloat y, CGFloat width)
{
	NSTextField *field = [NSTextField wrappingLabelWithString:text];
	[field setFont:font];
	[field setTextColor:color];
	[field setSelectable:YES];
	NSSize size = [[field cell] cellSizeForBounds:NSMakeRect(0, 0, width, 10000)];
	[field setFrame:NSMakeRect(x, y, width, ceil(size.height))];
	[card addSubview:field];
	return y + ceil(size.height);
}

// QUIRK: the view is 320 x 480 and shows nothing without a contact. Undocumented; black-box observation on macOS 26.7.3
// (tier 2). Test: tests/src/contactsui_card.m
// The look of the card is Darling's own. Editing, actions and the picture are not there yet.
@implementation CNContactViewController {
	CNContact *_contact;
	NSScrollView *_scroll;
}

+ (id<CNKeyDescriptor>)descriptorForRequiredKeys
{
	NSMutableArray *keys = [NSMutableArray arrayWithArray:cardKeys()];
	[keys addObjectsFromArray:@[[CNContactFormatter descriptorForRequiredKeysForStyle:CNContactFormatterStyleFullName],
		CNContactJobTitleKey, CNContactDepartmentNameKey, CNContactOrganizationNameKey, CNContactNoteKey]];
	return [CNContact _darlingDescriptorForDescriptors:keys];
}

- (void)dealloc
{
	[_contact release];
	[_scroll release];
	[super dealloc];
}

- (void)loadView
{
	NSScrollView *scroll = [[[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, 320, 480)] autorelease];
	[_scroll release];
	_scroll = [scroll retain];
	[scroll setHasVerticalScroller:YES];
	[scroll setAutohidesScrollers:YES];
	[scroll setDrawsBackground:NO];
	DarlingContactCardView *card = [[[DarlingContactCardView alloc] initWithFrame:NSMakeRect(0, 0, 320, 480)] autorelease];
	[scroll setDocumentView:card];
	NSView *view = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 320, 480)] autorelease];
	[scroll setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
	[view addSubview:scroll];
	[self setView:view];
	[self _fillCard];
}

- (CNContact *)contact
{
	return [[_contact retain] autorelease];
}

- (void)setContact:(CNContact *)contact
{
	CNContact *copy = [contact copy];
	[_contact release];
	_contact = copy;
	if ([self isViewLoaded])
		[self _fillCard];
}

- (void)_fillCard
{
	NSString *name = _contact ? CNUINameOfContact(_contact) : nil; // raises if the keys of the name were not fetched
	NSView *card = [_scroll documentView];
	for (NSView *view in [[[card subviews] copy] autorelease])
		[view removeFromSuperview];
	const CGFloat margin = 16, width = 320 - 2 * margin;
	CGFloat y = margin;
	if (_contact != nil)
	{
		y = addText(card, name, [NSFont boldSystemFontOfSize:18], [NSColor labelColor], margin, y, width);
		for (NSString *key in @[CNContactJobTitleKey, CNContactDepartmentNameKey, CNContactOrganizationNameKey])
			for (CNContactProperty *property in CNUIPropertiesOfContact(_contact, key))
				if (![CNUITextOfProperty(property) isEqual:name])
					y = addText(card, CNUITextOfProperty(property), [NSFont systemFontOfSize:12], [NSColor secondaryLabelColor], margin, y + 2, width);
		for (NSString *key in [cardKeys() arrayByAddingObject:CNContactNoteKey])
			for (CNContactProperty *property in CNUIPropertiesOfContact(_contact, key))
			{
				y = addText(card, CNUITitleOfProperty(property), [NSFont systemFontOfSize:11], [NSColor secondaryLabelColor], margin, y + 12, width);
				y = addText(card, CNUITextOfProperty(property), [NSFont systemFontOfSize:13], [NSColor labelColor], margin, y + 1, width);
			}
	}
	[card setFrameSize:NSMakeSize(320, MAX(y + margin, NSHeight([[_scroll contentView] bounds])))];
	[card setNeedsDisplay:YES];
	[card scrollPoint:NSZeroPoint];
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

@implementation CNContactViewController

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
