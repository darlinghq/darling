#import "UIKitPrivate.h"
#import "UIButtonPrivate.h"
#import "UIKitLayoutPrivate.h"
#import <Foundation/NSValue.h>
#import "UIKitNibCoding.h"

@implementation UIButton {
	NSMutableDictionary<NSNumber *, UIImage *> *_uiImages;
	UILabel *_titleLabel;
	CGFloat _layoutWidth; /* the width layout found, between its two passes */
	UIImageView *_imageView;
}

static BOOL allowsUnsupportedMacIdiomBehavior;
+ (void)_setAllowsUnsupportedMacIdiomBehavior:(BOOL)allows { allowsUnsupportedMacIdiomBehavior = allows; }
+ (BOOL)_allowsUnsupportedMacIdiomBehavior { return allowsUnsupportedMacIdiomBehavior; }

- (instancetype)initWithFrame:(CGRect)frame
{
	self = [super initWithFrame:frame];
	if (self != nil) {
		_uiTitles = [[NSMutableDictionary alloc] init];
		_uiTitleColors = [[NSMutableDictionary alloc] init];
		_uiImages = [[NSMutableDictionary alloc] init];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super initWithCoder:coder];
	if (self != nil) {
		_uiTitles = [[NSMutableDictionary alloc] init];
		_uiTitleColors = [[NSMutableDictionary alloc] init];
		_uiImages = [[NSMutableDictionary alloc] init];
		/* The type a button was made with in Interface Builder, which decides
		 * its title color as for +buttonWithType:. */
		_uiButtonType = [coder decodeIntegerForKey:@"UIButtonType"];
	}
	if (self != nil)
		UINibDecodeButton(self, coder);
	return self;
}

// Rung 3 (init(type:) page): the custom button frame is (0, 0, 0, 0). Rung 6: the other
// types are created with the same empty frame, and any buttonType value is stored as given.
+ (instancetype)buttonWithType:(UIButtonType)buttonType
{
	UIButton *button = [[self alloc] initWithFrame:CGRectZero];
	button->_uiButtonType = buttonType;
	return button;
}

- (UIButtonType)buttonType { return _uiButtonType; }

// Rung 3 (settitle, title(for:), settitlecolor pages): a value is kept per state, and a
// state without its own value uses the one for UIControlStateNormal.  Rung 6: states are
// matched by exact value (a combination such as Highlighted|Selected is its own state), nil
// removes a value, and when Normal is unset the result is nil because the pages only say
// "a system value".
/* QUIRK: a setter given the value the button has already asks for no layout: title, attributed title, colors, images,
 * insets and the states. Not documented. Evidence: black-box observation in a Mac Catalyst process on macOS 26.7.3
 * (tier 2). Test: tests/src/uikit_button_same_values.m */
- (void)setTitle:(NSString *)title forState:(UIControlState)state
{
	NSNumber *key = @(state);
	if (_uiTitles[key] == title || [_uiTitles[key] isEqualToString:title])
		return;
	if (title != nil)
		_uiTitles[key] = [title copy];
	else
		[_uiTitles removeObjectForKey:key];
	[self _updateContent];
}

- (NSString *)titleForState:(UIControlState)state
{
	return _uiTitles[@(state)] ?: _uiTitles[@(UIControlStateNormal)];
}

- (void)setTitleColor:(UIColor *)color forState:(UIControlState)state
{
	NSNumber *key = @(state);
	if (_uiTitleColors[key] == color || [_uiTitleColors[key] isEqual:color])
		return;
	if (color != nil)
		_uiTitleColors[key] = color;
	else
		[_uiTitleColors removeObjectForKey:key];
	[self _updateContent];
}

/* A custom button whose Normal color was never set (or was cleared) shows white title text; the
 * other types take the tint color, which is not modelled, so they answer nil.  Observed on
 * macOS 26.7.3 under Mac Catalyst. */
