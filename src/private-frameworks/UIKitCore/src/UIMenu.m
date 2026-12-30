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

/*
 * The menu element classes and key commands: UIMenu, UIAction, UICommand,
 * UIKeyCommand and UIDeferredMenuElement, their conversion to native menu
 * items and the dispatch of key commands along the responder chain.
 */

#import "UIInputPrivate.h"
#import <objc/runtime.h>

/* The identifier values were read from a Mac Catalyst process on macOS 27.3. */
UIMenuIdentifier const UIMenuApplication = @"com.apple.menu.application";
UIMenuIdentifier const UIMenuFile = @"com.apple.menu.file";
UIMenuIdentifier const UIMenuEdit = @"com.apple.menu.edit";
UIMenuIdentifier const UIMenuView = @"com.apple.menu.view";
UIMenuIdentifier const UIMenuWindow = @"com.apple.menu.window";
UIMenuIdentifier const UIMenuHelp = @"com.apple.menu.help";
UIMenuIdentifier const UIMenuAbout = @"com.apple.menu.about";
UIMenuIdentifier const UIMenuPreferences = @"com.apple.menu.preferences";
UIMenuIdentifier const UIMenuServices = @"com.apple.menu.services";
UIMenuIdentifier const UIMenuHide = @"com.apple.menu.hide";
UIMenuIdentifier const UIMenuQuit = @"com.apple.menu.quit";
UIMenuIdentifier const UIMenuNewScene = @"com.apple.menu.new-item";
UIMenuIdentifier const UIMenuOpenRecent = @"com.apple.menu.open-recent";
UIMenuIdentifier const UIMenuClose = @"com.apple.menu.close";
UIMenuIdentifier const UIMenuPrint = @"com.apple.menu.print";
UIMenuIdentifier const UIMenuUndoRedo = @"com.apple.menu.undo-redo";
UIMenuIdentifier const UIMenuStandardEdit = @"com.apple.menu.standard-edit";
UIMenuIdentifier const UIMenuFind = @"com.apple.menu.find";
UIMenuIdentifier const UIMenuReplace = @"com.apple.menu.replace";
UIMenuIdentifier const UIMenuShare = @"com.apple.menu.share";
UIMenuIdentifier const UIMenuTextStyle = @"com.apple.menu.text-style";
UIMenuIdentifier const UIMenuSpelling = @"com.apple.menu.spelling";
UIMenuIdentifier const UIMenuSpellingPanel = @"com.apple.menu.spelling-panel";
UIMenuIdentifier const UIMenuSpellingOptions = @"com.apple.menu.spelling-options";
UIMenuIdentifier const UIMenuSubstitutions = @"com.apple.menu.substitutions";
UIMenuIdentifier const UIMenuSubstitutionsPanel = @"com.apple.menu.substitutions-panel";
UIMenuIdentifier const UIMenuSubstitutionOptions = @"com.apple.menu.substitution-options";
UIMenuIdentifier const UIMenuTransformations = @"com.apple.menu.transformations";
UIMenuIdentifier const UIMenuSpeech = @"com.apple.command.speech";
UIMenuIdentifier const UIMenuLookup = @"com.apple.menu.lookup";
UIMenuIdentifier const UIMenuLearn = @"com.apple.menu.learn";
UIMenuIdentifier const UIMenuFormat = @"com.apple.menu.format";
UIMenuIdentifier const UIMenuFont = @"com.apple.menu.font";
UIMenuIdentifier const UIMenuTextSize = @"com.apple.menu.text-size";
UIMenuIdentifier const UIMenuTextColor = @"com.apple.menu.text-color";
UIMenuIdentifier const UIMenuTextStylePasteboard = @"com.apple.menu.text-style-pasteboard";
UIMenuIdentifier const UIMenuText = @"com.apple.menu.text";
UIMenuIdentifier const UIMenuWritingDirection = @"com.apple.menu.writing-direction";
UIMenuIdentifier const UIMenuAlignment = @"com.apple.menu.alignment";
UIMenuIdentifier const UIMenuToolbar = @"com.apple.menu.toolbar";
UIMenuIdentifier const UIMenuFullscreen = @"com.apple.menu.fullscreen";
UIMenuIdentifier const UIMenuMinimizeAndZoom = @"com.apple.menu.minimize-and-zoom";
UIMenuIdentifier const UIMenuBringAllToFront = @"com.apple.menu.bring-all-to-front";
UIMenuIdentifier const UIMenuSidebar = @"com.apple.menu.sidebar";
UIMenuIdentifier const UIMenuRoot = @"com.apple.menu.root";

