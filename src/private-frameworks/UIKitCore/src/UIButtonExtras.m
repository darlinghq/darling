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
/* The content of a button: the classic per-state properties, the
 * configuration, and their layout. */
#import "UIButtonPrivate.h"
#import "UIImageExtrasPrivate.h"
#import "UIInputPrivate.h"
#import <UIKit/UIButtonConfiguration.h>
#import <UIKit/UIViewExtras.h>
#import <UIKit/UIActivityIndicatorView.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>

@interface DarlingUIButtonState : NSObject {
	@public
	UIButtonConfiguration *configuration;
	UIButtonConfigurationUpdateHandler updateHandler;
	BOOL noAutomaticUpdate, needsUpdate, updating;
	NSMutableDictionary<NSNumber *, id> *attributedTitles, *shadowColors, *backgrounds, *symbolConfigurations;
	UIImageView *backgroundView;
	UILabel *subtitleLabel;
	UIActivityIndicatorView *spinner;
	UIButtonRole role;
	BOOL pointerInteraction, changesSelection;
	UIButtonPointerStyleProvider pointerStyleProvider;
	UIMenu *menu;
	UIContextMenuConfigurationElementOrder elementOrder;
	UIFont *font;
	NSLineBreakMode lineBreakMode;
	CGSize shadowOffset;
	UIEdgeInsets contentInsets, titleInsets, imageInsets;
	BOOL reversesShadow, keepsImageWhenHighlighted, keepsImageWhenDisabled, showsTouch;
}
@end

@implementation DarlingUIButtonState
@end

static const char stateKey;