- (UIColor *)titleColorForState:(UIControlState)state
{
	UIColor *color = _uiTitleColors[@(state)] ?: _uiTitleColors[@(UIControlStateNormal)];
	if (color == nil && _uiButtonType == UIButtonTypeCustom)
		color = [UIColor colorWithWhite:1 alpha:1];
	return color;
}

- (void)setImage:(UIImage *)image forState:(UIControlState)state
{
	NSNumber *key = @(state);
	if (_uiImages[key] == image || [_uiImages[key] isEqual:image])
		return;
	if (image != nil)
		_uiImages[key] = image;
	else
		[_uiImages removeObjectForKey:key];
	[self _updateContent];
}

- (UIImage *)imageForState:(UIControlState)state
{
	return _uiImages[@(state)] ?: _uiImages[@(UIControlStateNormal)];
}

- (NSString *)currentTitle { return [self titleForState:[self state]]; }
- (UIColor *)currentTitleColor { return [self _titleColor]; }
- (UIImage *)currentImage { return [self imageForState:[self state]]; }

/* The title label and image view are created on first use. */
- (UILabel *)titleLabel
{
	if (_titleLabel == nil) {
		_titleLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[_titleLabel setTextAlignment:NSTextAlignmentCenter];
		/* The defaults of a button without a configuration; what an
		 * application then sets on the label stays. */
		[_titleLabel setFont:[UIFont systemFontOfSize:18]];
		[_titleLabel setLineBreakMode:NSLineBreakByTruncatingMiddle];
		[self addSubview:_titleLabel];
		[self _updateContent];
	}
	return _titleLabel;
}

- (UIImageView *)imageView
{
	if (_imageView == nil) {
		_imageView = [[UIImageView alloc] initWithFrame:CGRectZero];
		[self insertSubview:_imageView atIndex:0];
		[self _updateContent];
	}
	return _imageView;
}

/* Buttons other than custom ones draw their title in the tint color when no
 * title color is set; a dimmed color shows the highlighted state. */
- (UIColor *)_titleColor
{
	UIColor *color = [self titleColorForState:[self state]];
	if (color == nil)
		color = [self tintColor];
	if (_uiButtonType != UIButtonTypeCustom && [self isHighlighted] && _uiTitleColors[@(UIControlStateHighlighted)] == nil)
		color = [color colorWithAlphaComponent:0.5];
	return color;
}

- (UILabel *)_existingTitleLabel { return _titleLabel; }
- (UIImageView *)_existingImageView { return _imageView; }

- (void)_updateContent
{
	_UIKitButtonUpdate(self);
}

- (void)setHighlighted:(BOOL)highlighted
{
	BOOL changed = highlighted != [self isHighlighted];
	[super setHighlighted:highlighted];
	if (changed)
		[self _updateContent];
}

- (void)setSelected:(BOOL)selected
{
	BOOL changed = selected != [self isSelected];
	[super setSelected:selected];
	if (changed)
		[self _updateContent];
}

- (void)setEnabled:(BOOL)enabled
{
	BOOL changed = enabled != [self isEnabled];
	[super setEnabled:enabled];
	if (changed)
		[self _updateContent];
}

- (void)tintColorDidChange { [super tintColorDidChange]; [self _updateContent]; }

- (CGSize)intrinsicContentSize
{
	return _UIKitButtonSize(self, _layoutWidth);
}

- (CGSize)sizeThatFits:(CGSize)size
{
	return _UIKitButtonSize(self, size.width);
}

/* Titles that wrap make the height depend on the width layout finds. */
- (BOOL)_needsDoubleUpdateConstraintsPass
{
	return ![self translatesAutoresizingMaskIntoConstraints] && _UIKitButtonWraps(self);
}

- (void)_prepareForFirstIntrinsicContentSizeCalculation { _layoutWidth = 0; }

- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds
{
	_layoutWidth = bounds.size.width;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	_UIKitButtonLayout(self);
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	BOOL wasInside = [self isTouchInside] || [self pointInside:[[touches anyObject] locationInView:self] withEvent:event];
	[super touchesEnded:touches withEvent:event];
	if (wasInside && [self isEnabled])
		_UIKitButtonPrimaryAction(self);
}

@end