UIMenuIdentifier const UIMenuAutoFill = @"com.apple.menu.autofill";
UICommandTag const UICommandTagShare = @"com.apple.command-tag.share";
NSString *const UIKeyInputPageDown = @"UIKeyInputPageDown";
NSString *const UIKeyInputF1 = @"UIKeyInputF1";
NSString *const UIKeyInputF2 = @"UIKeyInputF2";
NSString *const UIKeyInputF3 = @"UIKeyInputF3";
NSString *const UIKeyInputF4 = @"UIKeyInputF4";
NSString *const UIKeyInputF5 = @"UIKeyInputF5";
NSString *const UIKeyInputF6 = @"UIKeyInputF6";
NSString *const UIKeyInputF7 = @"UIKeyInputF7";
NSString *const UIKeyInputF8 = @"UIKeyInputF8";
NSString *const UIKeyInputF9 = @"UIKeyInputF9";
NSString *const UIKeyInputF10 = @"UIKeyInputF10";
NSString *const UIKeyInputF11 = @"UIKeyInputF11";
NSString *const UIKeyInputF12 = @"UIKeyInputF12";

@interface UIMenuElement ()
- (void)_setTitle:(NSString *)title image:(UIImage *)image;
@end

@implementation UIMenuElement {
@public
	NSString *_title;
	UIImage *_image;
	NSString *_subtitle;
	UIImage *_selectedImage; /* of actions and commands */
}

- (NSString *)title { return _title ?: @""; }
- (UIImage *)image { return _image; }
- (NSString *)subtitle { return _subtitle; }
- (void)setSubtitle:(NSString *)subtitle { _subtitle = [subtitle copy]; }

- (UIImage *)selectedImage { return _selectedImage; }
- (void)setSelectedImage:(UIImage *)image { _selectedImage = image; }

- (void)_setTitle:(NSString *)title image:(UIImage *)image
{
	_title = [title copy];
	_image = image;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIMenuElement *copy = [[[self class] allocWithZone:zone] init];
	copy->_title = _title;
	copy->_image = _image;
	copy->_subtitle = _subtitle;
	copy->_selectedImage = _selectedImage;
	return copy;
}

@end

@implementation UIMenu {
	UIMenuIdentifier _identifier;
	UIMenuOptions _options;
	NSArray<UIMenuElement *> *_children;
}

+ (UIMenu *)menuWithTitle:(NSString *)title image:(UIImage *)image identifier:(UIMenuIdentifier)identifier
                  options:(UIMenuOptions)options children:(NSArray<UIMenuElement *> *)children
{
	UIMenu *menu = [[UIMenu alloc] init];
	[menu _setTitle:title image:image];
	/* A menu made without an identifier gets a unique one. */
	menu->_identifier = [identifier copy]
		?: [@"com.apple.menu.dynamic." stringByAppendingString:[[NSUUID UUID] UUIDString]];
	menu->_options = options;
	menu->_children = [children copy] ?: @[];
	return menu;
}

+ (UIMenu *)menuWithTitle:(NSString *)title children:(NSArray<UIMenuElement *> *)children
{
	return [self menuWithTitle:title image:nil identifier:nil options:0 children:children];
}

+ (UIMenu *)menuWithChildren:(NSArray<UIMenuElement *> *)children
{
	return [self menuWithTitle:@"" children:children];
}

- (UIMenuIdentifier)identifier { return _identifier; }
- (UIMenuOptions)options { return _options; }
- (NSArray<UIMenuElement *> *)children { return _children; }

- (NSArray<UIMenuElement *> *)selectedElements
{
	NSMutableArray *selected = [NSMutableArray array];
	for (UIMenuElement *each in _children)
		if ([each respondsToSelector:@selector(state)] && [(UIAction *)each state] == UIMenuElementStateOn)
			[selected addObject:each];
	return selected;
}

