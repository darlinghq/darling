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
#import "UIKitPrivate.h"
#import <UIKit/UIKitRemainder.h>
#import <objc/runtime.h>

static const void *const kDeferredIdentifierKey = &kDeferredIdentifierKey;
static const void *const kPreferredStyleKey = &kPreferredStyleKey;
static const void *const kBaselineKey = &kBaselineKey;
static const void *const kAspectGuideKey = &kAspectGuideKey;

@interface UIMenuElement (UIKitRemainderPrivate)
- (void)_setTitle:(NSString *)title image:(nullable UIImage *)image;
@end

@interface UIDeferredMenuElementProvider (UIKitRemainderPrivate)
- (void (^)(void (^)(NSArray<UIMenuElement *> *)))_elementProvider;
@end

#pragma mark - Archiving of menu elements

static void encodeElement(NSCoder *coder, UIMenuElement *element)
{
	[coder encodeObject:[element title] forKey:@"UITitle"];
	[coder encodeObject:[element subtitle] forKey:@"UISubtitle"];
}

@implementation UIMenuElement (UIKitRemainderCoding)

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeElement(coder, self);
}

/* The image is not archived: UIImage has no coding yet. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSString *title = [coder decodeObjectOfClass:[NSString class] forKey:@"UITitle"] ?: @"";
	if ((self = [self init])) {
		[self _setTitle:title image:nil];
		[self setSubtitle:[coder decodeObjectOfClass:[NSString class] forKey:@"UISubtitle"]];
	}
	return self;
}

@end

@interface UIMenu (UIKitRemainderCoding)
@end

@implementation UIMenu (UIKitRemainderCoding)

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeElement(coder, self);
	[coder encodeObject:[self identifier] forKey:@"UIIdentifier"];
	[coder encodeInteger:[self options] forKey:@"UIOptions"];
	[coder encodeObject:[self children] forKey:@"UIChildren"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *classes = [NSSet setWithObjects:[NSArray class], [UIMenuElement class], nil];
	/* Interface Builder archives use the unprefixed keys. */
	BOOL nib = [coder containsValueForKey:@"children"];
	UIMenu *menu = [UIMenu menuWithTitle:[coder decodeObjectOfClass:[NSString class] forKey:nib ? @"title" : @"UITitle"] ?: @""
	                               image:nib ? [coder decodeObjectOfClass:[UIImage class] forKey:@"image"] : nil
	                          identifier:[coder decodeObjectOfClass:[NSString class] forKey:nib ? @"identifier" : @"UIIdentifier"]
	                             options:[coder decodeIntegerForKey:nib ? @"options" : @"UIOptions"]
	                            children:[coder decodeObjectOfClasses:classes forKey:nib ? @"children" : @"UIChildren"] ?: @[]];
	[menu setSubtitle:[coder decodeObjectOfClass:[NSString class] forKey:nib ? @"subtitle" : @"UISubtitle"]];
	if (nib && [coder containsValueForKey:@"preferredElementSize"]
	    && [coder decodeIntegerForKey:@"preferredElementSize"] >= 0)
		[menu setPreferredElementSize:[coder decodeIntegerForKey:@"preferredElementSize"]];
	return menu;
}

@end

@implementation UICommandAlternate (UIKitRemainderCoding)

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[self title] forKey:@"UITitle"];
	[coder encodeObject:NSStringFromSelector([self action]) forKey:@"UIAction"];
	[coder encodeInteger:[self modifierFlags] forKey:@"UIModifierFlags"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [UICommandAlternate
		alternateWithTitle:[coder decodeObjectOfClass:[NSString class] forKey:@"UITitle"] ?: @""
		            action:NSSelectorFromString([coder decodeObjectOfClass:[NSString class] forKey:@"UIAction"])
		     modifierFlags:[coder decodeIntegerForKey:@"UIModifierFlags"]];
}

@end

static NSSet *propertyListClasses(void)
{
	return [NSSet setWithObjects:[NSArray class], [NSDictionary class], [NSString class], [NSNumber class],
	                             [NSData class], [NSDate class], nil];
}

