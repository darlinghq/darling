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
/* The rest of the bar items, badges, item groups, the navigation item and the
 * bars' settings, kept beside the classes themselves. */
#import "UIKitBarsPrivate.h"
#import "UIInputPrivate.h"
#import <objc/runtime.h>

#define KEY(getter) sel_getName(@selector(getter))
#define CHANGED_ITEM [self _changed]
#define OBJECT(getter, setter, type, policy, changed) \
	- (type)getter { return objc_getAssociatedObject(self, KEY(getter)); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, KEY(getter), value, policy); changed; }
#define SCALAR(getter, setter, type, message, fallback, changed) \
	- (type)getter { NSNumber *n = objc_getAssociatedObject(self, KEY(getter)); return n != nil ? (type)[n message] : (fallback); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, KEY(getter), @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC); changed; }
#define STRUCT(getter, setter, type, zero, changed) \
	- (type)getter { type value = zero; [objc_getAssociatedObject(self, KEY(getter)) getValue:&value]; return value; } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, KEY(getter), [NSValue valueWithBytes:&value objCType:@encode(type)], \
	                             OBJC_ASSOCIATION_RETAIN_NONATOMIC); changed; }
#define COPY OBJC_ASSOCIATION_COPY_NONATOMIC
#define RETAIN OBJC_ASSOCIATION_RETAIN_NONATOMIC

/* Values set for a state and bar metrics. */
static void storeValue(id object, const void *key, NSString *slot, id value)
{
	NSMutableDictionary *values = objc_getAssociatedObject(object, key);
	if (values == nil) {
		values = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(object, key, values, RETAIN);
	}
	[values setValue:value forKey:slot];
}

static id storedValue(id object, const void *key, NSString *slot)
{
	return [objc_getAssociatedObject(object, key) objectForKey:slot];
}

/* Associated objects cannot be weak; store a block that captures the target weakly. */
static id weakAssociatedObject(id object, const void *key)
{
	id (^box)(void) = objc_getAssociatedObject(object, key);
	return box ? box() : nil;
}

static void setWeakAssociatedObject(id object, const void *key, id value)
{
	if (value == nil) {
		objc_setAssociatedObject(object, key, nil, OBJC_ASSOCIATION_ASSIGN);
		return;
	}
	__weak id weakValue = value;
	objc_setAssociatedObject(object, key, ^id { return weakValue; }, COPY);
}

#define SLOT(a, b) [NSString stringWithFormat:@"%ld.%ld", (long)(a), (long)(b)]

void _UIKitShowBarMenu(UIMenu *menu, UIView *view)
{
	UIMHHostWindow *host = [[[view window] windowScene] _hostWindow];
	if (host == nil)
		return;
	[host popUpMenuItems:_UIKitMenuItems([menu children], view)
	          atLocation:[view convertPoint:CGPointMake(0, [view bounds].size.height) toView:nil]];
}

#pragma mark - Items

@implementation UIBarItem (UIKitAdditions)
OBJECT(landscapeImagePhone, setLandscapeImagePhone, UIImage *, RETAIN, CHANGED_ITEM)
OBJECT(largeContentSizeImage, setLargeContentSizeImage, UIImage *, RETAIN, )
STRUCT(imageInsets, setImageInsets, UIEdgeInsets, UIEdgeInsetsZero, CHANGED_ITEM)
STRUCT(landscapeImagePhoneInsets, setLandscapeImagePhoneInsets, UIEdgeInsets, UIEdgeInsetsZero, )
STRUCT(largeContentSizeImageInsets, setLargeContentSizeImageInsets, UIEdgeInsets, UIEdgeInsetsZero, )
@end

@implementation UIBarButtonItemBadge {
	NSString *_stringValue;
	UIColor *_backgroundColor;
	UIColor *_foregroundColor;
	UIFont *_font;
}

+ (instancetype)badgeWithString:(NSString *)string
{
	UIBarButtonItemBadge *badge = [[self alloc] init];
	badge->_stringValue = [string copy];
	return badge;
}

+ (instancetype)badgeWithCount:(NSUInteger)count
{
	return [self badgeWithString:[NSString stringWithFormat:@"%lu", (unsigned long)count]];
}