- (UIMenu *)menuByReplacingChildren:(NSArray<UIMenuElement *> *)newChildren
{
	UIMenu *menu = [UIMenu menuWithTitle:[self title] image:[self image] identifier:_identifier options:_options
	                            children:newChildren];
	[menu setSubtitle:[self subtitle]];
	[menu setPreferredElementSize:[self preferredElementSize]];
	[menu setDisplayPreferences:[self displayPreferences]];
	return menu;
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

@end

@implementation UIAction {
	UIActionIdentifier _identifier;
	UIActionHandler _handler;
	NSString *_discoverabilityTitle;
	UIMenuElementAttributes _attributes;
	UIMenuElementState _state;
	__weak id _sender;
	UIMenuElementRepeatBehavior _repeatBehavior;
}

@dynamic title, image, selectedImage;
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (void)setImage:(UIImage *)image { _image = image; }

+ (instancetype)actionWithTitle:(NSString *)title image:(UIImage *)image identifier:(UIActionIdentifier)identifier
                        handler:(UIActionHandler)handler
{
	UIAction *action = [[self alloc] init];
	[action _setTitle:title image:image];
	action->_identifier = [identifier copy]
		?: [@"com.apple.action.dynamic." stringByAppendingString:[[NSUUID UUID] UUIDString]];
	action->_handler = [handler copy];
	return action;
}

+ (instancetype)actionWithHandler:(UIActionHandler)handler
{
	return [self actionWithTitle:@"" image:nil identifier:nil handler:handler];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIAction *copy = [super copyWithZone:zone];
	copy->_identifier = _identifier;
	copy->_handler = _handler;
	copy->_discoverabilityTitle = _discoverabilityTitle;
	copy->_attributes = _attributes;
	copy->_state = _state;
	copy->_repeatBehavior = _repeatBehavior;
	return copy;
}

/* Actions with the same identifier are equal, as on macOS 26.7.3. */
- (BOOL)isEqual:(id)object
{
	return object == self || ([object isKindOfClass:[UIAction class]] && [_identifier isEqualToString:[(UIAction *)object identifier]]);
}

- (NSUInteger)hash { return [_identifier hash]; }

- (UIActionIdentifier)identifier { return _identifier; }
- (NSString *)discoverabilityTitle { return _discoverabilityTitle; }
- (void)setDiscoverabilityTitle:(NSString *)title { _discoverabilityTitle = [title copy]; }
- (UIMenuElementAttributes)attributes { return _attributes; }
- (void)setAttributes:(UIMenuElementAttributes)attributes { _attributes = attributes; }
- (UIMenuElementState)state { return _state; }
- (void)setState:(UIMenuElementState)state { _state = state; }
- (id)sender { return _sender; }
- (UIMenuElementRepeatBehavior)repeatBehavior { return _repeatBehavior; }
- (void)setRepeatBehavior:(UIMenuElementRepeatBehavior)value { _repeatBehavior = value; }

- (void)performWithSender:(id)sender target:(id)target
{
	if (_attributes & UIMenuElementAttributesDisabled)
		return;
	_sender = sender;
	if (_handler != nil)
		_handler(self);
	_sender = nil;
}

@end

@implementation UICommandAlternate {
	NSString *_title;
	SEL _action;
	UIKeyModifierFlags _modifierFlags;
}

+ (instancetype)alternateWithTitle:(NSString *)title action:(SEL)action modifierFlags:(UIKeyModifierFlags)flags
{
	UICommandAlternate *alternate = [[self alloc] init];
	alternate->_title = [title copy];
	alternate->_action = action;
	alternate->_modifierFlags = flags;
	return alternate;
}

- (NSString *)title { return _title; }
- (SEL)action { return _action; }
- (UIKeyModifierFlags)modifierFlags { return _modifierFlags; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UICommand {
@public
	SEL _action;
	id _propertyList;
	NSArray<UICommandAlternate *> *_alternates;
	NSString *_discoverabilityTitle;
	UIMenuElementAttributes _attributes;
	UIMenuElementState _state;
	UIMenuElementRepeatBehavior _repeatBehavior;
}

@dynamic title, image, selectedImage;
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (void)setImage:(UIImage *)image { _image = image; }

+ (instancetype)commandWithTitle:(NSString *)title image:(UIImage *)image action:(SEL)action
                    propertyList:(id)propertyList
{
	return [self commandWithTitle:title image:image action:action propertyList:propertyList alternates:@[]];
}

+ (instancetype)commandWithTitle:(NSString *)title image:(UIImage *)image action:(SEL)action
                    propertyList:(id)propertyList alternates:(NSArray<UICommandAlternate *> *)alternates
{
	UICommand *command = [[self alloc] init];
	[command _setTitle:title image:image];
	command->_action = action;
	command->_propertyList = propertyList;
	command->_alternates = [alternates copy];
	return command;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICommand *copy = [super copyWithZone:zone];
	copy->_action = _action;
	copy->_propertyList = _propertyList;
	copy->_alternates = _alternates;
	copy->_discoverabilityTitle = _discoverabilityTitle;
	copy->_attributes = _attributes;
	copy->_state = _state;
	copy->_repeatBehavior = _repeatBehavior;
	return copy;
}

- (SEL)action { return _action; }
- (id)propertyList { return _propertyList; }
- (NSArray<UICommandAlternate *> *)alternates { return _alternates ?: @[]; }
- (NSString *)discoverabilityTitle { return _discoverabilityTitle; }
- (void)setDiscoverabilityTitle:(NSString *)title { _discoverabilityTitle = [title copy]; }
- (UIMenuElementAttributes)attributes { return _attributes; }
- (void)setAttributes:(UIMenuElementAttributes)attributes { _attributes = attributes; }
- (UIMenuElementState)state { return _state; }
- (void)setState:(UIMenuElementState)state { _state = state; }
- (UIMenuElementRepeatBehavior)repeatBehavior { return _repeatBehavior; }
- (void)setRepeatBehavior:(UIMenuElementRepeatBehavior)value { _repeatBehavior = value; }

@end

@implementation UIKeyCommand {
	NSString *_input;
	UIKeyModifierFlags _modifierFlags;
	BOOL _priority, _noLocalization, _noMirroring;
}

+ (instancetype)keyCommandWithInput:(NSString *)input modifierFlags:(UIKeyModifierFlags)flags action:(SEL)action
{
	return [self commandWithTitle:@"" image:nil action:action input:input modifierFlags:flags propertyList:nil];
}

+ (instancetype)keyCommandWithInput:(NSString *)input modifierFlags:(UIKeyModifierFlags)flags action:(SEL)action
               discoverabilityTitle:(NSString *)discoverabilityTitle
{
	UIKeyCommand *command = [self keyCommandWithInput:input modifierFlags:flags action:action];
	[command setDiscoverabilityTitle:discoverabilityTitle];
	return command;
}

+ (instancetype)commandWithTitle:(NSString *)title image:(UIImage *)image action:(SEL)action
                           input:(NSString *)input modifierFlags:(UIKeyModifierFlags)flags propertyList:(id)propertyList
{
	return [self commandWithTitle:title image:image action:action input:input modifierFlags:flags
	                 propertyList:propertyList alternates:@[]];
}

+ (instancetype)commandWithTitle:(NSString *)title image:(UIImage *)image action:(SEL)action
                           input:(NSString *)input modifierFlags:(UIKeyModifierFlags)flags propertyList:(id)propertyList
                      alternates:(NSArray<UICommandAlternate *> *)alternates
{
	UIKeyCommand *command = [self commandWithTitle:title image:image action:action propertyList:propertyList
	                                    alternates:alternates];
	command->_input = [input copy];
	command->_modifierFlags = flags;
	return command;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIKeyCommand *copy = [super copyWithZone:zone];
	copy->_input = _input;
	copy->_modifierFlags = _modifierFlags;
	copy->_priority = _priority;
	copy->_noLocalization = _noLocalization;
	copy->_noMirroring = _noMirroring;
	return copy;
}

- (NSString *)input { return _input; }
- (UIKeyModifierFlags)modifierFlags { return _modifierFlags; }
- (BOOL)wantsPriorityOverSystemBehavior { return _priority; }
- (void)setWantsPriorityOverSystemBehavior:(BOOL)value { _priority = value; }
- (BOOL)allowsAutomaticLocalization { return !_noLocalization; }
- (void)setAllowsAutomaticLocalization:(BOOL)value { _noLocalization = !value; }
- (BOOL)allowsAutomaticMirroring { return !_noMirroring; }
- (void)setAllowsAutomaticMirroring:(BOOL)value { _noMirroring = !value; }

@end

@implementation UIDeferredMenuElement {
	UIDeferredMenuElementProviderBlock _provider;
	NSArray<UIMenuElement *> *_cached;
	BOOL _uncached;
}

+ (instancetype)elementWithProvider:(UIDeferredMenuElementProviderBlock)provider
{
	UIDeferredMenuElement *element = [[self alloc] init];
	element->_provider = [provider copy];
	return element;
}

+ (instancetype)elementWithUncachedProvider:(UIDeferredMenuElementProviderBlock)provider
{
	UIDeferredMenuElement *element = [self elementWithProvider:provider];
	element->_uncached = YES;
	return element;
}

- (id)copyWithZone:(NSZone *)zone { return self; }

/* The elements, when the provider delivers them at once.  A provider that
 * completes later shows its elements from the next opening. */
- (NSArray<UIMenuElement *> *)_elements
{
	if (_uncached)
		_cached = nil;
	if (_cached == nil && _provider != nil)
		_provider(^(NSArray<UIMenuElement *> *elements) {
			self->_cached = [elements copy];
		});
	return _cached ?: @[];
}

@end

#pragma mark - Responder chain

@implementation UIResponder (UIResponderCommands)
- (void)validateCommand:(UICommand *)command {}
@end

@implementation UIResponder (UIResponderKeyCommands)
- (NSArray<UIKeyCommand *> *)keyCommands { return nil; }
@end

static const void *const kKeyCommandsKey = &kKeyCommandsKey;

@implementation UIViewController (UIViewControllerKeyCommands)

- (NSArray<UIKeyCommand *> *)keyCommands
{
	return [objc_getAssociatedObject(self, kKeyCommandsKey) copy];
}

- (void)addKeyCommand:(UIKeyCommand *)command
{
	NSMutableArray *commands = objc_getAssociatedObject(self, kKeyCommandsKey);
	if (commands == nil) {
		commands = [NSMutableArray array];
		objc_setAssociatedObject(self, kKeyCommandsKey, commands, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[commands addObject:command];
}

- (void)removeKeyCommand:(UIKeyCommand *)command
{
	[objc_getAssociatedObject(self, kKeyCommandsKey) removeObjectIdenticalTo:command];
}

@end

UIResponder *_UIKitCommandResponder(UIWindow *window)
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if (responder != nil)
		return responder;
	if (window == nil) {
		for (UIScene *scene in [[UIApplication sharedApplication] connectedScenes])
			if ([scene isKindOfClass:[UIWindowScene class]] && [(UIWindowScene *)scene keyWindow] != nil)
				window = [(UIWindowScene *)scene keyWindow];
	}
	/* The view of the frontmost controller, else the window or application. */
	UIViewController *controller = [window rootViewController];
	if ([controller isViewLoaded])
		return [controller view];
	return window ?: (UIResponder *)[UIApplication sharedApplication];
}

static BOOL sendCommand(UICommand *command, UIResponder *start)
{
	id target = [start targetForAction:command->_action withSender:command];
	if (target == nil)
		return NO;
	return [[UIApplication sharedApplication] sendAction:command->_action to:target from:command forEvent:nil];
}

#pragma mark - Native menu items

static UIMHMenuItem *itemFor(UIMenuElement *element)
{
	UIMHMenuItem *item = [[UIMHMenuItem alloc] init];
	item.title = [element title];
	BOOL on = [element respondsToSelector:@selector(state)] && [(UIAction *)element state] == UIMenuElementStateOn;
	item.image = [(on && element->_selectedImage != nil ? element->_selectedImage : [element image]) CGImage];
	return item;
}

/* The key equivalent character AppKit uses for a UIKit input string. */
static NSString *keyEquivalentFor(NSString *input)
{
	static NSDictionary *special;
	if (special == nil) {
		NSMutableDictionary *map = [NSMutableDictionary dictionary];
		NSDictionary *codes = @{
			UIKeyInputUpArrow: @0xF700, UIKeyInputDownArrow: @0xF701, UIKeyInputLeftArrow: @0xF702,
			UIKeyInputRightArrow: @0xF703, UIKeyInputHome: @0xF729, UIKeyInputEnd: @0xF72B,
			UIKeyInputPageUp: @0xF72C, UIKeyInputPageDown: @0xF72D, UIKeyInputEscape: @0x1B,
		};
		for (NSString *name in codes) {
			unichar c = [codes[name] unsignedShortValue];
			map[name] = [NSString stringWithCharacters:&c length:1];
		}
		for (int n = 1; n <= 12; n++) {
			unichar c = 0xF704 + n - 1;
			map[[NSString stringWithFormat:@"UIKeyInputF%d", n]] = [NSString stringWithCharacters:&c length:1];
		}
		special = map;
	}
	return special[input] ?: [input lowercaseString];
}

NSArray<UIMHMenuItem *> *_UIKitMenuItems(NSArray<UIMenuElement *> *elements, UIResponder *responder)
{
	NSMutableArray<UIMHMenuItem *> *items = [NSMutableArray array];
	for (UIMenuElement *element in elements) {
		if ([element isKindOfClass:[UIDeferredMenuElement class]]) {
			[items addObjectsFromArray:_UIKitMenuItems([(UIDeferredMenuElement *)element _elements], responder)];
		} else if ([element isKindOfClass:[UIMenu class]]) {
			UIMenu *menu = (UIMenu *)element;
			NSArray *children = _UIKitMenuItems([menu children], responder);
			if ([menu options] & UIMenuOptionsDisplayInline) {
				/* An inline menu is a separated section. */
				if ([children count] == 0)
					continue;
				if ([items count] > 0) {
					UIMHMenuItem *separator = [[UIMHMenuItem alloc] init];
					separator.separator = YES;
					[items addObject:separator];
				}
				[items addObjectsFromArray:children];
			} else {
				UIMHMenuItem *item = itemFor(menu);
				item.submenu = children;
				[items addObject:item];
			}
		} else if ([element isKindOfClass:[UIAction class]]) {
			UIAction *action = (UIAction *)element;
			UIMHMenuItem *item = itemFor(action);
			item.disabled = ([action attributes] & UIMenuElementAttributesDisabled) != 0;
			item.hidden = ([action attributes] & UIMenuElementAttributesHidden) != 0;
			item.state = [action state];
			item.handler = ^{ [action performWithSender:nil target:nil]; };
			[items addObject:item];
		} else if ([element isKindOfClass:[UICommand class]]) {
			UICommand *command = (UICommand *)element;
			UIMHMenuItem *item = itemFor(command);
			if ([element isKindOfClass:[UIKeyCommand class]]) {
				UIKeyCommand *key = (UIKeyCommand *)command;
				item.keyEquivalent = keyEquivalentFor([key input]);
				item.keyModifiers = (UIMHModifierFlags)[key modifierFlags];
			}
			__weak UIResponder *start = responder;
			item.validator = ^(UIMHMenuItem *native) {
				UIResponder *from = start ?: _UIKitCommandResponder(nil);
				UICommand *copy = [command copy];
				id target = [from targetForAction:copy->_action withSender:copy];
				if (target == nil)
					copy.attributes |= UIMenuElementAttributesDisabled;
				else
					[target validateCommand:copy];
				native.title = [copy title];
				native.disabled = (copy.attributes & UIMenuElementAttributesDisabled) != 0;
				native.hidden = (copy.attributes & UIMenuElementAttributesHidden) != 0;
				native.state = copy.state;
			};
			item.validator(item);
			item.handler = ^{ sendCommand(command, start ?: _UIKitCommandResponder(nil)); };
			NSString *action = NSStringFromSelector([command action]);
			if ([action hasPrefix:@"_uikitNative_"]) {
				item.nativeAction = [action substringFromIndex:[@"_uikitNative_" length]];
				item.validator = nil;
				item.handler = nil;
				item.disabled = NO;
			}
			[items addObject:item];
		}
	}
	return items;
}

#pragma mark - Key commands

static UIKeyboardHIDUsage usageForInput(NSString *input)
{
	static const struct { NSString *__unsafe_unretained name; int usage; } names[] = {
		{ @"UIKeyInputUpArrow", 0x52 }, { @"UIKeyInputDownArrow", 0x51 }, { @"UIKeyInputLeftArrow", 0x50 },
		{ @"UIKeyInputRightArrow", 0x4F }, { @"UIKeyInputEscape", 0x29 }, { @"\b", 0x2A },
		{ @"UIKeyInputHome", 0x4A }, { @"UIKeyInputEnd", 0x4D }, { @"UIKeyInputPageUp", 0x4B },
		{ @"UIKeyInputPageDown", 0x4E },
	};
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		if ([input isEqualToString:names[i].name])
			return (UIKeyboardHIDUsage)names[i].usage;
	if ([input hasPrefix:@"UIKeyInputF"])
		return (UIKeyboardHIDUsage)(0x3A + [[input substringFromIndex:11] intValue] - 1);
	return (UIKeyboardHIDUsage)0;
}

static BOOL matches(UIKeyCommand *command, UIMHKeyEvent *event)
{
	const NSUInteger relevant = UIKeyModifierShift | UIKeyModifierControl | UIKeyModifierAlternate
	                            | UIKeyModifierCommand;
	if (((NSUInteger)[command modifierFlags] & relevant) != ((NSUInteger)[event modifierFlags] & relevant))
		return NO;
	NSString *input = [command input];
	UIKeyboardHIDUsage usage = usageForInput(input);
	if (usage != 0)
		return usage == _UIKitHIDUsageForMacKeyCode([event keyCode]);
	return [input caseInsensitiveCompare:[event charactersIgnoringModifiers] ?: @""] == NSOrderedSame;
}

BOOL _UIKitPerformKeyCommand(UIWindow *window, UIResponder *responder, UIMHKeyEvent *event)
{
	if (responder == window)
		responder = _UIKitCommandResponder(window);
	/* Typing goes to a text input unless a command asks for priority. */
	BOOL typing = [responder respondsToSelector:@selector(insertText:)]
	              && !([event modifierFlags] & (UIMHModifierCommand | UIMHModifierControl));
	for (UIResponder *each = responder; each != nil; each = [each nextResponder]) {
		for (UIKeyCommand *command in [each keyCommands]) {
			/* GUESS: the system's choice for UIMenuElementRepeatBehaviorAutomatic is not documented;
			 * here only a command marked repeatable runs again while its key repeats. */
			if ([event isRepeat] && [command repeatBehavior] != UIMenuElementRepeatBehaviorRepeatable)
				continue;
			if (!matches(command, event) || (typing && ![command wantsPriorityOverSystemBehavior])
			    || (command.attributes & (UIMenuElementAttributesDisabled | UIMenuElementAttributesHidden)))
				continue;
			if (sendCommand(command, responder))
				return YES;
		}
	}
	return NO;
}

#pragma mark - UIControl actions

/* A registration of a UIAction on a control: the control's target. */
@interface _UIKitActionTarget : NSObject {
@public
	UIAction *action;
	UIControlEvents events;
}
- (void)invoke:(id)sender;
@end

@implementation _UIKitActionTarget
- (void)invoke:(id)sender
{
	[action performWithSender:sender target:nil];
}
@end

static const void *const kActionTargetsKey = &kActionTargetsKey;

@implementation UIControl (UIControlActions)

- (instancetype)initWithFrame:(CGRect)frame primaryAction:(UIAction *)action
{
	if ((self = [self initWithFrame:frame]) != nil && action != nil)
		[self addAction:action forControlEvents:UIControlEventPrimaryActionTriggered];
	return self;
}

- (void)addAction:(UIAction *)action forControlEvents:(UIControlEvents)events
{
	NSMutableArray<_UIKitActionTarget *> *targets = objc_getAssociatedObject(self, kActionTargetsKey);
	if (targets == nil) {
		targets = [NSMutableArray array];
		objc_setAssociatedObject(self, kActionTargetsKey, targets, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	/* An action replaces one with the same identifier for the same events. */
	[self removeActionForIdentifier:[action identifier] forControlEvents:events];
	_UIKitActionTarget *target = [[_UIKitActionTarget alloc] init];
	target->action = action;
	target->events = events;
	[targets addObject:target];
	[self addTarget:target action:@selector(invoke:) forControlEvents:events];
}

- (void)removeActionForIdentifier:(UIActionIdentifier)identifier forControlEvents:(UIControlEvents)events
{
	NSMutableArray<_UIKitActionTarget *> *targets = objc_getAssociatedObject(self, kActionTargetsKey);
	for (_UIKitActionTarget *target in [targets copy]) {
		if (![[target->action identifier] isEqualToString:identifier] || !(target->events & events))
			continue;
		[self removeTarget:target action:@selector(invoke:) forControlEvents:events];
		target->events &= ~events;
		if (target->events == 0)
			[targets removeObjectIdenticalTo:target];
	}
}

- (void)removeAction:(UIAction *)action forControlEvents:(UIControlEvents)events
{
	[self removeActionForIdentifier:[action identifier] forControlEvents:events];
}

- (void)sendAction:(UIAction *)action
{
	[action performWithSender:self target:nil];
}

@end