static void encodeCommand(NSCoder *coder, UICommand *command)
{
	encodeElement(coder, command);
	[coder encodeObject:NSStringFromSelector([command action]) forKey:@"UIAction"];
	[coder encodeObject:[command propertyList] forKey:@"UIPropertyList"];
	[coder encodeObject:[command alternates] forKey:@"UIAlternates"];
	[coder encodeObject:[command discoverabilityTitle] forKey:@"UIDiscoverabilityTitle"];
	[coder encodeInteger:[command attributes] forKey:@"UIAttributes"];
	[coder encodeInteger:[command state] forKey:@"UIState"];
}

static void decodeCommandState(NSCoder *coder, UICommand *command)
{
	BOOL nib = [coder containsValueForKey:@"title"];
	[command setSubtitle:[coder decodeObjectOfClass:[NSString class] forKey:nib ? @"subtitle" : @"UISubtitle"]];
	[command setDiscoverabilityTitle:[coder decodeObjectOfClass:[NSString class]
	                                                     forKey:nib ? @"discoverabilityTitle" : @"UIDiscoverabilityTitle"]];
	[command setAttributes:[coder decodeIntegerForKey:nib ? @"attributes" : @"UIAttributes"]];
	[command setState:[coder decodeIntegerForKey:nib ? @"state" : @"UIState"]];
}

@interface UICommand (UIKitRemainderCoding)
@end

@implementation UICommand (UIKitRemainderCoding)

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeCommand(coder, self);
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *alternates = [NSSet setWithObjects:[NSArray class], [UICommandAlternate class], nil];
	BOOL nib = [coder containsValueForKey:@"title"];
	NSString *action = [coder decodeObjectOfClass:[NSString class] forKey:nib ? @"action" : @"UIAction"];
	UICommand *command = [UICommand
		commandWithTitle:[coder decodeObjectOfClass:[NSString class] forKey:nib ? @"title" : @"UITitle"] ?: @""
		           image:nib ? [coder decodeObjectOfClass:[UIImage class] forKey:@"image"] : nil
		          action:NSSelectorFromString(action)
		    propertyList:[coder decodeObjectOfClasses:propertyListClasses() forKey:nib ? @"propertyList" : @"UIPropertyList"]
		      alternates:[coder decodeObjectOfClasses:alternates forKey:@"UIAlternates"] ?: @[]];
	decodeCommandState(coder, command);
	return command;
}

@end

@interface UIKeyCommand (UIKitRemainderCoding)
@end

@implementation UIKeyCommand (UIKitRemainderCoding)

- (void)encodeWithCoder:(NSCoder *)coder
{
	encodeCommand(coder, self);
	[coder encodeObject:[self input] forKey:@"UIInput"];
	[coder encodeInteger:[self modifierFlags] forKey:@"UIModifierFlags"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *alternates = [NSSet setWithObjects:[NSArray class], [UICommandAlternate class], nil];
	UIKeyCommand *command = [UIKeyCommand
		commandWithTitle:[coder decodeObjectOfClass:[NSString class] forKey:@"UITitle"] ?: @""
		           image:nil
		          action:NSSelectorFromString([coder decodeObjectOfClass:[NSString class] forKey:@"UIAction"])
		           input:[coder decodeObjectOfClass:[NSString class] forKey:@"UIInput"] ?: @""
		   modifierFlags:[coder decodeIntegerForKey:@"UIModifierFlags"]
		    propertyList:[coder decodeObjectOfClasses:propertyListClasses() forKey:@"UIPropertyList"]
		      alternates:[coder decodeObjectOfClasses:alternates forKey:@"UIAlternates"] ?: @[]];
	decodeCommandState(coder, command);
	return command;
}

@end

@implementation UIFontDescriptor (UIKitRemainderCoding)

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[self fontAttributes] forKey:@"UIFontDescriptorAttributes"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *classes = [NSSet setWithObjects:[NSDictionary class], [NSArray class], [NSString class], [NSNumber class], nil];
	return (id)[self initWithFontAttributes:[coder decodeObjectOfClasses:classes
	                                                             forKey:@"UIFontDescriptorAttributes"] ?: @{}];
}

@end

#pragma mark - Deferred elements

@implementation UIDeferredMenuElement (UIKitRemainder)

/* The elements come from the first responder that offers a provider for this
 * element, looked for when the menu is shown. */