+ (instancetype)indicatorBadge { return [[self alloc] init]; }
- (NSString *)stringValue { return _stringValue; }
- (UIColor *)backgroundColor { return _backgroundColor ?: [UIColor redColor]; }
- (void)setBackgroundColor:(UIColor *)color { _backgroundColor = [color copy]; }
- (UIColor *)foregroundColor { return _foregroundColor ?: [UIColor whiteColor]; }
- (void)setForegroundColor:(UIColor *)color { _foregroundColor = [color copy]; }
- (UIFont *)font { return _font; }
- (void)setFont:(UIFont *)font { _font = font; }

- (id)copyWithZone:(NSZone *)zone
{
	UIBarButtonItemBadge *copy = [[[self class] allocWithZone:zone] init];
	copy->_stringValue = _stringValue;
	copy->_backgroundColor = _backgroundColor;
	copy->_foregroundColor = _foregroundColor;
	copy->_font = _font;
	return copy;
}

@end

@implementation UIBarButtonItem (UIKitAdditions)

- (instancetype)initWithImage:(UIImage *)image landscapeImagePhone:(UIImage *)landscape style:(UIBarButtonItemStyle)style
                       target:(id)target action:(SEL)action
{
	if ((self = [self initWithImage:image style:style target:target action:action]))
		[self setLandscapeImagePhone:landscape];
	return self;
}

/* The action gives the title and image. */
- (void)_takeAction:(UIAction *)action
{
	if (action == nil)
		return;
	[self setPrimaryAction:action];
	if ([self _systemItem] < 0) {
		[self setTitle:[action title]];
		[self setImage:[action image]];
	}
}

- (instancetype)initWithPrimaryAction:(UIAction *)action { return [self initWithPrimaryAction:action menu:nil]; }

- (instancetype)initWithPrimaryAction:(UIAction *)action menu:(UIMenu *)menu
{
	if ((self = [self init])) {
		[self _takeAction:action];
		[self setMenu:menu];
	}
	return self;
}

- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)item primaryAction:(UIAction *)action
{
	return [self initWithBarButtonSystemItem:item primaryAction:action menu:nil];
}

- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)item menu:(UIMenu *)menu
{
	return [self initWithBarButtonSystemItem:item primaryAction:nil menu:menu];
}

- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)item primaryAction:(UIAction *)action menu:(UIMenu *)menu
{
	if ((self = [self initWithBarButtonSystemItem:item target:nil action:NULL])) {
		[self _takeAction:action];
		[self setMenu:menu];
	}
	return self;
}

- (instancetype)initWithTitle:(NSString *)title menu:(UIMenu *)menu
{
	if ((self = [self initWithTitle:title style:UIBarButtonItemStylePlain target:nil action:NULL]))
		[self setMenu:menu];
	return self;
}

- (instancetype)initWithImage:(UIImage *)image menu:(UIMenu *)menu
{
	if ((self = [self initWithImage:image style:UIBarButtonItemStylePlain target:nil action:NULL]))
		[self setMenu:menu];
	return self;
}

- (instancetype)initWithTitle:(NSString *)title image:(UIImage *)image target:(id)target action:(SEL)action menu:(UIMenu *)menu
{
	if ((self = [self initWithTitle:title style:UIBarButtonItemStylePlain target:target action:action])) {
		[self setImage:image];
		[self setMenu:menu];
	}
	return self;
}

+ (UIBarButtonItem *)fixedSpaceItem { return [self fixedSpaceItemOfWidth:0]; }

- (UIBarButtonItemGroup *)creatingFixedGroup
{
	return [UIBarButtonItemGroup fixedGroupWithRepresentativeItem:nil items:@[self]];
}

- (UIBarButtonItemGroup *)creatingMovableGroupWithCustomizationIdentifier:(NSString *)identifier
{
	return [UIBarButtonItemGroup movableGroupWithCustomizationIdentifier:identifier representativeItem:nil items:@[self]];
}

- (UIBarButtonItemGroup *)creatingOptionalGroupWithCustomizationIdentifier:(NSString *)identifier
                                                    inDefaultCustomization:(BOOL)inDefault
{
	return [UIBarButtonItemGroup optionalGroupWithCustomizationIdentifier:identifier inDefaultCustomization:inDefault
	                                                   representativeItem:nil items:@[self]];
}

@dynamic buttonGroup;

