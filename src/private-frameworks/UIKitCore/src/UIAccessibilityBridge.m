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
/* Builds the accessibility tree of a scene's windows for UIKitMacHelper, which
 * presents it to the Mac accessibility system as Mac Catalyst does. */
#import "UIAccessibilityPrivate.h"
#import <UIKitMacHelper/UIMHAccessibility.h>

static void appendNodes(id element, NSMutableArray<UIMHAccessibilityNode *> *nodes, NSUInteger depth);

static UIMHAccessibilityRole roleOf(id element, UIAccessibilityTraits traits)
{
	if ([element isKindOfClass:[UISwitch class]] || (traits & UIAccessibilityTraitToggleButton))
		return UIMHAccessibilityRoleSwitch;
	if ([element isKindOfClass:[UIProgressView class]])
		return UIMHAccessibilityRoleProgress;
	if ([element isKindOfClass:[UIActivityIndicatorView class]])
		return UIMHAccessibilityRoleBusy;
	if ([element isKindOfClass:[UIStepper class]])
		return UIMHAccessibilityRoleIncrementor;
	if ([element isKindOfClass:[UITextView class]])
		return UIMHAccessibilityRoleTextArea;
	if ([element isKindOfClass:[UITextField class]])
		return (traits & UIAccessibilityTraitSearchField) ? UIMHAccessibilityRoleSearchField
		       : [element isSecureTextEntry] ? UIMHAccessibilityRoleSecureTextField : UIMHAccessibilityRoleTextField;
	if (traits & UIAccessibilityTraitSearchField)
		return UIMHAccessibilityRoleSearchField;
	if (traits & UIAccessibilityTraitAdjustable)
		return UIMHAccessibilityRoleSlider;
	if (traits & UIAccessibilityTraitLink)
		return UIMHAccessibilityRoleLink;
	if (traits & UIAccessibilityTraitButton)
		return UIMHAccessibilityRoleButton;
	if (traits & UIAccessibilityTraitHeader)
		return UIMHAccessibilityRoleHeading;
	if (traits & UIAccessibilityTraitImage)
		return UIMHAccessibilityRoleImage;
	if (traits & UIAccessibilityTraitStaticText)
		return UIMHAccessibilityRoleStaticText;
	return UIMHAccessibilityRoleGroup;
}

/* The first of the element and its containers that handles the escape. */
static BOOL performEscape(id element)
{
	while (element != nil) {
		if ([element accessibilityPerformEscape])
			return YES;
		if ([element isKindOfClass:[UIResponder class]])
			element = [element nextResponder];
		else
			element = nil;
	}
	return NO;
}

static UIMHAccessibilityNode *nodeFor(id element)
{
	UIMHAccessibilityNode *node = [[UIMHAccessibilityNode alloc] init];
	UIAccessibilityTraits traits = [element accessibilityTraits];
	node.object = element;
	node.role = roleOf(element, traits);
	node.label = [element accessibilityLabel];
	node.value = [element accessibilityValue];
	node.help = [element accessibilityHint];
	node.identifier = [element respondsToSelector:@selector(accessibilityIdentifier)] ? [element accessibilityIdentifier] : nil;
	node.frame = [element accessibilityFrame];
	node.enabled = (traits & UIAccessibilityTraitNotEnabled) == 0;
	node.selected = (traits & UIAccessibilityTraitSelected) != 0;

	__weak id weak = element;
	node.press = ^BOOL { return weak != nil && _UIKitAccessibilityPerformPress(weak); };
	node.escape = ^BOOL { return performEscape(weak); };
	if (traits & UIAccessibilityTraitAdjustable) {
		node.increment = ^{ [weak accessibilityIncrement]; };
		node.decrement = ^{ [weak accessibilityDecrement]; };
	}
	node.focus = ^(BOOL focused) {
		id strong = weak;
		if (focused)
			_UIKitAccessibilitySetFocusedElement(strong, UIAccessibilityNotificationVoiceOverIdentifier);
		else if (UIAccessibilityFocusedElement(UIAccessibilityNotificationVoiceOverIdentifier) == strong)
			_UIKitAccessibilitySetFocusedElement(nil, UIAccessibilityNotificationVoiceOverIdentifier);
	};

	NSMutableArray<NSString *> *names = [NSMutableArray array];
	NSMutableArray<BOOL (^)(void)> *handlers = [NSMutableArray array];
	for (UIAccessibilityCustomAction *action in [element accessibilityCustomActions]) {
		[names addObject:[action name] ?: @""];
		[handlers addObject:^BOOL { return [action _perform]; }];
	}
	node.actionNames = names;
	node.actionHandlers = handlers;
	return node;
}

/* A container's children: its own elements, else (for a view) its subviews, of
 * which a modal one hides its siblings. */
static NSArray *childrenOf(id element)
{
	NSArray *elements = [element _uiAXContainedElements];
	if (elements != nil || ![element isKindOfClass:[UIView class]])
		return elements;
	NSArray<UIView *> *subviews = [(UIView *)element subviews];
	for (UIView *subview in [subviews reverseObjectEnumerator])
		if (![subview isHidden] && [subview accessibilityViewIsModal])
			return @[subview];
	return subviews;
}

static void appendNodes(id element, NSMutableArray<UIMHAccessibilityNode *> *nodes, NSUInteger depth)
{
	/* An application's container may contain itself. */
	if (depth > 64)
		return;
	if ([element isKindOfClass:[UIView class]] && ([element isHidden] || [element alpha] < 0.01))
		return;
	if ([element accessibilityElementsHidden])
		return;
	if ([element isAccessibilityElement]) {
		[nodes addObject:nodeFor(element)];
		return;
	}
	NSMutableArray<UIMHAccessibilityNode *> *children = [NSMutableArray array];
	for (id child in childrenOf(element))
		appendNodes(child, children, depth + 1);
	/* Containers that say what they are become groups; plain views do not
	 * show in the tree. */
	if ([children count] > 0 && ([element accessibilityContainerType] != UIAccessibilityContainerTypeNone
	                             || [element shouldGroupAccessibilityChildren] || [element accessibilityLabel] != nil)) {
		UIMHAccessibilityNode *group = nodeFor(element);
		group.role = [element accessibilityContainerType] == UIAccessibilityContainerTypeList
		             ? UIMHAccessibilityRoleList : UIMHAccessibilityRoleGroup;
		group.children = children;
		[nodes addObject:group];
	} else {
		[nodes addObjectsFromArray:children];
	}
}

@interface UIWindowScene (UIKitAccessibilityBridge) <UIMHAccessibilityHostClient>
@end

@implementation UIWindowScene (UIKitAccessibilityBridge)

- (NSArray<UIMHAccessibilityNode *> *)hostWindowAccessibilityNodes:(UIMHHostWindow *)hostWindow
{
	NSMutableArray<UIMHAccessibilityNode *> *nodes = [NSMutableArray array];
	NSArray<UIWindow *> *windows = [[self windows] sortedArrayWithOptions:NSSortStable
		usingComparator:^NSComparisonResult(UIWindow *a, UIWindow *b) {
			return [a windowLevel] < [b windowLevel] ? NSOrderedAscending
			       : [a windowLevel] > [b windowLevel] ? NSOrderedDescending : NSOrderedSame;
		}];
	for (UIWindow *window in windows)
		appendNodes(window, nodes, 0);
	return nodes;
}

@end
