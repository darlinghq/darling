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
/* The traits beyond the basic ones, generic trait values, mutable traits and
 * per-object trait overrides. */
#import "UITraitCollectionInternal.h"
#import "UIKitCoreAppearancePrivate.h"
#import <UIKit/UIImageSymbolConfiguration.h>
#import <objc/runtime.h>

/* Built-in traits are identified by their class name. */
#define DEFINE_INTEGER_TRAIT(cls, value) \
	@implementation cls \
	+ (NSInteger)defaultValue { return value; } \
	+ (NSString *)identifier { return @#cls; } \
	+ (NSString *)name { return [@#cls substringFromIndex:7]; } \
	@end

#define DEFINE_OBJECT_TRAIT(cls, value) \
	@implementation cls \
	+ (id<NSObject>)defaultValue { return value; } \
	+ (NSString *)identifier { return @#cls; } \
	+ (NSString *)name { return [@#cls substringFromIndex:7]; } \
	@end

DEFINE_INTEGER_TRAIT(UITraitForceTouchCapability, UIForceTouchCapabilityUnknown)
DEFINE_INTEGER_TRAIT(UITraitLegibilityWeight, UILegibilityWeightUnspecified)
DEFINE_INTEGER_TRAIT(UITraitToolbarItemPresentationSize, UINSToolbarItemPresentationSizeUnspecified)
DEFINE_INTEGER_TRAIT(UITraitImageDynamicRange, UIImageDynamicRangeUnspecified)
DEFINE_OBJECT_TRAIT(UITraitTypesettingLanguage, nil)
DEFINE_INTEGER_TRAIT(UITraitSceneCaptureState, UISceneCaptureStateUnspecified)
DEFINE_INTEGER_TRAIT(UITraitHDRHeadroomUsageLimit, UIHDRHeadroomUsageLimitUnspecified)
DEFINE_OBJECT_TRAIT(UITraitResolvesNaturalAlignmentWithBaseWritingDirection, nil)
DEFINE_INTEGER_TRAIT(UITraitListEnvironment, UIListEnvironmentUnspecified)

/* The tab accessory and split view environments have no public trait class. */
@interface DarlingUITraitTabAccessoryEnvironment : NSObject <UINSIntegerTraitDefinition> @end
DEFINE_INTEGER_TRAIT(DarlingUITraitTabAccessoryEnvironment, UITabAccessoryEnvironmentUnspecified)
@interface DarlingUITraitSplitViewEnvironment : NSObject <UINSIntegerTraitDefinition> @end
DEFINE_INTEGER_TRAIT(DarlingUITraitSplitViewEnvironment, UISplitViewControllerLayoutEnvironmentNone)

/* The traits kept in the collection's own fields. */
static NSArray<Class> *coreTraits(void)
{
	return @[[UITraitUserInterfaceIdiom class], [UITraitUserInterfaceStyle class], [UITraitUserInterfaceLevel class],
	         [UITraitActiveAppearance class], [UITraitHorizontalSizeClass class], [UITraitVerticalSizeClass class],
	         [UITraitDisplayScale class], [UITraitDisplayGamut class], [UITraitAccessibilityContrast class],
	         [UITraitPreferredContentSizeCategory class], [UITraitLayoutDirection class]];
}

static NSInteger integerDefault(Class trait)
{
	return [trait respondsToSelector:@selector(defaultValue)] ? [(Class<UINSIntegerTraitDefinition>)trait defaultValue] : 0;
}

BOOL _UIKitTraitValueIsDefault(Class trait, id value)
{
	if (![trait respondsToSelector:@selector(defaultValue)])
		return NO;
	if ([trait conformsToProtocol:@protocol(UINSIntegerTraitDefinition)])
		return [value integerValue] == [(Class<UINSIntegerTraitDefinition>)trait defaultValue];
	if ([trait conformsToProtocol:@protocol(UICGFloatTraitDefinition)])
		return [value doubleValue] == [(Class<UICGFloatTraitDefinition>)trait defaultValue];
	return [trait conformsToProtocol:@protocol(UIObjectTraitDefinition)]
	    && [value isEqual:[(Class<UIObjectTraitDefinition>)trait defaultValue]];
}

@implementation UITraitCollection (UIKitCoreTraits)

- (id)_valueForTrait:(Class)trait
{
	if (trait == [UITraitUserInterfaceIdiom class]) return _idiom == UIUserInterfaceIdiomUnspecified ? nil : @(_idiom);
	if (trait == [UITraitUserInterfaceStyle class]) return _style == UIUserInterfaceStyleUnspecified ? nil : @(_style);
	if (trait == [UITraitUserInterfaceLevel class]) return _level == UIUserInterfaceLevelUnspecified ? nil : @(_level);
	if (trait == [UITraitActiveAppearance class]) return _active == UIUserInterfaceActiveAppearanceUnspecified ? nil : @(_active);
	if (trait == [UITraitHorizontalSizeClass class]) return _horizontal == UIUserInterfaceSizeClassUnspecified ? nil : @(_horizontal);
	if (trait == [UITraitVerticalSizeClass class]) return _vertical == UIUserInterfaceSizeClassUnspecified ? nil : @(_vertical);
	if (trait == [UITraitDisplayScale class]) return _scale > 0 ? @(_scale) : nil;
	if (trait == [UITraitDisplayGamut class]) return _gamut == UIDisplayGamutUnspecified ? nil : @(_gamut);
	if (trait == [UITraitAccessibilityContrast class]) return _contrast == UIAccessibilityContrastUnspecified ? nil : @(_contrast);
	if (trait == [UITraitPreferredContentSizeCategory class])
		return [_category isEqualToString:UIContentSizeCategoryUnspecified] ? nil : _category;
	if (trait == [UITraitLayoutDirection class]) return _direction == UITraitEnvironmentLayoutDirectionUnspecified ? nil : @(_direction);
	return [_extra objectForKey:NSStringFromClass(trait)];
}

- (void)_setValue:(id)value forTrait:(Class)trait
{
	if (trait == [UITraitUserInterfaceIdiom class]) _idiom = value != nil ? [value integerValue] : UIUserInterfaceIdiomUnspecified;
	else if (trait == [UITraitUserInterfaceStyle class]) _style = [value integerValue];
	else if (trait == [UITraitUserInterfaceLevel class]) _level = value != nil ? [value integerValue] : UIUserInterfaceLevelUnspecified;
	else if (trait == [UITraitActiveAppearance class]) _active = value != nil ? [value integerValue] : UIUserInterfaceActiveAppearanceUnspecified;
	else if (trait == [UITraitHorizontalSizeClass class]) _horizontal = [value integerValue];
	else if (trait == [UITraitVerticalSizeClass class]) _vertical = [value integerValue];
	else if (trait == [UITraitDisplayScale class]) _scale = [value doubleValue];
	else if (trait == [UITraitDisplayGamut class]) _gamut = value != nil ? [value integerValue] : UIDisplayGamutUnspecified;
	else if (trait == [UITraitAccessibilityContrast class]) _contrast = value != nil ? [value integerValue] : UIAccessibilityContrastUnspecified;
	else if (trait == [UITraitPreferredContentSizeCategory class]) _category = value ?: UIContentSizeCategoryUnspecified;
	else if (trait == [UITraitLayoutDirection class]) _direction = value != nil ? [value integerValue] : UITraitEnvironmentLayoutDirectionUnspecified;
	else {
		NSMutableDictionary *extra = [NSMutableDictionary dictionaryWithDictionary:_extra ?: @{}];
		NSString *key = NSStringFromClass(trait);
		if (value != nil)
			[extra setObject:value forKey:key];
		else
			[extra removeObjectForKey:key];
		_extra = [extra copy];
	}
}

- (UITraitCollection *)darlingTraitsWithoutTrait:(Class)trait { return [self _traitsReplacingValue:nil forTrait:trait]; }

- (NSInteger)valueForNSIntegerTrait:(UINSIntegerTrait)trait
{
	NSNumber *value = [self _valueForTrait:trait];
	return value != nil ? [value integerValue] : integerDefault(trait);
}

- (CGFloat)valueForCGFloatTrait:(UICGFloatTrait)trait
{
	NSNumber *value = [self _valueForTrait:trait];
	if (value != nil)
		return [value doubleValue];
	return [(Class)trait respondsToSelector:@selector(defaultValue)] ? [trait defaultValue] : 0;
}

- (id<NSObject>)objectForTrait:(UIObjectTrait)trait
{
	id value = [self _valueForTrait:trait];
	if (value != nil)
		return value;
	return [(Class)trait respondsToSelector:@selector(defaultValue)] ? [trait defaultValue] : nil;
}

#define NAMED_INTEGER(type, getter, factory, cls) \
	- (type)getter { return (type)[self valueForNSIntegerTrait:(UINSIntegerTrait)[cls class]]; } \
	+ (UITraitCollection *)factory:(type)value \
	{ \
		return [self traitCollectionWithNSIntegerValue:value forTrait:(UINSIntegerTrait)[cls class]]; \
	}

NAMED_INTEGER(UIForceTouchCapability, forceTouchCapability, traitCollectionWithForceTouchCapability, UITraitForceTouchCapability)
NAMED_INTEGER(UILegibilityWeight, legibilityWeight, traitCollectionWithLegibilityWeight, UITraitLegibilityWeight)
NAMED_INTEGER(UINSToolbarItemPresentationSize, toolbarItemPresentationSize, traitCollectionWithToolbarItemPresentationSize, UITraitToolbarItemPresentationSize)
NAMED_INTEGER(UIImageDynamicRange, imageDynamicRange, traitCollectionWithImageDynamicRange, UITraitImageDynamicRange)
NAMED_INTEGER(UISceneCaptureState, sceneCaptureState, traitCollectionWithSceneCaptureState, UITraitSceneCaptureState)
NAMED_INTEGER(UIListEnvironment, listEnvironment, traitCollectionWithListEnvironment, UITraitListEnvironment)
NAMED_INTEGER(UIHDRHeadroomUsageLimit, hdrHeadroomUsageLimit, traitCollectionWithHDRHeadroomUsageLimit, UITraitHDRHeadroomUsageLimit)

NAMED_INTEGER(UITabAccessoryEnvironment, tabAccessoryEnvironment, traitCollectionWithTabAccessoryEnvironment, DarlingUITraitTabAccessoryEnvironment)

- (UISplitViewControllerLayoutEnvironment)splitViewControllerLayoutEnvironment
{
	return [self valueForNSIntegerTrait:(UINSIntegerTrait)[DarlingUITraitSplitViewEnvironment class]];
}

+ (UITraitCollection *)traitCollectionWithActiveAppearance:(UIUserInterfaceActiveAppearance)appearance
{
	UITraitCollection *traits = [[UITraitCollection alloc] init];
	traits->_active = appearance;
	return traits;
}

- (NSString *)typesettingLanguage
{
	return (NSString *)[self _valueForTrait:[UITraitTypesettingLanguage class]] ?: @"";
}

+ (UITraitCollection *)traitCollectionWithTypesettingLanguage:(NSString *)language
{
	return [self traitCollectionWithObject:language forTrait:(UIObjectTrait)[UITraitTypesettingLanguage class]];
}

- (BOOL)resolvesNaturalAlignmentWithBaseWritingDirection
{
	return [[self _valueForTrait:[UITraitResolvesNaturalAlignmentWithBaseWritingDirection class]] boolValue];
}

+ (UITraitCollection *)traitCollectionWithResolvesNaturalAlignmentWithBaseWritingDirection:(BOOL)resolves
{
	return [self traitCollectionWithObject:@(resolves)
	                              forTrait:(UIObjectTrait)[UITraitResolvesNaturalAlignmentWithBaseWritingDirection class]];
}

+ (UITraitCollection *)traitCollectionWithTraits:(NS_NOESCAPE UITraitMutations)mutations
{
	return [[[UITraitCollection alloc] init] traitCollectionByModifyingTraits:mutations];
}

- (UITraitCollection *)traitCollectionByModifyingTraits:(NS_NOESCAPE UITraitMutations)mutations
{
	DarlingUIMutableTraits *mutable = [[DarlingUIMutableTraits alloc] _initWithTraits:[self _mutableTraits]];
	mutations(mutable);
	return [mutable->_traits _mutableTraits];
}

- (UITraitCollection *)_traitsReplacingValue:(id)value forTrait:(Class)trait
{
	UITraitCollection *traits = [self _mutableTraits];
	[traits _setValue:value forTrait:trait];
	return [traits _mutableTraits];
}

+ (UITraitCollection *)traitCollectionWithCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait
{
	return [[[UITraitCollection alloc] init] _traitsReplacingValue:@(value) forTrait:trait];
}
- (UITraitCollection *)traitCollectionByReplacingCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait
{
	return [self _traitsReplacingValue:@(value) forTrait:trait];
}
+ (UITraitCollection *)traitCollectionWithNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait
{
	return [[[UITraitCollection alloc] init] _traitsReplacingValue:@(value) forTrait:trait];
}
- (UITraitCollection *)traitCollectionByReplacingNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait
{
	return [self _traitsReplacingValue:@(value) forTrait:trait];
}
+ (UITraitCollection *)traitCollectionWithObject:(id<NSObject>)object forTrait:(UIObjectTrait)trait
{
	return [[[UITraitCollection alloc] init] _traitsReplacingValue:object forTrait:trait];
}
- (UITraitCollection *)traitCollectionByReplacingObject:(id<NSObject>)object forTrait:(UIObjectTrait)trait
{
	return [self _traitsReplacingValue:object forTrait:trait];
}

- (NSSet<UITrait> *)changedTraitsFromTraitCollection:(UITraitCollection *)other
{
	other = other ?: [[UITraitCollection alloc] init];
	NSMutableArray<Class> *traits = [NSMutableArray arrayWithArray:coreTraits()];
	NSMutableSet<NSString *> *names = [NSMutableSet setWithArray:[_extra allKeys] ?: @[]];
	[names addObjectsFromArray:[other->_extra allKeys] ?: @[]];
	for (NSString *name in names) {
		Class cls = NSClassFromString(name);
		if (cls != Nil)
			[traits addObject:cls];
	}
	NSMutableSet<UITrait> *changed = [NSMutableSet set];
	for (Class trait in traits) {
		id first = [self _valueForTrait:trait], second = [other _valueForTrait:trait];
		if (first != second && ![first isEqual:second])
			[changed addObject:(UITrait)trait];
	}
	return changed;
}

+ (NSArray<UITrait> *)systemTraitsAffectingColorAppearance
{
	return @[[UITraitUserInterfaceIdiom class], [UITraitUserInterfaceStyle class], [UITraitUserInterfaceLevel class],
	         [UITraitDisplayGamut class], [UITraitAccessibilityContrast class], [UITraitActiveAppearance class]];
}

+ (NSArray<UITrait> *)systemTraitsAffectingImageLookup
{
	return @[[UITraitUserInterfaceIdiom class], [UITraitUserInterfaceStyle class], [UITraitDisplayScale class],
	         [UITraitDisplayGamut class], [UITraitAccessibilityContrast class], [UITraitLayoutDirection class],
	         [UITraitPreferredContentSizeCategory class]];
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		for (Class trait in coreTraits()) {
			NSString *key = NSStringFromClass(trait);
			/* Interface Builder archives name a system trait after its class
			 * without the UI prefix. */
			NSString *nibKey = [NSString stringWithFormat:@"UITraitCollectionBuiltinTrait-_UITraitName%@",
			                    [key hasPrefix:@"UITrait"] ? [key substringFromIndex:7] : key];
			if ([coder containsValueForKey:nibKey])
				[self _setValue:@([coder decodeIntegerForKey:nibKey]) forTrait:trait];
			else if ([coder containsValueForKey:key])
				[self _setValue:[coder decodeObjectOfClasses:[NSSet setWithObjects:[NSNumber class], [NSString class], nil]
				                                     forKey:key] forTrait:trait];
		}
	}
	return self;
}

/* Only the system traits are archived; an application's own are not. */
- (void)encodeWithCoder:(NSCoder *)coder
{
	for (Class trait in coreTraits()) {
		id value = [self _valueForTrait:trait];
		if (value != nil)
			[coder encodeObject:value forKey:NSStringFromClass(trait)];
	}
}

@end

@implementation DarlingUIMutableTraits

- (instancetype)_initWithTraits:(UITraitCollection *)traits
{
	if ((self = [super init]))
		_traits = traits;
	return self;
}

- (void)_set:(id)value forTrait:(Class)trait
{
	[_traits _setValue:value forTrait:trait];
	if (_changed != nil)
		_changed();
}

- (void)setCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait { [self _set:@(value) forTrait:trait]; }
- (CGFloat)valueForCGFloatTrait:(UICGFloatTrait)trait { return [_traits valueForCGFloatTrait:trait]; }
- (void)setNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait { [self _set:@(value) forTrait:trait]; }
- (NSInteger)valueForNSIntegerTrait:(UINSIntegerTrait)trait { return [_traits valueForNSIntegerTrait:trait]; }
- (void)setObject:(id<NSObject>)object forTrait:(UIObjectTrait)trait { [self _set:object forTrait:trait]; }
- (id<NSObject>)objectForTrait:(UIObjectTrait)trait { return [_traits objectForTrait:trait]; }
- (BOOL)containsTrait:(UITrait)trait { return [_traits _valueForTrait:trait] != nil; }
- (void)removeTrait:(UITrait)trait { [self _set:nil forTrait:trait]; }

#define PROXY(type, getter, setter, cls) \
	- (type)getter { return [_traits getter]; } \
	- (void)setter:(type)value { [self _set:@((NSInteger)value) forTrait:[cls class]]; }

PROXY(UIUserInterfaceIdiom, userInterfaceIdiom, setUserInterfaceIdiom, UITraitUserInterfaceIdiom)
PROXY(UIUserInterfaceStyle, userInterfaceStyle, setUserInterfaceStyle, UITraitUserInterfaceStyle)
PROXY(UITraitEnvironmentLayoutDirection, layoutDirection, setLayoutDirection, UITraitLayoutDirection)
PROXY(UIUserInterfaceSizeClass, horizontalSizeClass, setHorizontalSizeClass, UITraitHorizontalSizeClass)
PROXY(UIUserInterfaceSizeClass, verticalSizeClass, setVerticalSizeClass, UITraitVerticalSizeClass)
PROXY(UIForceTouchCapability, forceTouchCapability, setForceTouchCapability, UITraitForceTouchCapability)
PROXY(UIDisplayGamut, displayGamut, setDisplayGamut, UITraitDisplayGamut)
PROXY(UIAccessibilityContrast, accessibilityContrast, setAccessibilityContrast, UITraitAccessibilityContrast)
PROXY(UIUserInterfaceLevel, userInterfaceLevel, setUserInterfaceLevel, UITraitUserInterfaceLevel)
PROXY(UILegibilityWeight, legibilityWeight, setLegibilityWeight, UITraitLegibilityWeight)
PROXY(UIUserInterfaceActiveAppearance, activeAppearance, setActiveAppearance, UITraitActiveAppearance)
PROXY(UINSToolbarItemPresentationSize, toolbarItemPresentationSize, setToolbarItemPresentationSize, UITraitToolbarItemPresentationSize)
PROXY(UIImageDynamicRange, imageDynamicRange, setImageDynamicRange, UITraitImageDynamicRange)
PROXY(UISceneCaptureState, sceneCaptureState, setSceneCaptureState, UITraitSceneCaptureState)
PROXY(UIListEnvironment, listEnvironment, setListEnvironment, UITraitListEnvironment)
PROXY(UITabAccessoryEnvironment, tabAccessoryEnvironment, setTabAccessoryEnvironment, DarlingUITraitTabAccessoryEnvironment)
PROXY(UISplitViewControllerLayoutEnvironment, splitViewControllerLayoutEnvironment, setSplitViewControllerLayoutEnvironment, DarlingUITraitSplitViewEnvironment)

- (CGFloat)displayScale { return [_traits displayScale]; }
- (void)setDisplayScale:(CGFloat)scale { [self _set:scale > 0 ? @(scale) : nil forTrait:[UITraitDisplayScale class]]; }
- (UIContentSizeCategory)preferredContentSizeCategory { return [_traits preferredContentSizeCategory]; }
- (void)setPreferredContentSizeCategory:(UIContentSizeCategory)category { [self _set:category forTrait:[UITraitPreferredContentSizeCategory class]]; }
- (NSString *)typesettingLanguage { return [_traits typesettingLanguage]; }
- (void)setTypesettingLanguage:(NSString *)language { [self _set:[language copy] forTrait:[UITraitTypesettingLanguage class]]; }
- (BOOL)resolvesNaturalAlignmentWithBaseWritingDirection { return [_traits resolvesNaturalAlignmentWithBaseWritingDirection]; }
- (void)setResolvesNaturalAlignmentWithBaseWritingDirection:(BOOL)value { [self _set:@(value) forTrait:[UITraitResolvesNaturalAlignmentWithBaseWritingDirection class]]; }

@end

static const char overridesKey;

UITraitCollection *_UIKitTraitOverrides(id object)
{
	DarlingUIMutableTraits *overrides = objc_getAssociatedObject(object, &overridesKey);
	return overrides != nil ? overrides->_traits : nil;
}

static DarlingUIMutableTraits *overridesFor(id object, void (^changed)(void))
{
	DarlingUIMutableTraits *overrides = objc_getAssociatedObject(object, &overridesKey);
	if (overrides == nil) {
		overrides = [[DarlingUIMutableTraits alloc] _initWithTraits:[[UITraitCollection alloc] init]];
		overrides->_changed = [changed copy];
		objc_setAssociatedObject(object, &overridesKey, overrides, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return overrides;
}

@implementation UIView (UITraitOverrides)

- (id<UITraitOverrides>)traitOverrides
{
	__weak UIView *view = self;
	return overridesFor(self, ^{ [view _traitsMayHaveChanged]; });
}

/* Overrides take effect as they are set, so nothing is pending. */
- (void)updateTraitsIfNeeded
{
	[self _traitsMayHaveChanged];
}

@end

@implementation UIViewController (UITraitOverrides)

- (id<UITraitOverrides>)traitOverrides
{
	__weak UIViewController *controller = self;
	return overridesFor(self, ^{ [[controller viewIfLoaded] _traitsMayHaveChanged]; });
}

@end

@implementation UIWindowScene (UITraitOverrides)

- (id<UITraitOverrides>)traitOverrides
{
	__weak UIWindowScene *scene = self;
	return overridesFor(self, ^{ [scene _traitsMayHaveChanged]; });
}

@end

@implementation UIPresentationController (UITraitOverrides)

/* The presentation's, else what it presents from, with its own overrides. */
- (UITraitCollection *)traitCollection
{
	UIView *container = [self containerView];
	if (container != nil)
		return [container traitCollection];
	UITraitCollection *traits = [[[self presentingViewController] traitCollection] _mutableTraits]
	    ?: [_UIKitSystemTraits() _mutableTraits];
	UITraitCollection *overrides = _UIKitTraitOverrides(self);
	if (overrides != nil)
		[traits _overlay:overrides];
	return traits;
}

/* They apply to the container of the presentation and so to what it holds. */
- (id<UITraitOverrides>)traitOverrides
{
	__weak UIPresentationController *controller = self;
	return overridesFor(self, ^{ [[controller containerView] _traitsMayHaveChanged]; });
}

@end

@implementation UITraitCollection (UIImageConfiguration)
- (UIImageConfiguration *)imageConfiguration
{
	return [UIImageConfiguration configurationWithTraitCollection:self];
}
@end