OBJECT(primaryAction, setPrimaryAction, UIAction *, RETAIN, CHANGED_ITEM)
OBJECT(menu, setMenu, UIMenu *, COPY, CHANGED_ITEM)
SCALAR(preferredMenuElementOrder, setPreferredMenuElementOrder, NSInteger, integerValue, 0, )
SCALAR(changesSelectionAsPrimaryAction, setChangesSelectionAsPrimaryAction, BOOL, boolValue, NO, )
SCALAR(isSelected, setSelected, BOOL, boolValue, NO, CHANGED_ITEM)
SCALAR(isHidden, setHidden, BOOL, boolValue, NO, CHANGED_ITEM)
SCALAR(isSymbolAnimationEnabled, setSymbolAnimationEnabled, BOOL, boolValue, NO, )
OBJECT(menuRepresentation, setMenuRepresentation, UIMenuElement *, RETAIN, )
SCALAR(hidesSharedBackground, setHidesSharedBackground, BOOL, boolValue, NO, )
SCALAR(sharesBackground, setSharesBackground, BOOL, boolValue, YES, )
OBJECT(identifier, setIdentifier, NSString *, COPY, )
OBJECT(possibleTitles, setPossibleTitles, NSSet *, COPY, CHANGED_ITEM)
OBJECT(badge, setBadge, UIBarButtonItemBadge *, COPY, CHANGED_ITEM)

/* Symbol effects are not animated. */
- (void)addSymbolEffect:(id)effect {}
- (void)addSymbolEffect:(id)effect options:(id)options {}
- (void)addSymbolEffect:(id)effect options:(id)options animated:(BOOL)animated {}
- (void)removeSymbolEffectOfType:(id)effect {}
- (void)removeSymbolEffectOfType:(id)effect options:(id)options {}
- (void)removeSymbolEffectOfType:(id)effect options:(id)options animated:(BOOL)animated {}
- (void)removeAllSymbolEffects {}
- (void)removeAllSymbolEffectsWithOptions:(id)options {}
- (void)removeAllSymbolEffectsWithOptions:(id)options animated:(BOOL)animated {}
- (void)setSymbolImage:(UIImage *)image withContentTransition:(id)transition { [self setImage:image]; }
- (void)setSymbolImage:(UIImage *)image withContentTransition:(id)transition options:(id)options { [self setImage:image]; }

- (void)setBackgroundImage:(UIImage *)image forState:(NSUInteger)state barMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backgroundImageForState:barMetrics:), SLOT(state, metrics), image);
	[self _changed];
}
- (UIImage *)backgroundImageForState:(NSUInteger)state barMetrics:(UIBarMetrics)metrics
{
	return storedValue(self, KEY(backgroundImageForState:barMetrics:), SLOT(state, metrics));
}
- (void)setBackgroundImage:(UIImage *)image forState:(NSUInteger)state style:(UIBarButtonItemStyle)style
                barMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backgroundImageForState:style:barMetrics:), SLOT(state, metrics * 16 + style), image);
	[self _changed];
}
- (UIImage *)backgroundImageForState:(NSUInteger)state style:(UIBarButtonItemStyle)style barMetrics:(UIBarMetrics)metrics
{
	return storedValue(self, KEY(backgroundImageForState:style:barMetrics:), SLOT(state, metrics * 16 + style));
}
- (void)setBackgroundVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backgroundVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics), @(adjustment));
}
- (CGFloat)backgroundVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)metrics
{
	return [storedValue(self, KEY(backgroundVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics)) doubleValue];
}
- (void)setTitlePositionAdjustment:(UIOffset)adjustment forBarMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(titlePositionAdjustmentForBarMetrics:), SLOT(0, metrics),
	           [NSValue valueWithBytes:&adjustment objCType:@encode(UIOffset)]);
}
- (UIOffset)titlePositionAdjustmentForBarMetrics:(UIBarMetrics)metrics
{
	UIOffset offset = UIOffsetZero;
	[storedValue(self, KEY(titlePositionAdjustmentForBarMetrics:), SLOT(0, metrics)) getValue:&offset];
	return offset;
}
- (void)setBackButtonBackgroundImage:(UIImage *)image forState:(NSUInteger)state barMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backButtonBackgroundImageForState:barMetrics:), SLOT(state, metrics), image);
}
- (UIImage *)backButtonBackgroundImageForState:(NSUInteger)state barMetrics:(UIBarMetrics)metrics
{
	return storedValue(self, KEY(backButtonBackgroundImageForState:barMetrics:), SLOT(state, metrics));
}
- (void)setBackButtonTitlePositionAdjustment:(UIOffset)adjustment forBarMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backButtonTitlePositionAdjustmentForBarMetrics:), SLOT(0, metrics),
	           [NSValue valueWithBytes:&adjustment objCType:@encode(UIOffset)]);
}
- (UIOffset)backButtonTitlePositionAdjustmentForBarMetrics:(UIBarMetrics)metrics
{
	UIOffset offset = UIOffsetZero;
	[storedValue(self, KEY(backButtonTitlePositionAdjustmentForBarMetrics:), SLOT(0, metrics)) getValue:&offset];
	return offset;
}
- (void)setBackButtonBackgroundVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backButtonBackgroundVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics), @(adjustment));
}
- (CGFloat)backButtonBackgroundVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)metrics
{
	return [storedValue(self, KEY(backButtonBackgroundVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics)) doubleValue];
}

