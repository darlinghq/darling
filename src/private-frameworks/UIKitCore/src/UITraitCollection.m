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
/* Trait collections and their propagation down the view hierarchy.  A view's
 * traits are computed when asked for: the system's traits, overlaid with the
 * overrides of the view's controllers and superviews.  The cached value only
 * serves to tell when to send traitCollectionDidChange:. */
#import "UITraitCollectionInternal.h"
#import "UIViewExtrasPrivate.h"
#import "UINibLoadingPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import <objc/runtime.h>
#import <objc/message.h>

#define UIKIT_DEFINE_TRAIT(name) @implementation name @end
UIKIT_DEFINE_TRAIT(UITraitUserInterfaceIdiom)
UIKIT_DEFINE_TRAIT(UITraitUserInterfaceStyle)
UIKIT_DEFINE_TRAIT(UITraitUserInterfaceLevel)
UIKIT_DEFINE_TRAIT(UITraitActiveAppearance)
UIKIT_DEFINE_TRAIT(UITraitHorizontalSizeClass)
UIKIT_DEFINE_TRAIT(UITraitVerticalSizeClass)
UIKIT_DEFINE_TRAIT(UITraitDisplayScale)
UIKIT_DEFINE_TRAIT(UITraitDisplayGamut)
UIKIT_DEFINE_TRAIT(UITraitAccessibilityContrast)
UIKIT_DEFINE_TRAIT(UITraitPreferredContentSizeCategory)
UIKIT_DEFINE_TRAIT(UITraitLayoutDirection)

static NSString *const currentTraitsKey = @"org.darling.UIKit.currentTraits";

@implementation UITraitCollection