static DarlingUIButtonState *stateOf(UIButton *button)
{
	DarlingUIButtonState *state = objc_getAssociatedObject(button, &stateKey);
	if (state == nil) {
		state = [[DarlingUIButtonState alloc] init];
		state->lineBreakMode = NSLineBreakByTruncatingMiddle;
		objc_setAssociatedObject(button, &stateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return state;
}

/* The value for the button's state, else the normal state's. */
static id current(NSDictionary<NSNumber *, id> *values, UIButton *button)
{
	return values[@([button state])] ?: values[@(UIControlStateNormal)];
}

/* Answers whether the value for the state is another one now. */
static BOOL setForState(NSMutableDictionary * __strong *values, id value, UIControlState state)
{
	id old = (*values)[@(state)];
	if (old == value || [old isEqual:value])
		return NO;
	if (*values == nil)
		*values = [NSMutableDictionary dictionary];
	if (value != nil)
		(*values)[@(state)] = value;
	else
		[*values removeObjectForKey:@(state)];
	return YES;
}

/* The configuration to draw, with the state's colors. */
static UIButtonConfiguration *rendered(UIButton *button)
{
	DarlingUIButtonState *state = stateOf(button);
	if (state->configuration == nil)
		return nil;
	return state->noAutomaticUpdate ? state->configuration : [state->configuration updatedConfigurationForButton:button];
}

static CGFloat fontSizeForSize(UIButtonConfigurationSize size)
{
	switch (size) {
		case UIButtonConfigurationSizeSmall: return 15;
		case UIButtonConfigurationSizeMini: return 13;
		default: return 17;
	}
}

/* Applies the text, its attributes and any transformer to a label. */
static void applyText(UILabel *label, NSString *text, NSAttributedString *attributed,
                      UIConfigurationTextAttributesTransformer transformer, UIFont *font, UIColor *color)
{
	NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObjectsAndKeys:
	                                   font, NSFontAttributeName, color, NSForegroundColorAttributeName, nil];
	if ([attributed length] > 0) {
		[attributes addEntriesFromDictionary:[attributed attributesAtIndex:0 effectiveRange:NULL]];
		text = [attributed string];
	}
	NSDictionary *final = transformer != nil ? transformer(attributes) : attributes;
	[label setFont:final[NSFontAttributeName] ?: font];
	[label setTextColor:final[NSForegroundColorAttributeName] ?: color];
	[label setText:text];
}

static void updateBackground(UIButton *button, UIButtonConfiguration *configuration)
{
	UIBackgroundConfiguration *background = [configuration background];
	[button setBackgroundColor:[background backgroundColor]];
	CGFloat height = [button bounds].size.height;
	CGFloat radius = [background cornerRadius];
	switch ([configuration cornerStyle]) {
		case UIButtonConfigurationCornerStyleCapsule: radius = height / 2; break;
		case UIButtonConfigurationCornerStyleSmall: radius = 4; break;
		case UIButtonConfigurationCornerStyleMedium: radius = 8; break;
		case UIButtonConfigurationCornerStyleLarge: radius = 12; break;
		default: break;
	}
	[[button layer] setCornerRadius:radius];
	[[button layer] setBorderWidth:[background strokeWidth]];
	[[button layer] setBorderColor:[[background strokeColor] CGColor]];
	UIView *custom = [background customView];
	if (custom != nil && [custom superview] != button)
		[button insertSubview:custom atIndex:0];
}

/* A configuration's titles take as many lines as they need when their line break mode wraps,
 * and one otherwise (observed on macOS 26.7.3). */
static NSInteger linesFor(NSLineBreakMode mode)
{
	return mode == NSLineBreakByWordWrapping || mode == NSLineBreakByCharWrapping ? 0 : 1;
}

static void updateConfigured(UIButton *button, UIButtonConfiguration *configuration)
{
	DarlingUIButtonState *state = stateOf(button);
	UIColor *foreground = [configuration baseForegroundColor] ?: [button tintColor];
	BOOL large = [configuration buttonSize] == UIButtonConfigurationSizeLarge;
	CGFloat points = fontSizeForSize([configuration buttonSize]);
	UIFont *titleFont = large ? [UIFont boldSystemFontOfSize:points] : [UIFont systemFontOfSize:points];

	NSString *title = [configuration title];
	NSAttributedString *attributed = [configuration attributedTitle];
	/* A title set on the button shows when the configuration has none. */
	if (title == nil && attributed == nil)
		title = [button currentTitle];
	if (title != nil || attributed != nil || [button _existingTitleLabel] != nil) {
		UILabel *label = [button titleLabel];
		applyText(label, title, attributed, [configuration titleTextAttributesTransformer], titleFont, foreground);
		[label setLineBreakMode:[configuration titleLineBreakMode]];
		[label setNumberOfLines:linesFor([configuration titleLineBreakMode])];
	}
	NSString *subtitle = [configuration subtitle];
	if (subtitle != nil || [configuration attributedSubtitle] != nil || state->subtitleLabel != nil) {
		UILabel *label = [button subtitleLabel];
		applyText(label, subtitle, [configuration attributedSubtitle], [configuration subtitleTextAttributesTransformer],
		          [UIFont systemFontOfSize:MAX(11, points - 4)], [foreground colorWithAlphaComponent:0.75]);
		[label setLineBreakMode:[configuration subtitleLineBreakMode]];
		[label setNumberOfLines:linesFor([configuration subtitleLineBreakMode])];
	}

	UIImage *image = [configuration showsActivityIndicator] ? nil : [configuration image];
	UIImageSymbolConfiguration *symbols = [configuration preferredSymbolConfigurationForImage];
	if (image != nil && symbols != nil && [image isSymbolImage])
		image = [image imageWithConfiguration:symbols];
	if (image != nil) {
		UIColor *tint = foreground;
		if ([configuration imageColorTransformer] != nil)
			tint = [configuration imageColorTransformer](tint);
		if ([image isSymbolImage] || [image renderingMode] == UIImageRenderingModeAlwaysTemplate)
			image = [image imageWithTintColor:tint renderingMode:UIImageRenderingModeAlwaysOriginal];
	}
	if (image != nil || [button _existingImageView] != nil)
		[[button imageView] setImage:image];

	if ([configuration showsActivityIndicator]) {
		if (state->spinner == nil) {
			state->spinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
			[button addSubview:state->spinner];
		}
		UIColor *color = foreground;
		if ([configuration activityIndicatorColorTransformer] != nil)
			color = [configuration activityIndicatorColorTransformer](color);
		[state->spinner setColor:color];
		[state->spinner setHidden:NO];
		[state->spinner startAnimating];
	} else {
		[state->spinner stopAnimating];
		[state->spinner setHidden:YES];
	}
	updateBackground(button, configuration);
}

static void updateClassic(UIButton *button)
{
	DarlingUIButtonState *state = stateOf(button);
	NSString *title = [button currentTitle];
	NSAttributedString *attributed = current(state->attributedTitles, button);
	if (title != nil || attributed != nil || [button _existingTitleLabel] != nil) {
		UILabel *label = [button titleLabel];
		applyText(label, title, attributed, nil, state->font ?: [label font], [button currentTitleColor]);
	}
	UIImage *image = [button currentImage];
	UIImageSymbolConfiguration *symbols = current(state->symbolConfigurations, button);
	if (image != nil && symbols != nil && [image isSymbolImage])
		image = [image imageWithConfiguration:symbols];
	if (image != nil && ![button isEnabled] && !state->keepsImageWhenDisabled)
		[[button imageView] setAlpha:0.5];
	else if (image != nil && [button isHighlighted] && !state->keepsImageWhenHighlighted)
		[[button imageView] setAlpha:0.6];
	else
		[[button _existingImageView] setAlpha:1];
	if (image != nil || [button _existingImageView] != nil)
		[[button imageView] setImage:image];
	UIImage *background = current(state->backgrounds, button);
	if (background != nil || state->backgroundView != nil) {
		if (state->backgroundView == nil) {
			state->backgroundView = [[UIImageView alloc] initWithFrame:[button bounds]];
			[button insertSubview:state->backgroundView atIndex:0];
		}
		[state->backgroundView setImage:background];
	}
}

void _UIKitButtonUpdate(UIButton *button)
{
	UIButtonConfiguration *configuration = rendered(button);
	if (configuration != nil)
		updateConfigured(button, configuration);
	else
		updateClassic(button);
	[button invalidateIntrinsicContentSize];
	[button setNeedsLayout];
}

static CGSize imageSizeOf(UIButton *button)
{
	UIImage *image = [[button _existingImageView] image];
	return image != nil ? [image size] : CGSizeZero;
}

/* The size of a label's text, wrapped into width if it wraps and width is given. */
static CGSize labelSize(UILabel *label, CGFloat width)
{
	if ([[label text] length] == 0)
		return CGSizeZero;
	CGSize size = [label intrinsicContentSize];
	if ([label numberOfLines] != 1 && width > 0 && size.width > width) {
		size = [label textRectForBounds:CGRectMake(0, 0, width, CGFLOAT_MAX) limitedToNumberOfLines:[label numberOfLines]].size;
		size = CGSizeMake(ceil(size.width), ceil(size.height));
	}
	return size;
}

/* The title and subtitle stacked, and the image (or spinner) placed at one of
 * their edges. */
typedef struct {
	CGSize text, image, total;
} DarlingButtonMetrics;

/* width is the button's, or zero for no limit. */
static DarlingButtonMetrics measure(UIButton *button, UIButtonConfiguration *configuration, CGFloat width)
{
	DarlingUIButtonState *state = stateOf(button);
	DarlingButtonMetrics metrics;
	metrics.image = [configuration showsActivityIndicator] ? CGSizeMake(20, 20) : imageSizeOf(button);
	NSDirectionalRectEdge placement = [configuration imagePlacement];
	BOOL stacked = placement == NSDirectionalRectEdgeTop || placement == NSDirectionalRectEdgeBottom;
	CGFloat room = 0;
	if (width > 0) {
		NSDirectionalEdgeInsets insets = [configuration contentInsets];
		room = width - insets.leading - insets.trailing;
		if (!stacked && metrics.image.width > 0)
			room -= metrics.image.width + [configuration imagePadding];
		room = MAX(room, 1);
	}
	CGSize title = labelSize([button _existingTitleLabel], room);
	CGSize subtitle = labelSize(state->subtitleLabel, room);
	CGFloat gap = title.height > 0 && subtitle.height > 0 ? [configuration titlePadding] : 0;
	metrics.text = CGSizeMake(MAX(title.width, subtitle.width), title.height + gap + subtitle.height);
	CGFloat padding = metrics.text.width > 0 && metrics.image.width > 0 ? [configuration imagePadding] : 0;
	if (stacked)
		metrics.total = CGSizeMake(MAX(metrics.text.width, metrics.image.width),
		                           metrics.text.height + padding + metrics.image.height);
	else
		metrics.total = CGSizeMake(metrics.text.width + padding + metrics.image.width,
		                           MAX(metrics.text.height, metrics.image.height));
	return metrics;
}

CGSize _UIKitButtonSize(UIButton *button, CGFloat width)
{
	UIButtonConfiguration *configuration = rendered(button);
	DarlingUIButtonState *state = stateOf(button);
	if (configuration != nil) {
		DarlingButtonMetrics metrics = measure(button, configuration, width);
		NSDirectionalEdgeInsets insets = [configuration contentInsets];
		return CGSizeMake(ceil(metrics.total.width + insets.leading + insets.trailing),
		                  ceil(metrics.total.height + insets.top + insets.bottom));
	}
	CGSize image = imageSizeOf(button), title = labelSize([button _existingTitleLabel], 0);
	UIEdgeInsets insets = state->contentInsets;
	return CGSizeMake(image.width + title.width + insets.left + insets.right,
	                  MAX(image.height, title.height) + insets.top + insets.bottom);
}

BOOL _UIKitButtonWraps(UIButton *button)
{
	UIButtonConfiguration *configuration = rendered(button);
	return configuration != nil && (linesFor([configuration titleLineBreakMode]) == 0
	        || linesFor([configuration subtitleLineBreakMode]) == 0);
}

static void layoutConfigured(UIButton *button, UIButtonConfiguration *configuration)
{
	DarlingUIButtonState *state = stateOf(button);
	updateBackground(button, configuration);
	NSDirectionalEdgeInsets insets = [configuration contentInsets];
	BOOL mirrored = [button effectiveUserInterfaceLayoutDirection] == UIUserInterfaceLayoutDirectionRightToLeft;
	CGRect bounds = [button bounds];
	CGRect content = UIEdgeInsetsInsetRect(bounds, UIEdgeInsetsMake(insets.top, mirrored ? insets.trailing : insets.leading,
	                                                                insets.bottom, mirrored ? insets.leading : insets.trailing));
	DarlingButtonMetrics metrics = measure(button, configuration, bounds.size.width);
	CGFloat x = floor(CGRectGetMidX(content) - metrics.total.width / 2);
	CGFloat y = floor(CGRectGetMidY(content) - metrics.total.height / 2);
	CGFloat padding = metrics.text.width > 0 && metrics.image.width > 0 ? [configuration imagePadding] : 0;
	NSDirectionalRectEdge placement = [configuration imagePlacement];
	if (mirrored && placement == NSDirectionalRectEdgeLeading)
		placement = NSDirectionalRectEdgeTrailing;
	else if (mirrored && placement == NSDirectionalRectEdgeTrailing)
		placement = NSDirectionalRectEdgeLeading;
	CGRect image = CGRectMake(x, floor(CGRectGetMidY(content) - metrics.image.height / 2), metrics.image.width, metrics.image.height);
	CGRect text = CGRectMake(x, floor(CGRectGetMidY(content) - metrics.text.height / 2), metrics.text.width, metrics.text.height);
	if (placement == NSDirectionalRectEdgeTop || placement == NSDirectionalRectEdgeBottom) {
		image.origin.x = floor(CGRectGetMidX(content) - metrics.image.width / 2);
		text.origin.x = floor(CGRectGetMidX(content) - metrics.text.width / 2);
		if (placement == NSDirectionalRectEdgeTop) {
			image.origin.y = y;
			text.origin.y = y + metrics.image.height + padding;
		} else {
			text.origin.y = y;
			image.origin.y = y + metrics.text.height + padding;
		}
	} else if (placement == NSDirectionalRectEdgeTrailing) {
		image.origin.x = x + metrics.text.width + padding;
	} else {
		text.origin.x = x + metrics.image.width + padding;
	}
	[[button _existingImageView] setFrame:image];
	[state->spinner setFrame:image];
	UILabel *title = [button _existingTitleLabel];
	CGSize titleSize = labelSize(title, metrics.text.width);
	UIButtonConfigurationTitleAlignment alignment = [configuration titleAlignment];
	NSTextAlignment textAlignment = alignment == UIButtonConfigurationTitleAlignmentLeading ? NSTextAlignmentLeft
		: alignment == UIButtonConfigurationTitleAlignmentTrailing ? NSTextAlignmentRight : NSTextAlignmentCenter;
	[title setTextAlignment:textAlignment];
	[title setFrame:CGRectMake(text.origin.x, text.origin.y, text.size.width, titleSize.height)];
	[state->subtitleLabel setTextAlignment:textAlignment];
	CGSize subtitleSize = labelSize(state->subtitleLabel, metrics.text.width);
	[state->subtitleLabel setFrame:CGRectMake(text.origin.x, CGRectGetMaxY(text) - subtitleSize.height,
	                                          text.size.width, subtitleSize.height)];
	UIBackgroundConfiguration *background = [configuration background];
	NSDirectionalEdgeInsets around = [background backgroundInsets];
	UIEdgeInsets edges = UIEdgeInsetsMake(around.top, mirrored ? around.trailing : around.leading, around.bottom,
	                                      mirrored ? around.leading : around.trailing);
	[[background customView] setFrame:UIEdgeInsetsInsetRect(bounds, edges)];
}

void _UIKitButtonLayout(UIButton *button)
{
	DarlingUIButtonState *state = stateOf(button);
	if (state->needsUpdate)
		[button updateConfiguration];
	UIButtonConfiguration *configuration = rendered(button);
	if (configuration != nil) {
		layoutConfigured(button, configuration);
		return;
	}
	CGRect bounds = [button bounds];
	CGRect content = [button contentRectForBounds:bounds];
	[[button _existingImageView] setFrame:[button imageRectForContentRect:content]];
	[[button _existingTitleLabel] setFrame:[button titleRectForContentRect:content]];
	[state->backgroundView setFrame:[button backgroundRectForBounds:bounds]];
}

void _UIKitButtonPrimaryAction(UIButton *button)
{
	DarlingUIButtonState *state = stateOf(button);
	if (state->changesSelection && state->menu == nil)
		[button setSelected:![button isSelected]];
	if (state->menu != nil && [button showsMenuAsPrimaryAction]) {
		UIWindow *window = [button window];
		CGRect bounds = [button bounds];
		CGPoint point = [button convertPoint:CGPointMake(CGRectGetMinX(bounds), CGRectGetMaxY(bounds)) toView:nil];
		[[[window windowScene] _hostWindow] popUpMenuItems:_UIKitMenuItems([state->menu children], button) atLocation:point];
	}
}

/* Where the classic title and image go: side by side, aligned as the control
 * asks, each moved by its edge insets. */
static void classicRects(UIButton *button, CGRect content, CGRect *imageRect, CGRect *titleRect)
{
	CGSize image = imageSizeOf(button), title = labelSize([button _existingTitleLabel], 0);
	title.width = MIN(title.width, MAX(0, content.size.width - image.width));
	CGFloat width = image.width + title.width;
	UIControlContentHorizontalAlignment horizontal = [button effectiveContentHorizontalAlignment];
	UIControlContentVerticalAlignment vertical = [button contentVerticalAlignment];
	CGFloat x = content.origin.x + floor((content.size.width - width) / 2);
	if (horizontal == UIControlContentHorizontalAlignmentLeft)
		x = content.origin.x;
	else if (horizontal == UIControlContentHorizontalAlignmentRight)
		x = CGRectGetMaxX(content) - width;
	else if (horizontal == UIControlContentHorizontalAlignmentFill) {
		x = content.origin.x;
		title.width = MAX(0, content.size.width - image.width);
	}
	CGRect (^place)(CGFloat, CGSize) = ^CGRect(CGFloat left, CGSize size) {
		CGFloat y = content.origin.y + floor((content.size.height - size.height) / 2);
		if (vertical == UIControlContentVerticalAlignmentTop)
			y = content.origin.y;
		else if (vertical == UIControlContentVerticalAlignmentBottom)
			y = CGRectGetMaxY(content) - size.height;
		else if (vertical == UIControlContentVerticalAlignmentFill)
			return CGRectMake(left, content.origin.y, size.width, content.size.height);
		return CGRectMake(left, y, size.width, size.height);
	};
	DarlingUIButtonState *state = stateOf(button);
	*imageRect = UIEdgeInsetsInsetRect(place(x, image), state->imageInsets);
	*titleRect = UIEdgeInsetsInsetRect(place(x + image.width, title), state->titleInsets);
}

@implementation UIButton (UIKitCoreExtras)

+ (instancetype)systemButtonWithImage:(UIImage *)image target:(id)target action:(SEL)action
{
	UIButton *button = [self buttonWithType:UIButtonTypeSystem];
	[button setImage:image forState:UIControlStateNormal];
	if (action != NULL)
		[button addTarget:target action:action forControlEvents:UIControlEventPrimaryActionTriggered];
	return button;
}

+ (instancetype)buttonWithType:(UIButtonType)type primaryAction:(UIAction *)action
{
	UIButton *button = [self buttonWithType:type];
	if (action != nil) {
		[button setTitle:[action title] forState:UIControlStateNormal];
		[button setImage:[action image] forState:UIControlStateNormal];
		[button addAction:action forControlEvents:UIControlEventPrimaryActionTriggered];
	}
	return button;
}

+ (instancetype)systemButtonWithPrimaryAction:(UIAction *)action
{
	return [self buttonWithType:UIButtonTypeSystem primaryAction:action];
}

/* The action's title and image fill the ones the configuration lacks. */
+ (instancetype)buttonWithConfiguration:(UIButtonConfiguration *)configuration primaryAction:(UIAction *)action
{
	UIButton *button = [self buttonWithType:UIButtonTypeSystem];
	UIButtonConfiguration *copy = [configuration copy];
	if (action != nil) {
		if ([copy title] == nil && [copy attributedTitle] == nil && [[action title] length] > 0)
			[copy setTitle:[action title]];
		if ([copy image] == nil)
			[copy setImage:[action image]];
		[button addAction:action forControlEvents:UIControlEventPrimaryActionTriggered];
	}
	[button setConfiguration:copy];
	return button;
}

- (UIButtonConfiguration *)configuration { return [stateOf(self)->configuration copy]; }

- (void)setConfiguration:(UIButtonConfiguration *)configuration
{
	stateOf(self)->configuration = [configuration copy];
	_UIKitButtonUpdate(self);
}

- (UIButtonConfigurationUpdateHandler)configurationUpdateHandler { return stateOf(self)->updateHandler; }
- (void)setConfigurationUpdateHandler:(UIButtonConfigurationUpdateHandler)handler
{
	stateOf(self)->updateHandler = [handler copy];
	[self setNeedsUpdateConfiguration];
}

- (BOOL)automaticallyUpdatesConfiguration { return !stateOf(self)->noAutomaticUpdate; }
- (void)setAutomaticallyUpdatesConfiguration:(BOOL)automatic
{
	stateOf(self)->noAutomaticUpdate = !automatic;
	_UIKitButtonUpdate(self);
}

- (void)setNeedsUpdateConfiguration
{
	DarlingUIButtonState *state = stateOf(self);
	if (state->updating)
		return;
	state->needsUpdate = YES;
	[self setNeedsLayout];
}

- (void)updateConfiguration
{
	DarlingUIButtonState *state = stateOf(self);
	if (state->updating)
		return;
	state->needsUpdate = NO;
	state->updating = YES;
	if (state->updateHandler != nil)
		state->updateHandler(self);
	_UIKitButtonUpdate(self);
	state->updating = NO;
}

- (void)setTitleShadowColor:(UIColor *)color forState:(UIControlState)s { setForState(&stateOf(self)->shadowColors, color, s); }
- (UIColor *)titleShadowColorForState:(UIControlState)s { return stateOf(self)->shadowColors[@(s)] ?: stateOf(self)->shadowColors[@0]; }
- (UIColor *)currentTitleShadowColor { return current(stateOf(self)->shadowColors, self); }

- (void)setBackgroundImage:(UIImage *)image forState:(UIControlState)s
{
	if (setForState(&stateOf(self)->backgrounds, image, s))
		_UIKitButtonUpdate(self);
}
- (UIImage *)backgroundImageForState:(UIControlState)s { return stateOf(self)->backgrounds[@(s)] ?: stateOf(self)->backgrounds[@0]; }
- (UIImage *)currentBackgroundImage { return current(stateOf(self)->backgrounds, self); }

- (void)setPreferredSymbolConfiguration:(UIImageSymbolConfiguration *)configuration forImageInState:(UIControlState)s
{
	if (setForState(&stateOf(self)->symbolConfigurations, configuration, s))
		_UIKitButtonUpdate(self);
}
- (UIImageSymbolConfiguration *)preferredSymbolConfigurationForImageInState:(UIControlState)s
{
	return stateOf(self)->symbolConfigurations[@(s)] ?: stateOf(self)->symbolConfigurations[@0];
}
- (UIImageSymbolConfiguration *)currentPreferredSymbolConfiguration { return current(stateOf(self)->symbolConfigurations, self); }

- (void)setAttributedTitle:(NSAttributedString *)title forState:(UIControlState)s
{
	if (setForState(&stateOf(self)->attributedTitles, [title copy], s))
		_UIKitButtonUpdate(self);
}
- (NSAttributedString *)attributedTitleForState:(UIControlState)s
{
	return stateOf(self)->attributedTitles[@(s)] ?: stateOf(self)->attributedTitles[@0];
}
- (NSAttributedString *)currentAttributedTitle { return current(stateOf(self)->attributedTitles, self); }

- (UILabel *)subtitleLabel
{
	DarlingUIButtonState *state = stateOf(self);
	if (state->subtitleLabel == nil && state->configuration != nil) {
		state->subtitleLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[self addSubview:state->subtitleLabel];
	}
	return state->subtitleLabel;
}

/* No pointer hovering or press-and-hold tracking is done. */
- (BOOL)isHovered { return NO; }
- (BOOL)isHeld { return [self isTracking]; }

- (UIButtonRole)role { return stateOf(self)->role; }
- (void)setRole:(UIButtonRole)role { stateOf(self)->role = role; }
- (BOOL)isPointerInteractionEnabled { return stateOf(self)->pointerInteraction; }
- (void)setPointerInteractionEnabled:(BOOL)enabled { stateOf(self)->pointerInteraction = enabled; }
- (UIButtonPointerStyleProvider)pointerStyleProvider { return stateOf(self)->pointerStyleProvider; }
- (void)setPointerStyleProvider:(UIButtonPointerStyleProvider)provider { stateOf(self)->pointerStyleProvider = [provider copy]; }
- (UIMenu *)menu { return stateOf(self)->menu; }
- (void)setMenu:(UIMenu *)menu
{
	stateOf(self)->menu = [menu copy];
	[self setContextMenuInteractionEnabled:menu != nil];
}
/* The button's menu is its context menu. */
- (UIContextMenuConfiguration *)contextMenuInteraction:(UIContextMenuInteraction *)interaction
                        configurationForMenuAtLocation:(CGPoint)location
{
	UIMenu *menu = [self menu];
	if (menu == nil)
		return nil;
	return [UIContextMenuConfiguration configurationWithIdentifier:nil previewProvider:nil
	                                                 actionProvider:^UIMenu *(NSArray<UIMenuElement *> *suggested) { return menu; }];
}
- (UIContextMenuConfigurationElementOrder)preferredMenuElementOrder { return stateOf(self)->elementOrder; }
- (void)setPreferredMenuElementOrder:(UIContextMenuConfigurationElementOrder)order { stateOf(self)->elementOrder = order; }
- (BOOL)changesSelectionAsPrimaryAction { return stateOf(self)->changesSelection; }
- (void)setChangesSelectionAsPrimaryAction:(BOOL)changes { stateOf(self)->changesSelection = changes; }

- (CGRect)backgroundRectForBounds:(CGRect)bounds { return bounds; }
- (CGRect)contentRectForBounds:(CGRect)bounds { return UIEdgeInsetsInsetRect(bounds, stateOf(self)->contentInsets); }
- (CGRect)titleRectForContentRect:(CGRect)content
{
	CGRect image, title;
	classicRects(self, content, &image, &title);
	return title;
}
- (CGRect)imageRectForContentRect:(CGRect)content
{
	CGRect image, title;
	classicRects(self, content, &image, &title);
	return image;
}

- (UIFont *)font { return stateOf(self)->font ?: [UIFont systemFontOfSize:18]; }
- (void)setFont:(UIFont *)font { stateOf(self)->font = font; _UIKitButtonUpdate(self); }
- (NSLineBreakMode)lineBreakMode { return stateOf(self)->lineBreakMode; }
- (void)setLineBreakMode:(NSLineBreakMode)mode
{
	stateOf(self)->lineBreakMode = mode;
	[[self titleLabel] setLineBreakMode:mode];
}
- (CGSize)titleShadowOffset { return stateOf(self)->shadowOffset; }
- (void)setTitleShadowOffset:(CGSize)offset { stateOf(self)->shadowOffset = offset; }
- (UIEdgeInsets)contentEdgeInsets { return stateOf(self)->contentInsets; }
- (void)setContentEdgeInsets:(UIEdgeInsets)insets
{
	if (UIEdgeInsetsEqualToEdgeInsets(stateOf(self)->contentInsets, insets))
		return;
	stateOf(self)->contentInsets = insets;
	_UIKitButtonUpdate(self);
}
- (UIEdgeInsets)titleEdgeInsets { return stateOf(self)->titleInsets; }
- (void)setTitleEdgeInsets:(UIEdgeInsets)insets
{
	if (UIEdgeInsetsEqualToEdgeInsets(stateOf(self)->titleInsets, insets))
		return;
	stateOf(self)->titleInsets = insets;
	[self setNeedsLayout];
}
- (UIEdgeInsets)imageEdgeInsets { return stateOf(self)->imageInsets; }
- (void)setImageEdgeInsets:(UIEdgeInsets)insets
{
	if (UIEdgeInsetsEqualToEdgeInsets(stateOf(self)->imageInsets, insets))
		return;
	stateOf(self)->imageInsets = insets;
	[self setNeedsLayout];
}
- (BOOL)reversesTitleShadowWhenHighlighted { return stateOf(self)->reversesShadow; }
- (void)setReversesTitleShadowWhenHighlighted:(BOOL)value { stateOf(self)->reversesShadow = value; }
- (BOOL)adjustsImageWhenHighlighted { return !stateOf(self)->keepsImageWhenHighlighted; }
- (void)setAdjustsImageWhenHighlighted:(BOOL)value { stateOf(self)->keepsImageWhenHighlighted = !value; }
- (BOOL)adjustsImageWhenDisabled { return !stateOf(self)->keepsImageWhenDisabled; }
- (void)setAdjustsImageWhenDisabled:(BOOL)value { stateOf(self)->keepsImageWhenDisabled = !value; }
- (BOOL)showsTouchWhenHighlighted { return stateOf(self)->showsTouch; }
- (void)setShowsTouchWhenHighlighted:(BOOL)value { stateOf(self)->showsTouch = value; }

@end