#pragma mark Drawing

- (UIImage *)_systemImage
{
	static NSString *const names[] = {
		nil, nil, nil, nil, @"plus", nil, nil, @"square.and.pencil", @"arrowshape.turn.up.left",
		@"square.and.arrow.up", @"folder", @"book", @"magnifyingglass", @"arrow.clockwise", @"xmark",
		@"camera", @"trash", @"play.fill", @"pause.fill", @"backward.fill", @"forward.fill",
		@"arrow.uturn.backward", @"arrow.uturn.forward", nil, @"xmark", @"apple.writing.tools",
	};
	NSInteger item = [self _systemItem];
	if (item < 0 || item > UIBarButtonSystemItemWritingTools || names[item] == nil)
		return nil;
	return [UIImage systemImageNamed:names[item]];
}

- (void)_styleView:(UIView *)view appearance:(UIBarButtonItemAppearance *)appearance
{
	if (![view isKindOfClass:[UIButton class]])
		return;
	UIButton *button = (UIButton *)view;
	NSDictionary *own = [self titleTextAttributesForState:UIControlStateNormal];
	UIBarButtonItemStateAppearance *state = [self isEnabled] ? [appearance normal] : [appearance disabled];
	NSDictionary *fromBar = [state titleTextAttributes];
	UIColor *tint = _UIKitBarsHaveGlass() && [self style] == UIBarButtonItemStyleDone ? nil : [self tintColor];
	UIColor *color = own[NSForegroundColorAttributeName] ?: tint ?: fromBar[NSForegroundColorAttributeName];
	if (color != nil) {
		[button setTitleColor:color forState:UIControlStateNormal];
		[button setTintColor:color];
	}
	UIFont *font = own[NSFontAttributeName] ?: fromBar[NSFontAttributeName];
	if (font != nil)
		[[button titleLabel] setFont:font];
}

- (void)_activateFromView:(UIView *)view
{
	if ([self changesSelectionAsPrimaryAction])
		[self setSelected:![self isSelected]];
	if ([self primaryAction] != nil)
		[[self primaryAction] performWithSender:self target:nil];
	else if ([self action] != NULL)
		[[UIApplication sharedApplication] sendAction:[self action] to:[self target] from:self forEvent:nil];
	else if ([self menu] != nil)
		_UIKitShowBarMenu([self menu], view);
}

@end

#pragma mark - Item groups

@implementation UIBarButtonItemGroup (UIKitAdditions)

+ (instancetype)_groupWithItems:(NSArray<UIBarButtonItem *> *)items representative:(UIBarButtonItem *)representative
{
	return [[self alloc] initWithBarButtonItems:items representativeItem:representative];
}

+ (instancetype)fixedGroupWithRepresentativeItem:(UIBarButtonItem *)representative items:(NSArray *)items
{
	return [self _groupWithItems:items representative:representative];
}

+ (instancetype)movableGroupWithCustomizationIdentifier:(NSString *)identifier
                                     representativeItem:(UIBarButtonItem *)representative items:(NSArray *)items
{
	return [self _groupWithItems:items representative:representative];
}