/* Everything unspecified. */
- (instancetype)init
{
	if ((self = [super init])) {
		_idiom = UIUserInterfaceIdiomUnspecified;
		_level = UIUserInterfaceLevelUnspecified;
		_gamut = UIDisplayGamutUnspecified;
		_contrast = UIAccessibilityContrastUnspecified;
		_category = UIContentSizeCategoryUnspecified;
		_direction = UITraitEnvironmentLayoutDirectionUnspecified;
		_active = UIUserInterfaceActiveAppearanceUnspecified;
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone { return self; }

- (UITraitCollection *)_mutableTraits
{
	UITraitCollection *copy = [[UITraitCollection alloc] init];
	[copy _overlay:self];
	return copy;
}

/* The specified traits of other replace the receiver's. */
- (void)_overlay:(UITraitCollection *)other
{
	if (other == nil)
		return;
	if (other->_idiom != UIUserInterfaceIdiomUnspecified) _idiom = other->_idiom;
	if (other->_style != UIUserInterfaceStyleUnspecified) _style = other->_style;
	if (other->_level != UIUserInterfaceLevelUnspecified) _level = other->_level;
	if (other->_horizontal != UIUserInterfaceSizeClassUnspecified) _horizontal = other->_horizontal;
	if (other->_vertical != UIUserInterfaceSizeClassUnspecified) _vertical = other->_vertical;
	if (other->_scale > 0) _scale = other->_scale;
	if (other->_gamut != UIDisplayGamutUnspecified) _gamut = other->_gamut;
	if (other->_contrast != UIAccessibilityContrastUnspecified) _contrast = other->_contrast;
	if (![other->_category isEqualToString:UIContentSizeCategoryUnspecified]) _category = other->_category;
	if (other->_direction != UITraitEnvironmentLayoutDirectionUnspecified) _direction = other->_direction;
	if (other->_active != UIUserInterfaceActiveAppearanceUnspecified) _active = other->_active;
	if ([other->_extra count] > 0) {
		NSMutableDictionary *extra = [NSMutableDictionary dictionaryWithDictionary:_extra ?: @{}];
		/* A default counts as unspecified in the result. Only trait overrides
		 * hold one, and it replaces the inherited value. */
		for (NSString *name in other->_extra) {
			id value = [other->_extra objectForKey:name];
			if (_UIKitTraitValueIsDefault(NSClassFromString(name), value))
				[extra removeObjectForKey:name];
			else
				[extra setObject:value forKey:name];
		}
		_extra = [extra copy];
	}
}

- (BOOL)isEqual:(id)object
{
	if (object == self)
		return YES;
	if (![object isKindOfClass:[UITraitCollection class]])
		return NO;
	UITraitCollection *o = object;
	return o->_idiom == _idiom && o->_style == _style && o->_level == _level && o->_horizontal == _horizontal
	    && o->_vertical == _vertical && o->_scale == _scale && o->_gamut == _gamut && o->_contrast == _contrast
	    && [o->_category isEqualToString:_category] && o->_direction == _direction && o->_active == _active
	    && (o->_extra == _extra || [o->_extra ?: @{} isEqualToDictionary:_extra ?: @{}]);
}

- (NSUInteger)hash
{
	return (NSUInteger)(_style | _level << 4 | _horizontal << 8 | _vertical << 10) ^ (NSUInteger)(_scale * 100) ^ [_category hash];
}

- (UIUserInterfaceIdiom)userInterfaceIdiom { return _idiom; }
- (UIUserInterfaceStyle)userInterfaceStyle { return _style; }
- (UIUserInterfaceLevel)userInterfaceLevel { return _level; }
- (UIUserInterfaceSizeClass)horizontalSizeClass { return _horizontal; }
- (UIUserInterfaceSizeClass)verticalSizeClass { return _vertical; }
- (CGFloat)displayScale { return _scale; }
- (UIDisplayGamut)displayGamut { return _gamut; }
- (UIAccessibilityContrast)accessibilityContrast { return _contrast; }
- (UIContentSizeCategory)preferredContentSizeCategory { return _category; }
- (UITraitEnvironmentLayoutDirection)layoutDirection { return _direction; }
- (UIUserInterfaceActiveAppearance)activeAppearance { return _active; }

#define SINGLE_TRAIT(selector, type, ivar) \
	+ (UITraitCollection *)selector:(type)value \
	{ \
		UITraitCollection *traits = [[UITraitCollection alloc] init]; \
		traits->ivar = value; \
		return traits; \
	}
SINGLE_TRAIT(traitCollectionWithUserInterfaceIdiom, UIUserInterfaceIdiom, _idiom)
SINGLE_TRAIT(traitCollectionWithUserInterfaceStyle, UIUserInterfaceStyle, _style)
SINGLE_TRAIT(traitCollectionWithUserInterfaceLevel, UIUserInterfaceLevel, _level)
SINGLE_TRAIT(traitCollectionWithHorizontalSizeClass, UIUserInterfaceSizeClass, _horizontal)
SINGLE_TRAIT(traitCollectionWithVerticalSizeClass, UIUserInterfaceSizeClass, _vertical)
SINGLE_TRAIT(traitCollectionWithDisplayScale, CGFloat, _scale)
SINGLE_TRAIT(traitCollectionWithDisplayGamut, UIDisplayGamut, _gamut)
SINGLE_TRAIT(traitCollectionWithAccessibilityContrast, UIAccessibilityContrast, _contrast)
SINGLE_TRAIT(traitCollectionWithPreferredContentSizeCategory, UIContentSizeCategory, _category)
SINGLE_TRAIT(traitCollectionWithLayoutDirection, UITraitEnvironmentLayoutDirection, _direction)

+ (UITraitCollection *)traitCollectionWithTraitsFromCollections:(NSArray<UITraitCollection *> *)collections
{
	UITraitCollection *result = [[UITraitCollection alloc] init];
	for (UITraitCollection *traits in collections)
		[result _overlay:traits];
	return result;
}

- (BOOL)containsTraitsInCollection:(UITraitCollection *)trait
{
	if (trait == nil)
		return NO;
	UITraitCollection *merged = [self _mutableTraits];
	[merged _overlay:trait];
	return [merged isEqual:self];
}

- (BOOL)hasDifferentColorAppearanceComparedToTraitCollection:(UITraitCollection *)other
{
	return other == nil || other->_style != _style || other->_level != _level
	    || other->_contrast != _contrast || other->_gamut != _gamut || other->_idiom != _idiom;
}

+ (UITraitCollection *)currentTraitCollection
{
	UITraitCollection *current = [[NSThread currentThread] threadDictionary][currentTraitsKey];
	return current ?: _UIKitSystemTraits();
}

+ (void)setCurrentTraitCollection:(UITraitCollection *)traits
{
	NSMutableDictionary *dictionary = [[NSThread currentThread] threadDictionary];
	if (traits != nil)
		dictionary[currentTraitsKey] = traits;
	else
		[dictionary removeObjectForKey:currentTraitsKey];
}

- (void)performAsCurrentTraitCollection:(void (NS_NOESCAPE ^)(void))actions
{
	NSMutableDictionary *dictionary = [[NSThread currentThread] threadDictionary];
	UITraitCollection *previous = dictionary[currentTraitsKey];
	[UITraitCollection setCurrentTraitCollection:self];
	@try {
		actions();
	} @finally {
		[UITraitCollection setCurrentTraitCollection:previous];
	}
}

@end

UITraitCollection *_UIKitSystemTraits(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		[UIMHAppearance observeChangesWithHandler:^{ _UIKitSystemTraitsDidChange(); }];
	});
	UITraitCollection *traits = [[UITraitCollection alloc] init];
	traits->_idiom = [[UIDevice currentDevice] userInterfaceIdiom];
	traits->_style = [UIMHAppearance isDark] ? UIUserInterfaceStyleDark : UIUserInterfaceStyleLight;
	traits->_level = UIUserInterfaceLevelBase;
	/* A Mac window has regular size classes in both directions.  GUESS: on iOS too; a phone or a narrow window has compact
	 * ones there. */
	traits->_horizontal = UIUserInterfaceSizeClassRegular;
	traits->_vertical = UIUserInterfaceSizeClassRegular;
	traits->_scale = [[UIScreen mainScreen] scale];
	traits->_gamut = UIDisplayGamutSRGB;
	traits->_contrast = UIAccessibilityContrastNormal;
	traits->_category = UIContentSizeCategoryLarge;
	traits->_direction = UITraitEnvironmentLayoutDirectionLeftToRight;
	traits->_active = UIUserInterfaceActiveAppearanceActive;
	return traits;
}

