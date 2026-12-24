#import "UIKitPrivate.h"
#import <Foundation/NSValue.h>
#import "UIKitNibCoding.h"

@implementation UIButton {
	NSMutableDictionary<NSNumber *, UIImage *> *_uiImages;
	UILabel *_titleLabel;
	UIImageView *_imageView;
}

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
- (void)setTitle:(NSString *)title forState:(UIControlState)state
{
	NSNumber *key = @(state);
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

- (void)_updateContent
{
	NSString *title = [self currentTitle];
	if (title != nil || _titleLabel != nil) {
		UILabel *label = [self titleLabel];
		[label setText:title];
		[label setTextColor:[self _titleColor]];
	}
	UIImage *image = [self currentImage];
	if (image != nil || _imageView != nil)
		[[self imageView] setImage:image];
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
}

- (void)setHighlighted:(BOOL)highlighted { [super setHighlighted:highlighted]; [self _updateContent]; }
- (void)setSelected:(BOOL)selected { [super setSelected:selected]; [self _updateContent]; }
- (void)setEnabled:(BOOL)enabled { [super setEnabled:enabled]; [self _updateContent]; }
- (void)tintColorDidChange { [super tintColorDidChange]; [self _updateContent]; }

- (CGSize)intrinsicContentSize
{
	CGSize image = _imageView != nil && [_imageView image] != nil ? [[_imageView image] size] : CGSizeZero;
	CGSize title = [[self currentTitle] length] > 0 ? [_titleLabel intrinsicContentSize] : CGSizeZero;
	return CGSizeMake(image.width + title.width, MAX(image.height, title.height));
}

- (CGSize)sizeThatFits:(CGSize)size
{
	return [self intrinsicContentSize];
}

/* The image and the title side by side, centred in the button. */
- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGSize image = _imageView != nil && [_imageView image] != nil ? [[_imageView image] size] : CGSizeZero;
	CGSize title = [[self currentTitle] length] > 0 ? [_titleLabel intrinsicContentSize] : CGSizeZero;
	title.width = MIN(title.width, MAX(0, bounds.size.width - image.width));
	CGFloat x = bounds.origin.x + floor((bounds.size.width - image.width - title.width) / 2);
	CGFloat midY = CGRectGetMidY(bounds);
	[_imageView setFrame:CGRectMake(x, floor(midY - image.height / 2), image.width, image.height)];
	[_titleLabel setFrame:CGRectMake(x + image.width, floor(midY - title.height / 2), title.width, title.height)];
}

@end