+ (instancetype)optionalGroupWithCustomizationIdentifier:(NSString *)identifier inDefaultCustomization:(BOOL)inDefault
                                      representativeItem:(UIBarButtonItem *)representative items:(NSArray *)items
{
	UIBarButtonItemGroup *group = [self _groupWithItems:items representative:representative];
	/* Without a customization interface only the default set is shown. */
	[group setHidden:!inDefault];
	return group;
}

+ (instancetype)groupWithFixedSpace
{
	return [self _groupWithItems:@[[UIBarButtonItem fixedSpaceItem]] representative:nil];
}

SCALAR(isAlwaysAvailable, setAlwaysAvailable, BOOL, boolValue, NO, )
OBJECT(menuRepresentation, setMenuRepresentation, UIMenuElement *, RETAIN, )
SCALAR(isHidden, setHidden, BOOL, boolValue, NO, )

@end

@implementation UITabBarItem (UIKitAdditions)
OBJECT(finishedSelectedImage, setFinishedSelectedImage_, UIImage *, RETAIN, )
OBJECT(finishedUnselectedImage, setFinishedUnselectedImage_, UIImage *, RETAIN, )

- (void)setFinishedSelectedImage:(UIImage *)selected withFinishedUnselectedImage:(UIImage *)unselected
{
	[self setFinishedSelectedImage_:selected];
	[self setFinishedUnselectedImage_:unselected];
	[self setSelectedImage:selected];
	[self setImage:unselected];
}

- (void)setBadgeTextAttributes:(NSDictionary *)attributes forState:(NSUInteger)state
{
	storeValue(self, KEY(badgeTextAttributesForState:), SLOT(state, 0), [attributes copy]);
	[self _changed];
}
- (NSDictionary *)badgeTextAttributesForState:(NSUInteger)state
{
	return storedValue(self, KEY(badgeTextAttributesForState:), SLOT(state, 0));
}
STRUCT(titlePositionAdjustment, setTitlePositionAdjustment, UIOffset, UIOffsetZero, CHANGED_ITEM)
OBJECT(standardAppearance, setStandardAppearance, UITabBarAppearance *, COPY, CHANGED_ITEM)
OBJECT(scrollEdgeAppearance, setScrollEdgeAppearance, UITabBarAppearance *, COPY, )
@end

#pragma mark - Navigation item

#define CHANGED_NAVIGATION [self _changed]

@interface UINavigationItem (UIKitCoreChanged)
- (void)_changed;
@end

@implementation UINavigationItem (UIKitAdditions)

OBJECT(attributedTitle, setAttributedTitle, NSAttributedString *, COPY, CHANGED_NAVIGATION)
OBJECT(subtitle, setSubtitle, NSString *, COPY, CHANGED_NAVIGATION)
OBJECT(attributedSubtitle, setAttributedSubtitle, NSAttributedString *, COPY, CHANGED_NAVIGATION)
OBJECT(subtitleView, setSubtitleView, UIView *, RETAIN, CHANGED_NAVIGATION)
OBJECT(largeTitle, setLargeTitle, NSString *, COPY, CHANGED_NAVIGATION)
OBJECT(largeSubtitle, setLargeSubtitle, NSString *, COPY, CHANGED_NAVIGATION)
OBJECT(largeAttributedSubtitle, setLargeAttributedSubtitle, NSAttributedString *, COPY, CHANGED_NAVIGATION)
OBJECT(largeSubtitleView, setLargeSubtitleView, UIView *, RETAIN, CHANGED_NAVIGATION)
SCALAR(backButtonDisplayMode, setBackButtonDisplayMode, UINavigationItemBackButtonDisplayMode, integerValue,
       UINavigationItemBackButtonDisplayModeDefault, CHANGED_NAVIGATION)
OBJECT(backAction, setBackAction, UIAction *, RETAIN, CHANGED_NAVIGATION)
- (UIMenu *(^)(NSArray<UIMenuElement *> *))titleMenuProvider { return objc_getAssociatedObject(self, KEY(titleMenuProvider)); }
- (void)setTitleMenuProvider:(UIMenu *(^)(NSArray<UIMenuElement *> *))provider
{
	objc_setAssociatedObject(self, KEY(titleMenuProvider), provider, COPY);
	[self _changed];
}
OBJECT(customizationIdentifier, setCustomizationIdentifier, NSString *, COPY, )
OBJECT(pinnedTrailingGroup, setPinnedTrailingGroup, UIBarButtonItemGroup *, RETAIN, CHANGED_NAVIGATION)
OBJECT(additionalOverflowItems, setAdditionalOverflowItems, UIMenuElement *, RETAIN, CHANGED_NAVIGATION)
SCALAR(style, setStyle, UINavigationItemStyle, integerValue, UINavigationItemStyleNavigator, CHANGED_NAVIGATION)
SCALAR(preferredSearchBarPlacement, setPreferredSearchBarPlacement, UINavigationItemSearchBarPlacement, integerValue,
       UINavigationItemSearchBarPlacementAutomatic, )