+ (instancetype)elementUsingFocusWithIdentifier:(UIDeferredMenuElementIdentifier)identifier shouldCacheItems:(BOOL)cache
{
	__block __weak UIDeferredMenuElement *weak = nil;
	UIDeferredMenuElementProviderBlock block = ^(void (^completion)(NSArray<UIMenuElement *> *)) {
		for (UIResponder *responder = _UIKitCurrentFirstResponder(); responder != nil; responder = [responder nextResponder]) {
			UIDeferredMenuElementProvider *provider = [(id)responder providerForDeferredMenuElement:weak];
			if (provider != nil) {
				[provider _elementProvider](completion);
				return;
			}
		}
		completion(@[]);
	};
	UIDeferredMenuElement *element = cache ? [self elementWithProvider:block] : [self elementWithUncachedProvider:block];
	weak = element;
	objc_setAssociatedObject(element, kDeferredIdentifierKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
	return element;
}

- (UIDeferredMenuElementIdentifier)identifier
{
	return objc_getAssociatedObject(self, kDeferredIdentifierKey) ?: @"";
}

@end

#pragma mark - Members

@implementation UIFont (UIKitRemainder)

+ (UIFont *)systemFontOfSize:(CGFloat)size weight:(UIFontWeight)weight width:(UIFontWidth)width
{
	UIFontDescriptor *base = [[self systemFontOfSize:size weight:weight] fontDescriptor];
	NSDictionary *traits = @{NSFontWeightTrait : @(weight), NSFontWidthTrait : @(width)};
	UIFontDescriptor *descriptor = (id)[base fontDescriptorByAddingAttributes:@{NSFontTraitsAttribute : traits}];
	return [self fontWithDescriptor:descriptor size:size] ?: [self systemFontOfSize:size weight:weight];
}

@end

@implementation UIButton (UIKitRemainder)

- (UIBehavioralStyle)preferredBehavioralStyle
{
	return [objc_getAssociatedObject(self, kPreferredStyleKey) integerValue];
}

- (void)setPreferredBehavioralStyle:(UIBehavioralStyle)style
{
	objc_setAssociatedObject(self, kPreferredStyleKey, @(style), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIBehavioralStyle)behavioralStyle
{
	UIBehavioralStyle preferred = [self preferredBehavioralStyle];
	return preferred != UIBehavioralStyleAutomatic ? preferred : UIBehavioralStyleMac;
}

@end


/* UIContentSizeCategoryAdjusting (iOS 10).  The setting is kept but changes
 * nothing: a Mac Catalyst process does not scale fonts with the content size
 * category (see UIFontMetrics), so a preferred font never needs replacing. */
static const char kAdjustsFontKey;

static BOOL adjustsFont(id object)
{
	return [objc_getAssociatedObject(object, &kAdjustsFontKey) boolValue];
}

static void setAdjustsFont(id object, BOOL adjusts)
{
	objc_setAssociatedObject(object, &kAdjustsFontKey, adjusts ? @YES : nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@implementation UILabel (UIContentSizeCategoryAdjusting)
- (BOOL)adjustsFontForContentSizeCategory { return adjustsFont(self); }
- (void)setAdjustsFontForContentSizeCategory:(BOOL)adjusts { setAdjustsFont(self, adjusts); }
@end

@implementation UITextField (UIContentSizeCategoryAdjusting)
- (BOOL)adjustsFontForContentSizeCategory { return adjustsFont(self); }
- (void)setAdjustsFontForContentSizeCategory:(BOOL)adjusts { setAdjustsFont(self, adjusts); }
@end

@implementation UITextView (UIContentSizeCategoryAdjusting)
- (BOOL)adjustsFontForContentSizeCategory { return adjustsFont(self); }
- (void)setAdjustsFontForContentSizeCategory:(BOOL)adjusts { setAdjustsFont(self, adjusts); }
@end

@implementation UIScreen (UIKitRemainder)

/* The snapshot of the key window, where views can give one; else an empty view
 * of the screen's size. */
- (UIView *)snapshotViewAfterScreenUpdates:(BOOL)afterUpdates
{
	UIWindow *window = nil;
	for (UIWindow *each in [[UIApplication sharedApplication] windows])
		if (window == nil || [each isKeyWindow])
			window = each;
	UIView *snapshot = nil;
	if ([window respondsToSelector:@selector(snapshotViewAfterScreenUpdates:)])
		snapshot = [(id)window snapshotViewAfterScreenUpdates:afterUpdates];
	return snapshot ?: [[UIView alloc] initWithFrame:[self bounds]];
}

@end

@implementation UIContextMenuInteraction (UIKitRemainder)

/* The native menu cannot be changed while it is shown, so there is no visible
 * menu to update. */
- (void)updateVisibleMenuWithBlock:(NS_NOESCAPE UIMenu *(^)(UIMenu *))block
{
}

@end

static void finishSymbolEffect(UISymbolEffectCompletion completion)
{
	if (completion == nil)
		return;
	dispatch_async(dispatch_get_main_queue(), ^{
		completion([[UISymbolEffectCompletionContext alloc] init]);
	});
}

/* Symbols are not animated; completion handlers run at once. */
@implementation UIImageView (UIKitRemainder)

- (void)addSymbolEffect:(id)effect options:(id)options animated:(BOOL)animated completion:(UISymbolEffectCompletion)completion
{
	finishSymbolEffect(completion);
}

- (void)removeSymbolEffectOfType:(id)effect options:(id)options animated:(BOOL)animated completion:(UISymbolEffectCompletion)completion
{
	finishSymbolEffect(completion);
}

- (void)setSymbolImage:(UIImage *)image withContentTransition:(id)transition options:(id)options
            completion:(UISymbolEffectCompletion)completion
{
	[self setImage:image];
	finishSymbolEffect(completion);
}

@end

@implementation UIAction (UIKitRemainder)

/* A Mac has no camera text capture to offer: the action is disabled. */
+ (instancetype)captureTextFromCameraActionForResponder:(UIResponder *)responder identifier:(UIActionIdentifier)identifier
{
	UIAction *action = [self actionWithTitle:@"Capture Text From Camera" image:nil identifier:identifier
	                                 handler:^(UIAction *sender) {}];
	[action setAttributes:UIMenuElementAttributesDisabled];
	return action;
}

@end

#pragma mark - Aspect fitting

@interface _UIAspectFitLayoutGuide : UILayoutGuide <UILayoutGuideAspectFitting>
@end

/* The largest rectangle of the aspect ratio that fits the safe area, centred. */
@implementation _UIAspectFitLayoutGuide {
	CGFloat _aspectRatio;
	NSLayoutConstraint *_ratio;
}

- (CGFloat)aspectRatio { return _aspectRatio; }

- (void)setAspectRatio:(CGFloat)ratio
{
	_aspectRatio = MIN(MAX(ratio, 0.01), 100);
	[_ratio setActive:NO];
	_ratio = [[self widthAnchor] constraintEqualToAnchor:[self heightAnchor] multiplier:_aspectRatio];
	[_ratio setActive:YES];
}

@end

@implementation UIWindow (UIKitRemainder)

- (UILayoutGuide<UILayoutGuideAspectFitting> *)safeAreaAspectFitLayoutGuide
{
	_UIAspectFitLayoutGuide *guide = objc_getAssociatedObject(self, kAspectGuideKey);
	if (guide == nil) {
		guide = [[_UIAspectFitLayoutGuide alloc] init];
		[self addLayoutGuide:guide];
		UILayoutGuide *safe = [self safeAreaLayoutGuide];
		NSLayoutConstraint *width = [[guide widthAnchor] constraintEqualToAnchor:[safe widthAnchor]];
		NSLayoutConstraint *height = [[guide heightAnchor] constraintEqualToAnchor:[safe heightAnchor]];
		[width setPriority:750];
		[height setPriority:750];
		[NSLayoutConstraint activateConstraints:@[
			[[guide centerXAnchor] constraintEqualToAnchor:[safe centerXAnchor]],
			[[guide centerYAnchor] constraintEqualToAnchor:[safe centerYAnchor]],
			[[guide widthAnchor] constraintLessThanOrEqualToAnchor:[safe widthAnchor]],
			[[guide heightAnchor] constraintLessThanOrEqualToAnchor:[safe heightAnchor]],
			width, height,
		]];
		[guide setAspectRatio:1];
		objc_setAssociatedObject(self, kAspectGuideKey, guide, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return guide;
}

@end
