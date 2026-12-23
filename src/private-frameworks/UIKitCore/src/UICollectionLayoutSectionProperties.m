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
/* The section properties UIKit adds to the CollectionViewCore layout classes. */
#import "UIKitListsPrivate.h"
#import <UIKit/UICollectionViewCompositionalLayout.h>
#import <objc/runtime.h>

/* Darling's own markers; only their distinctness matters here. */
const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateAutomatic = -1;
const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateNormal = 0.998;
const UICollectionLayoutSectionOrthogonalScrollingDecelerationRate UICollectionLayoutSectionOrthogonalScrollingDecelerationRateFast = 0.99;

@implementation UICollectionLayoutSectionOrthogonalScrollingProperties

@synthesize decelerationRate = _decelerationRate, bounce = _bounce;

- (instancetype)init
{
	if ((self = [super init]))
		_decelerationRate = UICollectionLayoutSectionOrthogonalScrollingDecelerationRateAutomatic;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionLayoutSectionOrthogonalScrollingProperties *copy = [[[self class] alloc] init];
	copy.decelerationRate = _decelerationRate;
	copy.bounce = _bounce;
	return copy;
}

@end

static char insetsKey, supplementaryKey, orthogonalKey;

@implementation NSCollectionLayoutSection (UIKitInsets)

- (UIContentInsetsReference)contentInsetsReference
{
	return [objc_getAssociatedObject(self, &insetsKey) integerValue];
}

- (void)setContentInsetsReference:(UIContentInsetsReference)reference
{
	objc_setAssociatedObject(self, &insetsKey, @(reference), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIContentInsetsReference)supplementaryContentInsetsReference
{
	return [objc_getAssociatedObject(self, &supplementaryKey) integerValue];
}

- (void)setSupplementaryContentInsetsReference:(UIContentInsetsReference)reference
{
	objc_setAssociatedObject(self, &supplementaryKey, @(reference), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UICollectionLayoutSectionOrthogonalScrollingProperties *)orthogonalScrollingProperties
{
	UICollectionLayoutSectionOrthogonalScrollingProperties *properties = objc_getAssociatedObject(self, &orthogonalKey);
	if (properties == nil) {
		properties = [[UICollectionLayoutSectionOrthogonalScrollingProperties alloc] init];
		objc_setAssociatedObject(self, &orthogonalKey, properties, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return properties;
}

@end