SCALAR(searchBarPlacementAllowsToolbarIntegration, setSearchBarPlacementAllowsToolbarIntegration, BOOL, boolValue, YES, )
SCALAR(searchBarPlacementAllowsExternalIntegration, setSearchBarPlacementAllowsExternalIntegration, BOOL, boolValue, NO, )
OBJECT(compactScrollEdgeAppearance, setCompactScrollEdgeAppearance, UINavigationBarAppearance *, COPY, )

- (id<UINavigationItemRenameDelegate>)renameDelegate
{
	return weakAssociatedObject(self, KEY(renameDelegate));
}
- (void)setRenameDelegate:(id<UINavigationItemRenameDelegate>)delegate
{
	setWeakAssociatedObject(self, KEY(renameDelegate), delegate);
	[self _changed];
}

/* The search bar is always stacked below the bar. */
- (UINavigationItemSearchBarPlacement)searchBarPlacement { return UINavigationItemSearchBarPlacementStacked; }

- (UIBarButtonItem *)searchBarPlacementBarButtonItem
{
	UIBarButtonItem *item = objc_getAssociatedObject(self, KEY(searchBarPlacementBarButtonItem));
	if (item == nil) {
		item = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemSearch target:nil action:NULL];
		objc_setAssociatedObject(self, KEY(searchBarPlacementBarButtonItem), item, RETAIN);
	}
	return item;
}

- (id)overflowPresentationSource { return nil; }

#define GROUPS(getter, setter) \
	- (NSArray *)getter { return objc_getAssociatedObject(self, KEY(getter)) ?: @[]; } \
	- (void)setter:(NSArray *)groups { objc_setAssociatedObject(self, KEY(getter), groups, COPY); [self _changed]; }

GROUPS(leadingItemGroups, setLeadingItemGroups)
GROUPS(centerItemGroups, setCenterItemGroups)
GROUPS(trailingItemGroups, setTrailingItemGroups)

@end

#pragma mark - Bars

@implementation UINavigationBar (UIKitAdditions)
- (UIBarPosition)barPosition
{
	id delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(positionForBar:)])
		return [delegate positionForBar:self];
	return UIBarPositionTop;
}
SCALAR(barStyle, setBarStyle, UIBarStyle, integerValue, UIBarStyleDefault, )
- (UINavigationBarNSToolbarSection)currentNSToolbarSection { return UINavigationBarNSToolbarSectionNone; }
SCALAR(preferredBehavioralStyle, setPreferredBehavioralStyle, UIBehavioralStyle, integerValue, UIBehavioralStyleAutomatic, )
- (UIBehavioralStyle)behavioralStyle
{
	UIBehavioralStyle preferred = [self preferredBehavioralStyle];
	return preferred != UIBehavioralStyleAutomatic ? preferred : UIBehavioralStylePad;
}
OBJECT(shadowImage, setShadowImage, UIImage *, RETAIN, )
OBJECT(largeTitleTextAttributes, setLargeTitleTextAttributes, NSDictionary *, COPY, [self setNeedsLayout])
OBJECT(backIndicatorImage, setBackIndicatorImage, UIImage *, RETAIN, )
OBJECT(backIndicatorTransitionMaskImage, setBackIndicatorTransitionMaskImage, UIImage *, RETAIN, )
OBJECT(compactScrollEdgeAppearance, setCompactScrollEdgeAppearance, UINavigationBarAppearance *, COPY, )