static UITraitCollection *traitsWithStyle(UITraitCollection *base, UIUserInterfaceStyle style)
{
	if (style == UIUserInterfaceStyleUnspecified)
		return base;
	UITraitCollection *traits = [base _mutableTraits];
	traits->_style = style;
	return traits;
}

static UITraitCollection *traitsWithOverrides(UITraitCollection *base, id object)
{
	UITraitCollection *overrides = _UIKitTraitOverrides(object);
	if (overrides == nil)
		return base;
	UITraitCollection *traits = [base _mutableTraits];
	[traits _overlay:overrides];
	return traits;
}

#pragma mark - Registrations

@interface DarlingUITraitRegistration : NSObject <UITraitChangeRegistration> {
	@public
	NSArray *traits;
	UITraitChangeHandler handler;
	__weak id target;
	SEL action;
	BOOL selfTarget;
}
@end

@implementation DarlingUITraitRegistration
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

static const char registrationsKey, cacheKey, overrideKey;

static NSMutableArray *registrations(id object, BOOL create)
{
	NSMutableArray *list = objc_getAssociatedObject(object, &registrationsKey);
	if (list == nil && create) {
		list = [NSMutableArray array];
		objc_setAssociatedObject(object, &registrationsKey, list, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return list;
}

static BOOL traitDiffers(Class trait, UITraitCollection *a, UITraitCollection *b)
{
	if (trait == [UITraitUserInterfaceIdiom class]) return a->_idiom != b->_idiom;
	if (trait == [UITraitUserInterfaceStyle class]) return a->_style != b->_style;
	if (trait == [UITraitUserInterfaceLevel class]) return a->_level != b->_level;
	if (trait == [UITraitActiveAppearance class]) return a->_active != b->_active;
	if (trait == [UITraitHorizontalSizeClass class]) return a->_horizontal != b->_horizontal;
	if (trait == [UITraitVerticalSizeClass class]) return a->_vertical != b->_vertical;
	if (trait == [UITraitDisplayScale class]) return a->_scale != b->_scale;
	if (trait == [UITraitDisplayGamut class]) return a->_gamut != b->_gamut;
	if (trait == [UITraitAccessibilityContrast class]) return a->_contrast != b->_contrast;
	if (trait == [UITraitPreferredContentSizeCategory class]) return ![a->_category isEqualToString:b->_category];
	if (trait == [UITraitLayoutDirection class]) return a->_direction != b->_direction;
	id first = [a _valueForTrait:trait], second = [b _valueForTrait:trait];
	return first != second && ![first isEqual:second];
}

static void notifyRegistrations(id object, UITraitCollection *previous, UITraitCollection *current)
{
	for (DarlingUITraitRegistration *registration in [registrations(object, NO) copy]) {
		BOOL changed = NO;
		for (Class trait in registration->traits)
			changed = changed || traitDiffers(trait, previous, current);
		if (!changed)
			continue;
		if (registration->handler != nil) {
			registration->handler(object, previous);
			continue;
		}
		id target = registration->selfTarget ? object : registration->target;
		if (target == nil)
			continue;
		/* The action takes no argument, the environment, or the environment and the previous traits. */
		NSUInteger arguments = [[target methodSignatureForSelector:registration->action] numberOfArguments] - 2;
		if (arguments == 0)
			((void (*)(id, SEL))objc_msgSend)(target, registration->action);
		else if (arguments == 1)
			((void (*)(id, SEL, id))objc_msgSend)(target, registration->action, object);
		else
			((void (*)(id, SEL, id, id))objc_msgSend)(target, registration->action, object, previous);
	}
}

static id<UITraitChangeRegistration> addRegistration(id object, NSArray *traits, UITraitChangeHandler handler, id target, SEL action)
{
	DarlingUITraitRegistration *registration = [[DarlingUITraitRegistration alloc] init];
	registration->traits = [traits copy];
	registration->handler = [handler copy];
	registration->target = target;
	registration->selfTarget = target == object;
	registration->action = action;
	[registrations(object, YES) addObject:registration];
	/* Remember the current traits so that the next change is detected. */
	if (objc_getAssociatedObject(object, &cacheKey) == nil)
		objc_setAssociatedObject(object, &cacheKey, [(id<UITraitEnvironment>)object traitCollection], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return registration;
}

#define TRAIT_OBSERVABLE \
	- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withHandler:(UITraitChangeHandler)handler \
	{ return addRegistration(self, traits, handler, nil, NULL); } \
	- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withTarget:(id)target action:(SEL)action \
	{ return addRegistration(self, traits, nil, target, action); } \
	- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withAction:(SEL)action \
	{ return addRegistration(self, traits, nil, self, action); } \
	- (void)unregisterForTraitChanges:(id<UITraitChangeRegistration>)registration \
	{ [registrations(self, NO) removeObjectIdenticalTo:registration]; }

#pragma mark - Environments

@implementation UIView (UITraitEnvironment)

- (UITraitCollection *)traitCollection
{
	UIView *superview = [self superview];
	UIWindowScene *scene = [self isKindOfClass:[UIWindow class]] ? [(UIWindow *)self windowScene] : nil;
	return [self _traitCollectionBelow:superview != nil ? [superview traitCollection]
	    : scene != nil ? [scene traitCollection] : _UIKitSystemTraits()];
}

- (UITraitCollection *)_traitCollectionBelow:(UITraitCollection *)traits
{
	traits = traitsWithOverrides(traits, [self _traitOverrideSource]);
	UIViewController *controller = [self _viewController];
	if (controller != nil) {
		/* The parent's override for this child, then the child's own style. */
		UITraitCollection *override = [controller _parentOverrideTraits];
		if (override != nil) {
			traits = [traits _mutableTraits];
			[traits _overlay:override];
		}
		traits = traitsWithOverrides(traitsWithStyle(traits, [controller overrideUserInterfaceStyle]), controller);
	}
	return _UIKitViewLimitedTraits(self, traitsWithOverrides(traitsWithStyle(traits, [self overrideUserInterfaceStyle]), self));
}

- (id)_traitOverrideSource { return nil; }

- (UIUserInterfaceStyle)overrideUserInterfaceStyle
{
	return [objc_getAssociatedObject(self, &overrideKey) integerValue];
}

- (void)setOverrideUserInterfaceStyle:(UIUserInterfaceStyle)style
{
	objc_setAssociatedObject(self, &overrideKey, @(style), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self _traitsMayHaveChanged];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
}

/* Sends the change callbacks to this view and the views below it, where the
 * traits did change. */
- (void)_traitsMayHaveChanged
{
	[self _traitsMayHaveChangedTo:[self traitCollection]];
}

- (void)_traitsMayHaveChangedTo:(UITraitCollection *)current
{
	UITraitCollection *previous = objc_getAssociatedObject(self, &cacheKey) ?: _UIKitSystemTraits();
	objc_setAssociatedObject(self, &cacheKey, current, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	/* An interface file's size class variations, before anyone hears of the change. */
	_UIKitApplyNibTraitVariations(self, current);
	if (![previous isEqual:current]) {
		[current performAsCurrentTraitCollection:^{
			/* Layer colours are stored resolved, so a dynamic one is set again. */
			if ([self backgroundColor] != nil)
				[self setBackgroundColor:[self backgroundColor]];
			[self setNeedsDisplay];
			[self setNeedsLayout];
			UIViewController *controller = [self _viewController];
			if (controller != nil) {
				[controller traitCollectionDidChange:previous];
				notifyRegistrations(controller, previous, current);
			}
			[self traitCollectionDidChange:previous];
			notifyRegistrations(self, previous, current);
		}];
	}
	static IMP ownGetter;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ ownGetter = class_getMethodImplementation([UIView class], @selector(traitCollection)); });
	for (UIView *subview in [self subviews]) {
		/* Each view starts from what this one has by now: a callback may have
		 * changed it, or moved the view, and a class may have its own getter. */
		if ([subview superview] == self
		    && class_getMethodImplementation(object_getClass(subview), @selector(traitCollection)) == ownGetter)
			[subview _traitsMayHaveChangedTo:[subview _traitCollectionBelow:objc_getAssociatedObject(self, &cacheKey)]];
		else
			[subview _traitsMayHaveChanged];
	}
}

TRAIT_OBSERVABLE

@end

@implementation UIViewController (UITraitEnvironment)

- (UITraitCollection *)traitCollection
{
	if ([self isViewLoaded])
		return [[self view] traitCollection];
	UIViewController *parent = [self parentViewController];
	UITraitCollection *traits = parent != nil ? [parent traitCollection] : _UIKitSystemTraits();
	return traitsWithOverrides(traitsWithStyle(traits, [self overrideUserInterfaceStyle]), self);
}

- (UIUserInterfaceStyle)overrideUserInterfaceStyle
{
	return [objc_getAssociatedObject(self, &overrideKey) integerValue];
}

- (void)setOverrideUserInterfaceStyle:(UIUserInterfaceStyle)style
{
	objc_setAssociatedObject(self, &overrideKey, @(style), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[[self viewIfLoaded] _traitsMayHaveChanged];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
}

TRAIT_OBSERVABLE

@end

@implementation UIScreen (UITraitEnvironment)
- (UITraitCollection *)traitCollection
{
	UITraitCollection *traits = _UIKitSystemTraits();
	traits->_scale = [self scale];
	return traits;
}
- (void)traitCollectionDidChange:(UITraitCollection *)previous {}
@end

@implementation UIWindowScene (UITraitEnvironment)
- (UITraitCollection *)traitCollection { return traitsWithOverrides(_UIKitSystemTraits(), self); }
- (void)traitCollectionDidChange:(UITraitCollection *)previous {}

- (void)_traitsMayHaveChanged
{
	UITraitCollection *current = [self traitCollection];
	UITraitCollection *previous = objc_getAssociatedObject(self, &cacheKey);
	objc_setAssociatedObject(self, &cacheKey, current, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	/* Without a previous collection nobody registered yet. */
	if (previous != nil && ![previous isEqual:current])
		[current performAsCurrentTraitCollection:^{ notifyRegistrations(self, previous, current); }];
	for (UIWindow *window in [self windows])
		[window _traitsMayHaveChanged];
}

TRAIT_OBSERVABLE

@end

/* The system switched between light and dark: every window's views hear of it. */
void _UIKitSystemTraitsDidChange(void)
{
	for (UIScene *scene in [[UIApplication sharedApplication] connectedScenes])
		if ([scene isKindOfClass:[UIWindowScene class]])
			[(UIWindowScene *)scene _traitsMayHaveChanged];
	for (UIWindow *window in [[UIApplication sharedApplication] windows])
		[window _traitsMayHaveChanged];
}
