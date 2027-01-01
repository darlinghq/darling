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
#import <AppKit/AppKit.h>
#import <UIKitMacHelper/UIMHAccessibility.h>
#import <objc/runtime.h>

@implementation UIMHAccessibilityNode
@end

/* The native element for one node.  A rebuild updates it in place, so an
 * assistive client that holds it keeps seeing the same element. */
@interface UIMHAccessibilityElement : NSAccessibilityElement
@property (nonatomic, strong) UIMHAccessibilityNode *node;
@end

@implementation UIMHAccessibilityElement

- (BOOL)accessibilityPerformPress
{
	return _node.press != nil && _node.press();
}

- (BOOL)accessibilityPerformCancel
{
	return _node.escape != nil && _node.escape();
}

- (BOOL)accessibilityPerformIncrement
{
	if (_node.increment == nil)
		return NO;
	_node.increment();
	return YES;
}

- (BOOL)accessibilityPerformDecrement
{
	if (_node.decrement == nil)
		return NO;
	_node.decrement();
	return YES;
}

- (void)setAccessibilityFocused:(BOOL)focused
{
	[super setAccessibilityFocused:focused];
	if (_node.focus != nil)
		_node.focus(focused);
}

@end

static NSString *roleName(UIMHAccessibilityRole role, NSString **subrole)
{
	*subrole = nil;
	switch (role) {
		case UIMHAccessibilityRoleButton: return NSAccessibilityButtonRole;
		case UIMHAccessibilityRoleLink: return NSAccessibilityLinkRole;
		case UIMHAccessibilityRoleStaticText: return NSAccessibilityStaticTextRole;
		case UIMHAccessibilityRoleHeading: return @"AXHeading";
		case UIMHAccessibilityRoleImage: return NSAccessibilityImageRole;
		case UIMHAccessibilityRoleSlider: return NSAccessibilitySliderRole;
		case UIMHAccessibilityRoleSwitch:
			*subrole = @"AXSwitch";
			return NSAccessibilityCheckBoxRole;
		case UIMHAccessibilityRoleTextField: return NSAccessibilityTextFieldRole;
		case UIMHAccessibilityRoleSecureTextField:
			*subrole = @"AXSecureTextField";
			return NSAccessibilityTextFieldRole;
		case UIMHAccessibilityRoleSearchField:
			*subrole = @"AXSearchField";
			return NSAccessibilityTextFieldRole;
		case UIMHAccessibilityRoleTextArea: return NSAccessibilityTextAreaRole;
		case UIMHAccessibilityRoleProgress: return NSAccessibilityProgressIndicatorRole;
		case UIMHAccessibilityRoleBusy: return NSAccessibilityBusyIndicatorRole;
		case UIMHAccessibilityRoleIncrementor: return NSAccessibilityIncrementorRole;
		case UIMHAccessibilityRoleList: return NSAccessibilityListRole;
		case UIMHAccessibilityRoleGroup: break;
	}
	return NSAccessibilityGroupRole;
}

static NSArray *buildElements(NSArray<UIMHAccessibilityNode *> *nodes, NSView *view, id parent, NSMapTable *cache)
{
	NSMutableArray *result = [NSMutableArray array];
	for (UIMHAccessibilityNode *node in nodes) {
		id key = node.object;
		if (key == nil)
			continue;
		UIMHAccessibilityElement *element = [cache objectForKey:key];
		if (element == nil) {
			element = [[UIMHAccessibilityElement alloc] init];
			[cache setObject:element forKey:key];
		}
		element.node = node;
		NSString *subrole = nil;
		[element setAccessibilityRole:roleName(node.role, &subrole)];
		[element setAccessibilitySubrole:subrole];
		[element setAccessibilityParent:parent];
		/* The host view is flipped, so the content frame is a view frame. */
		[element setAccessibilityFrame:NSAccessibilityFrameInView(view, NSRectFromCGRect(node.frame))];
		[element setAccessibilityLabel:node.label];
		[element setAccessibilityValue:node.value];
		[element setAccessibilityHelp:node.help];
		[element setAccessibilityIdentifier:node.identifier];
		[element setAccessibilityEnabled:node.enabled];
		[element setAccessibilitySelected:node.selected];
		NSMutableArray<NSAccessibilityCustomAction *> *actions = [NSMutableArray array];
		for (NSUInteger i = 0; i < node.actionNames.count; i++) {
			BOOL (^handler)(void) = node.actionHandlers[i];
			[actions addObject:[[NSAccessibilityCustomAction alloc] initWithName:node.actionNames[i]
				handler:^BOOL(NSAccessibilityCustomAction *action) { return handler(); }]];
		}
		[element setAccessibilityCustomActions:actions];
		[element setAccessibilityChildren:node.children != nil ? buildElements(node.children, view, element, cache) : nil];
		[result addObject:element];
	}
	return result;
}

static char cacheKey;

@implementation UIMHAccessibility

+ (BOOL)isVoiceOverEnabled { return [[NSWorkspace sharedWorkspace] isVoiceOverEnabled]; }
+ (BOOL)isSwitchControlEnabled { return [[NSWorkspace sharedWorkspace] isSwitchControlEnabled]; }
+ (BOOL)shouldReduceMotion { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion]; }
+ (BOOL)shouldReduceTransparency { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceTransparency]; }
+ (BOOL)shouldIncreaseContrast { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldIncreaseContrast]; }
+ (BOOL)shouldInvertColors { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldInvertColors]; }
+ (BOOL)shouldDifferentiateWithoutColor { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldDifferentiateWithoutColor]; }

+ (void)observeSettingsWithHandler:(void (^)(void))handler
{
	[[[NSWorkspace sharedWorkspace] notificationCenter]
		addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification
		            object:nil
		             queue:[NSOperationQueue mainQueue]
		        usingBlock:^(NSNotification *note) { handler(); }];
}

+ (void)announce:(NSString *)text
{
	if (NSApp == nil)
		return;
	NSAccessibilityPostNotificationWithUserInfo(NSApp, NSAccessibilityAnnouncementRequestedNotification,
		@{NSAccessibilityAnnouncementKey: text, NSAccessibilityPriorityKey: @(NSAccessibilityPriorityMedium)});
}

+ (void)postLayoutChanged
{
	NSWindow *window = [NSApp keyWindow] ?: [NSApp mainWindow];
	if (window != nil)
		NSAccessibilityPostNotification([window contentView], NSAccessibilityLayoutChangedNotification);
}

+ (NSArray *)elementsForHostWindow:(UIMHHostWindow *)window view:(id)view
{
	id<UIMHHostWindowClient> client = [window client];
	if (![client respondsToSelector:@selector(hostWindowAccessibilityNodes:)])
		return [NSArray array];
	NSMapTable *cache = objc_getAssociatedObject(view, &cacheKey);
	if (cache == nil) {
		cache = [NSMapTable weakToStrongObjectsMapTable];
		objc_setAssociatedObject(view, &cacheKey, cache, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	NSArray *nodes = [(id<UIMHAccessibilityHostClient>)client hostWindowAccessibilityNodes:window];
	return buildElements(nodes, view, view, cache);
}

@end