- (void)setBackgroundImage:(UIImage *)image forBarPosition:(UIBarPosition)position barMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backgroundImageForBarPosition:barMetrics:), SLOT(position, metrics), image);
	if (metrics == UIBarMetricsDefault)
		[[self layer] setContents:(id)[image CGImage]];
}
- (UIImage *)backgroundImageForBarPosition:(UIBarPosition)position barMetrics:(UIBarMetrics)metrics
{
	return storedValue(self, KEY(backgroundImageForBarPosition:barMetrics:), SLOT(position, metrics));
}
- (void)setBackgroundImage:(UIImage *)image forBarMetrics:(UIBarMetrics)metrics
{
	[self setBackgroundImage:image forBarPosition:UIBarPositionAny barMetrics:metrics];
}
- (UIImage *)backgroundImageForBarMetrics:(UIBarMetrics)metrics
{
	return [self backgroundImageForBarPosition:UIBarPositionAny barMetrics:metrics];
}
- (void)setTitleVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(titleVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics), @(adjustment));
	[self setNeedsLayout];
}
- (CGFloat)titleVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)metrics
{
	return [storedValue(self, KEY(titleVerticalPositionAdjustmentForBarMetrics:), SLOT(0, metrics)) doubleValue];
}
@end

@implementation UIToolbar (UIKitAdditions)
- (id<UIToolbarDelegate>)delegate { return weakAssociatedObject(self, KEY(delegate)); }
- (void)setDelegate:(id<UIToolbarDelegate>)delegate
{
	setWeakAssociatedObject(self, KEY(delegate), delegate);
}
- (UIBarPosition)barPosition
{
	id delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(positionForBar:)])
		return [delegate positionForBar:self];
	return UIBarPositionBottom;
}
SCALAR(barStyle, setBarStyle, UIBarStyle, integerValue, UIBarStyleDefault, )
OBJECT(compactAppearance, setCompactAppearance, UIToolbarAppearance *, COPY, )
OBJECT(compactScrollEdgeAppearance, setCompactScrollEdgeAppearance, UIToolbarAppearance *, COPY, )
- (void)setBackgroundImage:(UIImage *)image forToolbarPosition:(UIToolbarPosition)position barMetrics:(UIBarMetrics)metrics
{
	storeValue(self, KEY(backgroundImageForToolbarPosition:barMetrics:), SLOT(position, metrics), image);
	if (metrics == UIBarMetricsDefault)
		[[self layer] setContents:(id)[image CGImage]];
}
- (UIImage *)backgroundImageForToolbarPosition:(UIToolbarPosition)position barMetrics:(UIBarMetrics)metrics
{
	return storedValue(self, KEY(backgroundImageForToolbarPosition:barMetrics:), SLOT(position, metrics));
}
- (void)setShadowImage:(UIImage *)image forToolbarPosition:(UIToolbarPosition)position
{
	storeValue(self, KEY(shadowImageForToolbarPosition:), SLOT(position, 0), image);
}
- (UIImage *)shadowImageForToolbarPosition:(UIToolbarPosition)position
{
	return storedValue(self, KEY(shadowImageForToolbarPosition:), SLOT(position, 0));
}
@end

@implementation UITabBar (UIKitAdditions)
/* There is no customization sheet. */
- (void)beginCustomizingItems:(NSArray *)items {}
- (BOOL)endCustomizingAnimated:(BOOL)animated { return NO; }
- (BOOL)isCustomizing { return NO; }
OBJECT(selectedImageTintColor, setSelectedImageTintColor, UIColor *, RETAIN, )
OBJECT(selectionIndicatorImage, setSelectionIndicatorImage, UIImage *, RETAIN, )
OBJECT(shadowImage, setShadowImage, UIImage *, RETAIN, )
SCALAR(itemPositioning, setItemPositioning, UITabBarItemPositioning, integerValue, UITabBarItemPositioningAutomatic, [self setNeedsLayout])
SCALAR(itemWidth, setItemWidth, CGFloat, doubleValue, 0, [self setNeedsLayout])
SCALAR(itemSpacing, setItemSpacing, CGFloat, doubleValue, 0, [self setNeedsLayout])
SCALAR(barStyle, setBarStyle, UIBarStyle, integerValue, UIBarStyleDefault, )
- (UIImage *)backgroundImage { return objc_getAssociatedObject(self, KEY(backgroundImage)); }
- (void)setBackgroundImage:(UIImage *)image
{
	objc_setAssociatedObject(self, KEY(backgroundImage), image, RETAIN);
	[[self layer] setContents:(id)[image CGImage]];
}
@end
