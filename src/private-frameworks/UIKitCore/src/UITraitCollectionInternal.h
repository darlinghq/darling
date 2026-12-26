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
/* UITraitCollection's storage, shared by its two implementation files. */
#import "UIKitPrivate.h"
#import <UIKit/UITraits.h>

@interface UITraitCollection () {
	@public
	UIUserInterfaceIdiom _idiom;
	UIUserInterfaceStyle _style;
	UIUserInterfaceLevel _level;
	UIUserInterfaceSizeClass _horizontal;
	UIUserInterfaceSizeClass _vertical;
	CGFloat _scale;
	UIDisplayGamut _gamut;
	UIAccessibilityContrast _contrast;
	UIContentSizeCategory _category;
	UITraitEnvironmentLayoutDirection _direction;
	UIUserInterfaceActiveAppearance _active;
	/* The values of every other trait, by the trait class's name.  Never
	 * changed in place once shared. */
	NSDictionary<NSString *, id> *_extra;
}
- (UITraitCollection *)_mutableTraits;
- (void)_overlay:(nullable UITraitCollection *)other;
@end

/* Implemented in UITraits.m: the value of any trait, boxed; nil when unspecified. */
@interface UITraitCollection (UIKitCoreTraitValues)
- (nullable id)_valueForTrait:(Class)trait;
- (void)_setValue:(nullable id)value forTrait:(Class)trait;
@end

/* Whether the value of a trait outside the core ones is its default. */
__attribute__((visibility("hidden")))
BOOL _UIKitTraitValueIsDefault(Class trait, id value);

/* The mutable traits handed to mutation blocks and kept as overrides. */
@interface DarlingUIMutableTraits : NSObject <UITraitOverrides> {
	@public
	UITraitCollection *_traits;
	void (^_changed)(void);
}
- (instancetype)_initWithTraits:(UITraitCollection *)traits;
@end

/* The overrides of object, nil when it never asked for them. */
UITraitCollection * _Nullable _UIKitTraitOverrides(id object) __attribute__((visibility("hidden")));
