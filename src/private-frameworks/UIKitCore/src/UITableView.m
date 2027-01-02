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
#import "UIKitListsPrivate.h"
#import "UITableViewListsPrivate.h"
#import <QuartzCore/QuartzCore.h>
#import "UIKitNibCoding.h"

const CGFloat UITableViewAutomaticDimension = -1;
NSString *const UITableViewIndexSearch = @"{search}";
NSNotificationName const UITableViewSelectionDidChangeNotification = @"UITableViewSelectionDidChangeNotification";

/* Sizes used where a property is left automatic.  UIKit documents none of
 * them; these are Darling's choices. */
static const CGFloat defaultRowHeight = 44;
static const CGFloat defaultHeaderHeight = 28;
/* The space above the first section of a grouped table when that has no header, and an automatic footer without text. */
static const CGFloat groupedTopSpacing = 35;
static const CGFloat groupedBottomSpacing = 20;
static const CGFloat groupedFooterHeight = 17.5;
/* GUESS: measured from a picture of a Mac Catalyst program on macOS. */
static const CGFloat insetGroupedCornerRadius = 12;
static const CGFloat cellMargin = 16;

@interface UITableView (CellTouches)
- (BOOL)_cellShouldHighlight:(UITableViewCell *)cell;
- (void)_cell:(UITableViewCell *)cell highlighted:(BOOL)highlighted;
- (void)_cellTapped:(UITableViewCell *)cell;
- (BOOL)_extendsSelectionWithModifiers:(UIKeyModifierFlags)flags;
- (void)_cellClicked:(UITableViewCell *)cell modifiers:(UIKeyModifierFlags)flags;
- (void)_accessoryTapped:(UITableViewCell *)cell;
@end

@interface UIView (DarlingFitting)
- (BOOL)_holdsConstraints;
@end

static UITableView *tableOf(UIView *view)
{
	for (UIView *each = [view superview]; each != nil; each = [each superview])
		if ([each isKindOfClass:[UITableView class]])
			return (UITableView *)each;
	return nil;
}

#pragma mark - UITableViewCell

@interface UITableViewCell (UIKitTableStyle)
- (void)setTableViewStyle:(UITableViewStyle)style;
@end

/* QUIRK: the font sizes of the two labels in each cell style (Default, Value1, Value2, Subtitle), first for the Pad
 * idiom, then for the Mac idiom. Not documented. Evidence: black-box observation in Mac Catalyst processes on macOS
 * 26.7.3 (tier 2). GUESS: on iOS as for the Pad idiom. Test: tests/src/uikit_mac_idiom.m */
static UIFont *labelFontOfCell(UITableViewCellStyle style, BOOL detail)
{
	static const CGFloat sizes[2][4][2] = { { { 17, 17 }, { 17, 17 }, { 13, 13 }, { 17, 15 } },
	                                        { { 12, 11 }, { 12, 13 }, { 12, 10 }, { 12, 11 } } };
	return [UIFont systemFontOfSize:sizes[_UIKitHasMacIdiom()][style >= 0 && style < 4 ? style : 0][detail]];
}

@implementation UITableViewCell {
	NSString *_reuseIdentifier;
	UITableViewCellStyle _style;
	UIView *_contentView;
	UILabel *_textLabel;
	UILabel *_detailTextLabel;
	UIImageView *_imageView;
	UILabel *_accessoryLabel;
	UIView *_accessoryView;
	UIView *_backgroundView;
	UIView *_selectedBackgroundView;
	CALayer *_separator;
	UIEdgeInsets _separatorInset;
	UIEdgeInsets _tableSeparatorInset;
	__weak UITableView *_editingTable; /* the target of the editing controls */
	BOOL _hasSeparatorInset;
	BOOL _tracking;
	BOOL _inside;                 /* a Command or Shift click, not highlighted */
	UITableViewCellEditingStyle _editingStyle;
	UIControl *_editControl;
	UIView *_reorderControl;
	BOOL _indentsForEditing;
	UIView *_editingAccessoryView;
	UIView *_multipleSelectionBackgroundView;
	UITableViewStyle _tableViewStyle;
}

- (BOOL)_mayBeLaidOutAlone { return YES; }

/* QUIRK: a cell answers the key "tableViewStyle" with the style of the table that last showed it as a row, and plain
 * before that. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: uikit_table_cell_style. */
- (UITableViewStyle)tableViewStyle
{
	return _tableViewStyle;
}

- (void)setTableViewStyle:(UITableViewStyle)style
{
	_tableViewStyle = style;
}

/* QUIRK: a cell answers the key "currentStateMask" with its transition state: the old one in -willTransitionToState:, the
 * new one in -didTransitionToState:. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
 * Test: uikit_table_cell_style. */
- (UITableViewCellStateMask)currentStateMask
{
	return _editing ? UITableViewCellStateShowingEditControlMask : UITableViewCellStateDefaultMask;
}

@synthesize showsReorderControl = _showsReorderControl;
@synthesize shouldIndentWhileEditing = _shouldIndentWhileEditing;
@synthesize focusStyle = _focusStyle;
@synthesize userInteractionEnabledWhileDragging = _userInteractionEnabledWhileDragging;
@synthesize hidesAccessoryWhenEditing = _hidesAccessoryWhenEditing;
@synthesize target = _target, editAction = _editAction, accessoryAction = _accessoryAction;
@synthesize reuseIdentifier = _reuseIdentifier;
@synthesize selectionStyle = _selectionStyle;
@synthesize selected = _selected;
@synthesize highlighted = _highlighted;
@synthesize accessoryType = _accessoryType;
@synthesize editingAccessoryType = _editingAccessoryType;
@synthesize editing = _editing;
@synthesize indentationLevel = _indentationLevel;
@synthesize indentationWidth = _indentationWidth;

- (void)_cellInit:(UITableViewCellStyle)style identifier:(NSString *)identifier
{
	_style = style;
	_reuseIdentifier = [identifier copy];
	_selectionStyle = UITableViewCellSelectionStyleDefault;
	_indentationWidth = 10;
	_shouldIndentWhileEditing = YES;
	_hidesAccessoryWhenEditing = YES;
	_contentView = [[UIView alloc] initWithFrame:[self bounds]];
	[self addSubview:_contentView];
	[self setBackgroundColor:[UIColor whiteColor]];
}

- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)identifier
{
	if ((self = [super initWithFrame:CGRectMake(0, 0, 320, defaultRowHeight)]))
		[self _cellInit:style identifier:identifier];
	return self;
}

/* QUIRK: a cell made with -init or -initWithFrame: goes through -initWithStyle:reuseIdentifier:, where subclasses set
 * themselves up, and gets that one's size, not the frame's.
 * Evidence: black-box observation on macOS 27.3, Mac Catalyst (tier 2). Test: tests/src/uikit_view_initializer_chains.m */
- (instancetype)init
{
	return [self initWithFrame:CGRectMake(0, 0, 320, defaultRowHeight)];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	return [self initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}

- (instancetype)initWithFrame:(CGRect)frame reuseIdentifier:(NSString *)identifier
{
	if ((self = [super initWithFrame:frame]))
		[self _cellInit:UITableViewCellStyleDefault identifier:identifier];
	return self;
}

/* An archived cell brings its own content view and the labels of its
 * style; archives name no style for the default one.  The cell's archived
 * separator and background views are UIKit's own and are not kept. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		UITableViewCellStyle style = UITableViewCellStyleDefault;
		if ([coder containsValueForKey:@"UITableViewCellStyle"])
			style = [coder decodeIntegerForKey:@"UITableViewCellStyle"];
		[self _cellInit:style identifier:[coder decodeObjectForKey:@"UIReuseIdentifier"]];
		UIView *content = UINibCellArchivedView(coder, @"UIContentView");
		if (content != nil && content != _contentView) {
			[_contentView removeFromSuperview];
			_contentView = content;
			if ([content superview] != self)
				[self addSubview:content];
		}
		UIView *label = UINibCellArchivedView(coder, @"UITextLabel");
		if ([label isKindOfClass:[UILabel class]])
			_textLabel = (UILabel *)label;
		label = UINibCellArchivedView(coder, @"UIDetailTextLabel");
		if ([label isKindOfClass:[UILabel class]])
			_detailTextLabel = (UILabel *)label;
		UIView *image = UINibCellArchivedView(coder, @"UIImageView");
		if ([image isKindOfClass:[UIImageView class]])
			_imageView = (UIImageView *)image;
		UINibDecodeTableViewCell(self, coder);
	}
	return self;
}

- (UIView *)contentView { return _contentView; }
- (UITableViewCellStyle)_cellStyle { return _style; }

- (UILabel *)textLabel
{
	if (_textLabel == nil) {
		_textLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[_textLabel setFont:labelFontOfCell(_style, NO)];
		if (_style == UITableViewCellStyleValue2) {
			[_textLabel setTextAlignment:NSTextAlignmentRight];
			[_textLabel setTextColor:[self tintColor]];
		}
		[_contentView addSubview:_textLabel];
		[self setNeedsLayout];
	}
	return _textLabel;
}

- (UILabel *)detailTextLabel
{
	if (_style == UITableViewCellStyleDefault)
		return nil;
	if (_detailTextLabel == nil) {
		_detailTextLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[_detailTextLabel setFont:labelFontOfCell(_style, YES)];
		if (_style != UITableViewCellStyleValue2)
			[_detailTextLabel setTextColor:[UIColor grayColor]];
		if (_style == UITableViewCellStyleValue1)
			[_detailTextLabel setTextAlignment:NSTextAlignmentRight];
		[_contentView addSubview:_detailTextLabel];
		[self setNeedsLayout];
	}
	return _detailTextLabel;
}

- (UIImageView *)imageView
{
	if (_imageView == nil) {
		_imageView = [[UIImageView alloc] initWithFrame:CGRectZero];
		[_contentView addSubview:_imageView];
		[self setNeedsLayout];
	}
	return _imageView;
}

- (UIView *)backgroundView { return _backgroundView; }

- (void)setBackgroundView:(UIView *)view
{
	if (view == _backgroundView)
		return;
	[_backgroundView removeFromSuperview];
	_backgroundView = view;
	if (view != nil)
		[self insertSubview:view atIndex:0];
	[self setNeedsLayout];
}

- (UIView *)selectedBackgroundView { return _selectedBackgroundView; }

- (void)setSelectedBackgroundView:(UIView *)view
{
	if (view == _selectedBackgroundView)
		return;
	[_selectedBackgroundView removeFromSuperview];
	_selectedBackgroundView = view;
	/* A cell that is not selected does not show it, and has nothing to lay out. */
	if ((_selected || _highlighted) && _selectionStyle != UITableViewCellSelectionStyleNone)
		[self _updateSelectionAppearance];
}

- (void)_updateSelectionAppearance
{
	BOOL marked = (_selected || _highlighted) && _selectionStyle != UITableViewCellSelectionStyleNone;
	if (marked && _selectedBackgroundView == nil) {
		_selectedBackgroundView = [[UIView alloc] initWithFrame:[self bounds]];
		[_selectedBackgroundView setBackgroundColor:[UIColor colorWithWhite:0.82 alpha:1]];
	}
	if (marked) {
		[_selectedBackgroundView setFrame:[self bounds]];
		[self insertSubview:_selectedBackgroundView belowSubview:_contentView];
	} else {
		[_selectedBackgroundView removeFromSuperview];
	}
	[_textLabel setHighlighted:marked];
	[_detailTextLabel setHighlighted:marked];
	[self _setNeedsUpdateConfiguration];
}

- (void)setSelected:(BOOL)selected { [self setSelected:selected animated:NO]; }
- (void)setHighlighted:(BOOL)highlighted { [self setHighlighted:highlighted animated:NO]; }

- (void)setSelected:(BOOL)selected animated:(BOOL)animated
{
	_selected = selected;
	[self _updateSelectionAppearance];
}

- (void)setHighlighted:(BOOL)highlighted animated:(BOOL)animated
{
	_highlighted = highlighted;
	[self _updateSelectionAppearance];
}

- (void)setEditing:(BOOL)editing { [self setEditing:editing animated:NO]; }

- (void)setEditing:(BOOL)editing animated:(BOOL)animated
{
	if (_editing != editing) {
		UITableViewCellStateMask state = editing ? UITableViewCellStateShowingEditControlMask : UITableViewCellStateDefaultMask;
		[self willTransitionToState:state];
		_editing = editing;
		[self _setNeedsUpdateConfiguration];
		[self didTransitionToState:state];
		[self setNeedsLayout];
	}
}

- (void)willTransitionToState:(UITableViewCellStateMask)state {}
- (void)didTransitionToState:(UITableViewCellStateMask)state {}
- (void)dragStateDidChange:(UITableViewCellDragState)state {}
- (BOOL)showingDeleteConfirmation { return NO; }
- (UITableViewCellEditingStyle)editingStyle { return _editingStyle; }
- (void)setEditingStyle:(UITableViewCellEditingStyle)style { _editingStyle = style; [self setNeedsLayout]; }

- (UIView *)editingAccessoryView { return _editingAccessoryView; }
- (void)setEditingAccessoryView:(UIView *)view
{
	[_editingAccessoryView removeFromSuperview];
	_editingAccessoryView = view;
	[self setNeedsLayout];
}

- (UIView *)multipleSelectionBackgroundView { return _multipleSelectionBackgroundView; }
- (void)setMultipleSelectionBackgroundView:(UIView *)view
{
	[_multipleSelectionBackgroundView removeFromSuperview];
	_multipleSelectionBackgroundView = view;
	[self _updateSelectionAppearance];
}

- (void)_setEditingStyle:(UITableViewCellEditingStyle)style reorder:(BOOL)reorder indent:(BOOL)indent table:(UITableView *)table
{
	/* The table asks at every layout; a cell that has its controls stays as it is. */
	BOOL indents = indent && style != UITableViewCellEditingStyleNone;
	if (style == _editingStyle && indents == _indentsForEditing && table == _editingTable
	    && (_editControl != nil) == (style != UITableViewCellEditingStyleNone)
	    && (_reorderControl != nil) == (reorder || _showsReorderControl))
		return;
	_editingStyle = style;
	_editingTable = table;
	_indentsForEditing = indents;
	[_editControl removeFromSuperview];
	_editControl = nil;
	[_reorderControl removeFromSuperview];
	_reorderControl = nil;
	if (style != UITableViewCellEditingStyleNone) {
		BOOL remove = style == UITableViewCellEditingStyleDelete;
		UILabel *badge = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 22, 22)];
		[badge setText:remove ? @"\u2212" : @"+"];
		[badge setTextColor:[UIColor whiteColor]];
		[badge setTextAlignment:NSTextAlignmentCenter];
		[badge setBackgroundColor:remove ? [UIColor redColor] : [UIColor greenColor]];
		[[badge layer] setCornerRadius:11];
		[[badge layer] setMasksToBounds:YES];
		[badge setUserInteractionEnabled:NO];
		_editControl = [[UIControl alloc] initWithFrame:[badge bounds]];
		[_editControl addSubview:badge];
		[_editControl addTarget:table action:@selector(_editControlTapped:) forControlEvents:UIControlEventTouchUpInside];
		[self addSubview:_editControl];
	}
	if (reorder || _showsReorderControl) {
		UILabel *handle = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 30, 30)];
		[handle setText:@"\u2261"];
		[handle setTextColor:[UIColor grayColor]];
		[handle setTextAlignment:NSTextAlignmentCenter];
		[handle setUserInteractionEnabled:YES];
		[handle addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:table action:@selector(_reorderPanned:)]];
		_reorderControl = handle;
		[self addSubview:handle];
	}
	[self setNeedsLayout];
}

- (void)setAccessoryType:(UITableViewCellAccessoryType)type
{
	if (_accessoryType == type)
		return;
	_accessoryType = type;
	static NSString *const glyphs[] = { nil, @"\u203a", @"\u24d8 \u203a", @"\u2713", @"\u24d8" };
	NSString *glyph = type >= 0 && type <= UITableViewCellAccessoryDetailButton ? glyphs[type] : nil;
	if (glyph == nil) {
		[_accessoryLabel removeFromSuperview];
		_accessoryLabel = nil;
	} else {
		if (_accessoryLabel == nil) {
			_accessoryLabel = [[UILabel alloc] initWithFrame:CGRectZero];
			[_accessoryLabel setTextAlignment:NSTextAlignmentCenter];
			[self addSubview:_accessoryLabel];
		}
		[_accessoryLabel setTextColor:type == UITableViewCellAccessoryDisclosureIndicator ? [UIColor grayColor] : [self tintColor]];
		[_accessoryLabel setText:glyph];
	}
	[self setNeedsLayout];
}

- (UIView *)accessoryView { return _accessoryView; }

- (void)setAccessoryView:(UIView *)view
{
	if (_accessoryView == view && (view == nil || [view superview] == self))
		return;
	[_accessoryView removeFromSuperview];
	_accessoryView = view;
	if (view != nil)
		[self addSubview:view];
	[self setNeedsLayout];
}

- (UIEdgeInsets)separatorInset { return _separatorInset; }

- (void)setSeparatorInset:(UIEdgeInsets)inset
{
	// QUIRK: an inset that the cell already has asks for no layout, also not inside its own layoutSubviews.
	// Not documented. Evidence: observed on macOS 26.7.3 (Catalyst, tier 2). Test: uikit_cell_same_values.
	if (_hasSeparatorInset && UIEdgeInsetsEqualToEdgeInsets(_separatorInset, inset))
		return;
	_separatorInset = inset;
	_hasSeparatorInset = YES;
	[self _layoutSeparator];
	[self setNeedsLayout];
}

- (void)_layoutSeparator
{
	UIEdgeInsets used = _hasSeparatorInset ? _separatorInset : _tableSeparatorInset;
	CGSize size = [self bounds].size;
	/* One pixel of the display, whole or it would be drawn over parts of two. */
	CGFloat pixel = 1 / MAX([[self traitCollection] displayScale], 1);
	[_separator setFrame:CGRectMake(used.left, size.height - pixel, MAX(0, size.width - used.left - used.right), pixel)];
}

/* The rounded corners of the first and last row of a section in an inset grouped table. */
- (void)_roundCorners:(CACornerMask)corners radius:(CGFloat)radius
{
	CALayer *layer = [self layer];
	[layer setCornerRadius:corners != 0 ? radius : 0];
	[layer setMaskedCorners:corners];
	[layer setMasksToBounds:YES];
}

- (void)_setSeparatorColor:(UIColor *)color inset:(UIEdgeInsets)inset
{
	if (color == nil) {
		[_separator removeFromSuperlayer];
		_separator = nil;
		return;
	}
	if (_separator == nil) {
		_separator = [CALayer layer];
		[_separator setZPosition:1];
		[[self layer] addSublayer:_separator];
	}
	[_separator setBackgroundColor:[color CGColor]];
	_tableSeparatorInset = inset;
	[self _layoutSeparator];
}

- (void)prepareForReuse
{
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	[_backgroundView setFrame:bounds];
	[_selectedBackgroundView setFrame:bounds];
	CGFloat right = bounds.size.width, left = 0;
	[self _layoutSeparator];
	_UIKitLayoutBackground(self);
	[self _updateConfigurationIfNeeded];
	if (_editControl != nil) {
		[_editControl setFrame:CGRectMake(cellMargin / 2, (bounds.size.height - 22) / 2, 22, 22)];
		left = _indentsForEditing ? 22 + cellMargin : 0;
	}
	if (_reorderControl != nil) {
		right -= 30 + cellMargin / 2;
		[_reorderControl setFrame:CGRectMake(right, (bounds.size.height - 30) / 2, 30, 30)];
	}
	UIView *editingAccessory = _editing ? _editingAccessoryView : nil;
	[_accessoryView setHidden:_editing && (_editingAccessoryView != nil || _editControl != nil)];
	[_accessoryLabel setHidden:_editing && _hidesAccessoryWhenEditing && _editingAccessoryType == UITableViewCellAccessoryNone];
	if (editingAccessory != nil) {
		CGSize size = [editingAccessory bounds].size;
		right -= size.width + cellMargin;
		[editingAccessory setFrame:CGRectMake(right, (bounds.size.height - size.height) / 2, size.width, size.height)];
		[self addSubview:editingAccessory];
	} else if (_accessoryView != nil) {
		CGSize size = [_accessoryView bounds].size;
		right -= size.width + cellMargin;
		[_accessoryView setFrame:CGRectMake(right, (bounds.size.height - size.height) / 2, size.width, size.height)];
	} else if (_accessoryLabel != nil) {
		CGFloat width = [_accessoryLabel sizeThatFits:bounds.size].width;
		right -= width + cellMargin;
		[_accessoryLabel setFrame:CGRectMake(right, 0, width, bounds.size.height)];
	}
	[_contentView setFrame:CGRectMake(left, 0, MAX(0, right - left), bounds.size.height)];

	CGFloat x = cellMargin + _indentationLevel * _indentationWidth;
	CGFloat height = bounds.size.height;
	if (_imageView != nil && [_imageView image] != nil) {
		CGSize size = [[_imageView image] size];
		CGFloat scale = size.height > height - 8 && size.height > 0 ? (height - 8) / size.height : 1;
		[_imageView setFrame:CGRectMake(x, (height - size.height * scale) / 2, size.width * scale, size.height * scale)];
		x += size.width * scale + 12;
	}
	CGFloat width = MAX(0, right - x - (_accessoryView == nil && _accessoryLabel == nil ? cellMargin : 8));
	CGSize text = _textLabel != nil ? [_textLabel sizeThatFits:CGSizeMake(width, 0)] : CGSizeZero;
	CGSize detail = _detailTextLabel != nil ? [_detailTextLabel sizeThatFits:CGSizeMake(width, 0)] : CGSizeZero;
	switch (_style) {
	case UITableViewCellStyleSubtitle: {
		CGFloat top = (height - text.height - detail.height) / 2;
		[_textLabel setFrame:CGRectMake(x, top, width, text.height)];
		[_detailTextLabel setFrame:CGRectMake(x, top + text.height, width, detail.height)];
		break;
	}
	case UITableViewCellStyleValue1:
		[_textLabel setFrame:CGRectMake(x, 0, MIN(text.width, width), height)];
		[_detailTextLabel setFrame:CGRectMake(x + MIN(text.width, width) + 8, 0,
		                                      MAX(0, width - MIN(text.width, width) - 8), height)];
		break;
	case UITableViewCellStyleValue2:
		[_textLabel setFrame:CGRectMake(x, 0, 90, height)];
		[_detailTextLabel setFrame:CGRectMake(x + 96, 0, MAX(0, width - 96), height)];
		break;
	default:
		[_textLabel setFrame:CGRectMake(x, 0, width, height)];
		break;
	}
}

/* The height a self-sizing row takes; subclasses override. */
- (CGSize)sizeThatFits:(CGSize)size
{
	CGFloat content = 0;
	if (_textLabel != nil)
		content += [_textLabel sizeThatFits:CGSizeMake(size.width - 2 * cellMargin, 0)].height;
	if (_style == UITableViewCellStyleSubtitle && _detailTextLabel != nil)
		content += [_detailTextLabel sizeThatFits:CGSizeMake(size.width - 2 * cellMargin, 0)].height;
	return CGSizeMake(size.width, MAX(defaultRowHeight, ceil(content) + 22));
}

/* A cell is as high as the constraints in its content view make it, plus the
 * separator; without constraints it is its -sizeThatFits:.  Observed on macOS
 * 26.7.3, Mac Catalyst. */
- (CGSize)systemLayoutSizeFittingSize:(CGSize)targetSize
          withHorizontalFittingPriority:(UILayoutPriority)horizontal
                verticalFittingPriority:(UILayoutPriority)vertical
{
	if (![_contentView _holdsConstraints]) {
		CGFloat width = [self bounds].size.width;
		return CGSizeMake(width, [self sizeThatFits:CGSizeMake(width, 0)].height);
	}
	[self layoutIfNeeded];
	CGFloat accessory = [self bounds].size.width - [_contentView bounds].size.width;
	CGSize target = CGSizeMake(MAX(0, targetSize.width - accessory), targetSize.height);
	CGSize size = [_contentView systemLayoutSizeFittingSize:target withHorizontalFittingPriority:horizontal
						   verticalFittingPriority:vertical];
	UITableView *table = tableOf(self);
	if (table == nil || [table separatorStyle] != UITableViewCellSeparatorStyleNone)
		size.height += 1 / [[UIScreen mainScreen] scale];
	size.width += accessory;
	return size;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITableView *table = tableOf(self);
	UIView *accessory = _accessoryLabel;
	if (accessory != nil && _accessoryType >= UITableViewCellAccessoryDetailDisclosureButton
	    && _accessoryType != UITableViewCellAccessoryCheckmark
	    && CGRectContainsPoint([accessory frame], [[touches anyObject] locationInView:self])) {
		[table _accessoryTapped:self];
		return;
	}
	_inside = [table _extendsSelectionWithModifiers:[event modifierFlags]];
	_tracking = !_inside && [table _cellShouldHighlight:self];
	if (_tracking)
		[table _cell:self highlighted:YES];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	BOOL inside = CGRectContainsPoint([self bounds], [[touches anyObject] locationInView:self]);
	if (_tracking && inside != _highlighted)
		[tableOf(self) _cell:self highlighted:inside];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITableView *table = tableOf(self);
	BOOL tapped = _inside && CGRectContainsPoint([self bounds], [[touches anyObject] locationInView:self]);
	_inside = NO;
	if (_tracking) {
		_tracking = NO;
		/* A press dragged out of the row lost its highlight on the way. */
		tapped = _highlighted;
		if (tapped)
			[table _cell:self highlighted:NO];
	}
	if (tapped)
		[table _cellClicked:self modifiers:[event modifierFlags]];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	_tracking = _inside = NO;
	[tableOf(self) _cell:self highlighted:NO];
}

@end

#pragma mark - UITableViewCell, the older interface

@implementation UITableViewCell (UIKitEditActions)

/* For a subclass to call super; a plain cell offers none of them. */
- (void)copy:(id)sender {}
- (void)cut:(id)sender {}
- (void)paste:(id)sender {}

- (BOOL)canPerformAction:(SEL)action withSender:(id)sender
{
	if ((action == @selector(copy:) || action == @selector(cut:) || action == @selector(paste:))
	    && [self methodForSelector:action] == [UITableViewCell instanceMethodForSelector:action])
		return [[self nextResponder] canPerformAction:action withSender:sender];
	return [super canPerformAction:action withSender:sender];
}

@end

@implementation UITableViewCell (Forwarding)

- (NSString *)text { return [[self textLabel] text]; }
- (void)setText:(NSString *)text { [[self textLabel] setText:text]; [self setNeedsLayout]; }
- (UIFont *)font { return [[self textLabel] font]; }
- (void)setFont:(UIFont *)font { [[self textLabel] setFont:font]; }
- (NSTextAlignment)textAlignment { return [[self textLabel] textAlignment]; }
- (void)setTextAlignment:(NSTextAlignment)alignment { [[self textLabel] setTextAlignment:alignment]; }
- (NSLineBreakMode)lineBreakMode { return [[self textLabel] lineBreakMode]; }
- (void)setLineBreakMode:(NSLineBreakMode)mode { [[self textLabel] setLineBreakMode:mode]; }
- (UIColor *)textColor { return [[self textLabel] textColor]; }
- (void)setTextColor:(UIColor *)color { [[self textLabel] setTextColor:color]; }
- (UIColor *)selectedTextColor { return [[self textLabel] highlightedTextColor]; }
- (void)setSelectedTextColor:(UIColor *)color { [[self textLabel] setHighlightedTextColor:color]; }
- (UIImage *)image { return [[self imageView] image]; }
- (void)setImage:(UIImage *)image { [[self imageView] setImage:image]; [self setNeedsLayout]; }
- (UIImage *)selectedImage { return [[self imageView] highlightedImage]; }
- (void)setSelectedImage:(UIImage *)image { [[self imageView] setHighlightedImage:image]; }

@end

#pragma mark - UITableViewHeaderFooterView

@implementation UITableViewHeaderFooterView {
	NSString *_reuseIdentifier;
	UIView *_contentView;
	UILabel *_textLabel, *_detailLabel;
	UIView *_backgroundView;
}

- (BOOL)_mayBeLaidOutAlone { return YES; }

@synthesize reuseIdentifier = _reuseIdentifier;

- (UILabel *)detailTextLabel
{
	if (_detailLabel == nil) {
		_detailLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[_detailLabel setFont:[UIFont systemFontOfSize:12]];
		[_contentView addSubview:_detailLabel];
		[self setNeedsLayout];
	}
	return _detailLabel;
}

- (instancetype)initWithReuseIdentifier:(NSString *)identifier
{
	if ((self = [super initWithFrame:CGRectZero])) {
		_reuseIdentifier = [identifier copy];
		_contentView = [[UIView alloc] initWithFrame:CGRectZero];
		[self addSubview:_contentView];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [self initWithReuseIdentifier:nil]))
		[self setFrame:frame];
	return self;
}

/* An archived header keeps its archived content view. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_reuseIdentifier = [[coder decodeObjectForKey:@"UIReuseIdentifier"] copy];
		_contentView = UINibCellArchivedView(coder, @"UIContentView");
		if (_contentView == nil)
			_contentView = [[UIView alloc] initWithFrame:[self bounds]];
		if ([_contentView superview] != self)
			[self addSubview:_contentView];
	}
	return self;
}

- (UIView *)contentView { return _contentView; }

- (UILabel *)textLabel
{
	if (_textLabel == nil) {
		_textLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[_textLabel setFont:[UIFont boldSystemFontOfSize:14]];
		[_contentView addSubview:_textLabel];
		[self setNeedsLayout];
	}
	return _textLabel;
}

- (UIView *)backgroundView { return _backgroundView; }

- (void)setBackgroundView:(UIView *)view
{
	if (view == _backgroundView)
		return;
	[_backgroundView removeFromSuperview];
	_backgroundView = view;
	if (view != nil)
		[self insertSubview:view atIndex:0];
	[self setNeedsLayout];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	[_backgroundView setFrame:bounds];
	[_contentView setFrame:bounds];
	_UIKitLayoutBackground(self);
	[self _updateConfigurationIfNeeded];
	CGRect area = CGRectInset([_contentView bounds], cellMargin, 0);
	if (_detailLabel != nil) {
		CGFloat half = area.size.height / 2;
		[_detailLabel setFrame:CGRectMake(area.origin.x, half, area.size.width, half)];
		area.size.height = half;
	}
	[_textLabel setFrame:area];
}

/* A header is as high as the constraints in its content view make it.  Observed on macOS 26.7.3, Mac Catalyst. */
- (CGSize)systemLayoutSizeFittingSize:(CGSize)targetSize
          withHorizontalFittingPriority:(UILayoutPriority)horizontal
                verticalFittingPriority:(UILayoutPriority)vertical
{
	if (![_contentView _holdsConstraints])
		return [super systemLayoutSizeFittingSize:targetSize withHorizontalFittingPriority:horizontal
					  verticalFittingPriority:vertical];
	[self layoutIfNeeded];
	return [_contentView systemLayoutSizeFittingSize:targetSize withHorizontalFittingPriority:horizontal
				 verticalFittingPriority:vertical];
}

- (void)prepareForReuse
{
}

@end

#pragma mark - UITableView

@interface _UITableSection : NSObject {
@public
	NSInteger rows;
	NSString *headerTitle, *footerTitle;
	CGFloat top, headerHeight, footerHeight, leading, total;
	BOOL headerFits, footerFits;   /* the delegate's view decides, and has not been measured yet */
	BOOL headerKnown, footerKnown; /* a measured height, which the next geometry starts from */
	NSMutableData *rowTops;    /* rows + 1 CGFloats, absolute */
	NSMutableData *rowHeights; /* rows CGFloats */
	NSMutableData *rowStates;  /* rows bytes, a UITableRowState each */
}
@end

/* What the height of a row is worth. */
enum UITableRowState {
	UITableRowEstimated,    /* the delegate has not been asked for the height yet */
	UITableRowSelfSizing,   /* the cell decides, and has not been measured yet */
	UITableRowKnown,
};

@implementation _UITableSection
@end

@implementation UITableView {
	UITableViewStyle _style;
	__weak id<UITableViewDataSource> _dataSource;
	NSMutableArray<_UITableSection *> *_sections;
	NSMutableDictionary<NSIndexPath *, UITableViewCell *> *_visible;
	NSMutableDictionary<NSNumber *, UIView *> *_headers;
	NSMutableDictionary<NSNumber *, UIView *> *_footers;
	NSMutableDictionary<NSString *, NSMutableArray *> *_reuse;
	NSMutableDictionary<NSString *, Class> *_cellClasses;
	NSMutableDictionary<NSString *, Class> *_headerClasses;
	/* Heights that the next geometry starts from, a CGFloat for each row, negative for none. */
	NSArray<NSData *> *_carried;
	NSMutableArray<NSIndexPath *> *_selected;
	/* The ends of the range that Shift extends. */
	NSIndexPath *_anchor, *_rangeEnd;
	UIView *_tableHeaderView;
	UIView *_tableFooterView;
	UIView *_backgroundView;
	UIColor *_separatorColor;
	BOOL _needsReload;
	BOOL _tiling;
	CGFloat _geometryWidth;

	NSInteger _batch;
	NSMutableArray<NSIndexPath *> *_deletedRows, *_insertedRows, *_movedFrom, *_movedTo;
	NSMutableIndexSet *_deletedSections, *_insertedSections;
}

@dynamic delegate;
@synthesize style = _style;
@synthesize rowHeight = _rowHeight;
@synthesize estimatedRowHeight = _estimatedRowHeight;
@synthesize sectionHeaderHeight = _sectionHeaderHeight;
@synthesize sectionFooterHeight = _sectionFooterHeight;
@synthesize sectionHeaderTopPadding = _sectionHeaderTopPadding;
@synthesize separatorStyle = _separatorStyle;
@synthesize separatorInset = _separatorInset;
@synthesize allowsSelection = _allowsSelection;
@synthesize allowsSelectionDuringEditing = _allowsSelectionDuringEditing;
@synthesize allowsMultipleSelection = _allowsMultipleSelection;
@synthesize editing = _editing;

- (void)_tableInit:(UITableViewStyle)style
{
	_style = style;
	/* As observed for a new table under Mac Catalyst on macOS 27.3. */
	[self setAlwaysBounceVertical:YES];
	_rowHeight = _estimatedRowHeight = UITableViewAutomaticDimension;
	_sectionHeaderHeight = _sectionFooterHeight = UITableViewAutomaticDimension;
	_separatorStyle = UITableViewCellSeparatorStyleSingleLine;
	_separatorColor = [UIColor colorWithWhite:0.78 alpha:1];
	/* Zero, as observed for a new table under Mac Catalyst on macOS 27.3.  Separators don't reach the edge on iOS
	 * (documentation of separatorInset), where the default is 15 (https://cnblogs.com/Zev_Fung/p/5650922.html).
	 * GUESS: that source is of iOS 7 and later; the default of recent versions was not looked up.
	 * GUESS: the inset grouped style, which is newer than that source, has 20 on iOS too. */
	_separatorInset = style == UITableViewStyleInsetGrouped ? UIEdgeInsetsMake(0, 20, 0, 0)
	                : _UIKitIsIOS() ? UIEdgeInsetsMake(0, 15, 0, 0) : UIEdgeInsetsZero;
	if (!_UIKitIsIOS())
		[self setLayoutMargins:UIEdgeInsetsZero];
	_allowsSelection = YES;
	_visible = [NSMutableDictionary dictionary];
	_headers = [NSMutableDictionary dictionary];
	_footers = [NSMutableDictionary dictionary];
	_reuse = [NSMutableDictionary dictionary];
	_cellClasses = [NSMutableDictionary dictionary];
	_headerClasses = [NSMutableDictionary dictionary];
	_selected = [NSMutableArray array];
	_needsReload = YES;
	[self setAlwaysBounceVertical:YES];
	[self setBackgroundColor:style == UITableViewStylePlain ? [UIColor whiteColor]
	                                                        : [UIColor colorWithWhite:0.95 alpha:1]];
}

- (instancetype)initWithFrame:(CGRect)frame style:(UITableViewStyle)style
{
	if ((self = [super initWithFrame:frame]))
		[self _tableInit:style];
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	return [self initWithFrame:frame style:UITableViewStylePlain];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		[self _tableInit:(UITableViewStyle)[coder decodeIntegerForKey:@"UITableViewStyle"]];
		UINibDecodeTableView(self, coder);
	}
	return self;
}

- (id<UITableViewDataSource>)dataSource { return _dataSource; }

- (void)setDataSource:(id<UITableViewDataSource>)dataSource
{
	_dataSource = dataSource;
	[self _invalidate];
}

- (void)_invalidate
{
	_needsReload = YES;
	[self setNeedsLayout];
}

#pragma mark Registration and reuse

- (void)registerClass:(Class)cellClass forCellReuseIdentifier:(NSString *)identifier
{
	_cellClasses[identifier] = cellClass;
}

- (void)registerClass:(Class)viewClass forHeaderFooterViewReuseIdentifier:(NSString *)identifier
{
	_headerClasses[identifier] = viewClass;
}

/* A nib takes the place of a class registered for the identifier, and the
 * other way round; the registrations share one table. */
- (void)registerNib:(UINib *)nib forCellReuseIdentifier:(NSString *)identifier
{
	_cellClasses[identifier] = (id)nib;
}

- (void)registerNib:(UINib *)nib forHeaderFooterViewReuseIdentifier:(NSString *)identifier
{
	_headerClasses[identifier] = (id)nib;
}

- (id)_dequeue:(NSString *)identifier
{
	NSMutableArray *queue = _reuse[identifier];
	id view = [queue lastObject];
	if (view != nil) {
		[queue removeLastObject];
		[view prepareForReuse];
	}
	return view;
}

- (UITableViewCell *)dequeueReusableCellWithIdentifier:(NSString *)identifier
{
	UITableViewCell *cell = [self _dequeue:identifier];
	id registered = _cellClasses[identifier];
	if (cell == nil && [registered isKindOfClass:[UINib class]])
		cell = UINibInstantiateReusableView(registered, [UITableViewCell class]);
	else if (cell == nil && registered != nil)
		cell = [[registered alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:identifier];
	return cell;
}

- (UITableViewCell *)dequeueReusableCellWithIdentifier:(NSString *)identifier forIndexPath:(NSIndexPath *)indexPath
{
	UITableViewCell *cell = [self _reconfiguringCellFor:identifier indexPath:indexPath]
		?: [self dequeueReusableCellWithIdentifier:identifier];
	if (cell == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"unable to dequeue a cell with identifier %@: register a class for the identifier", identifier];
	return cell;
}

- (UITableViewHeaderFooterView *)dequeueReusableHeaderFooterViewWithIdentifier:(NSString *)identifier
{
	UITableViewHeaderFooterView *view = [self _dequeue:identifier];
	id registered = _headerClasses[identifier];
	if (view == nil && [registered isKindOfClass:[UINib class]])
		view = UINibInstantiateReusableView(registered, [UITableViewHeaderFooterView class]);
	else if (view == nil && registered != nil)
		view = [[registered alloc] initWithReuseIdentifier:identifier];
	return view;
}

- (void)_recycle:(UIView *)view identifier:(NSString *)identifier
{
	[view removeFromSuperview];
	if (identifier == nil)
		return;
	NSMutableArray *queue = _reuse[identifier];
	if (queue == nil)
		_reuse[identifier] = queue = [NSMutableArray array];
	[queue addObject:view];
}

- (void)_recycleCellAt:(NSIndexPath *)path
{
	UITableViewCell *cell = _visible[path];
	[_visible removeObjectForKey:path];
	[self _recycle:cell identifier:[cell reuseIdentifier]];
	if ([[self delegate] respondsToSelector:@selector(tableView:didEndDisplayingCell:forRowAtIndexPath:)])
		[[self delegate] tableView:self didEndDisplayingCell:cell forRowAtIndexPath:path];
}

- (void)_recycleAll
{
	for (NSIndexPath *path in [_visible allKeys])
		[self _recycleCellAt:path];
	for (NSMutableDictionary *views in @[ _headers, _footers ]) {
		for (NSNumber *key in [views allKeys]) {
			UIView *view = views[key];
			[self _recycle:view identifier:[view isKindOfClass:[UITableViewHeaderFooterView class]]
			                                   ? [(UITableViewHeaderFooterView *)view reuseIdentifier] : nil];
		}
		[views removeAllObjects];
	}
}

#pragma mark Model

- (NSInteger)_dataSectionCount
{
	if (_dataSource == nil)
		return 0;
	if ([_dataSource respondsToSelector:@selector(numberOfSectionsInTableView:)])
		return [_dataSource numberOfSectionsInTableView:self];
	return 1;
}

/* The height of a row that is not known: the delegate's estimate or the table's. */
- (CGFloat)_estimatedHeightForRow:(NSIndexPath *)path
{
	id<UITableViewDelegate> delegate = [self delegate];
	CGFloat height = _estimatedRowHeight;
	if ([delegate respondsToSelector:@selector(tableView:estimatedHeightForRowAtIndexPath:)])
		height = [delegate tableView:self estimatedHeightForRowAtIndexPath:path];
	return height > 0 ? height : defaultRowHeight;
}

- (CGFloat)_ownHeightOfRow:(NSIndexPath *)path
{
	id<UITableViewDelegate> delegate = [self delegate];
	return [delegate respondsToSelector:@selector(tableView:heightForRowAtIndexPath:)]
		? [delegate tableView:self heightForRowAtIndexPath:path] : _rowHeight;
}

/* With estimates, which are the default, the delegate is asked for the height of a row only when the row comes near the
 * visible part; an estimated height of 0 turns them off (documentation of estimatedRowHeight). */
- (BOOL)_defersRowHeights
{
	return _estimatedRowHeight != 0
		|| [[self delegate] respondsToSelector:@selector(tableView:estimatedHeightForRowAtIndexPath:)];
}

- (BOOL)_hasRow:(NSIndexPath *)path
{
	return path != nil && [path section] < (NSInteger)[_sections count] && [path row] < _sections[[path section]]->rows;
}

- (enum UITableRowState)_stateOfRow:(NSIndexPath *)path
{
	return [self _hasRow:path] ? ((const uint8_t *)[_sections[[path section]]->rowStates bytes])[[path row]] : UITableRowKnown;
}

- (CGFloat)_topOfRow:(NSIndexPath *)path
{
	return [self _hasRow:path] ? ((const CGFloat *)[_sections[[path section]]->rowTops bytes])[[path row]] : 0;
}

- (CGFloat)_heightOfRow:(NSIndexPath *)path
{
	return [self _hasRow:path] ? ((const CGFloat *)[_sections[[path section]]->rowHeights bytes])[[path row]] : 0;
}

/* Whether the height is another one now.  The rows are placed by _placeSections. */
- (BOOL)_setHeight:(CGFloat)height state:(enum UITableRowState)state ofRow:(NSIndexPath *)path
{
	if (![self _hasRow:path])
		return NO;
	_UITableSection *section = _sections[[path section]];
	CGFloat *stored = (CGFloat *)[section->rowHeights mutableBytes] + [path row];
	BOOL changed = *stored != height;
	*stored = height;
	((uint8_t *)[section->rowStates mutableBytes])[[path row]] = state;
	return changed;
}

/* Asks the delegate for the height of a row that has an estimate.  Whether the height changed. */
- (BOOL)_settleRow:(NSIndexPath *)path
{
	if ([self _stateOfRow:path] != UITableRowEstimated)
		return NO;
	CGFloat height = [self _ownHeightOfRow:path];
	if (height != UITableViewAutomaticDimension)
		return [self _setHeight:MAX(height, 0) state:UITableRowKnown ofRow:path];
	if ([self _hasRow:path])
		((uint8_t *)[_sections[[path section]]->rowStates mutableBytes])[[path row]] = UITableRowSelfSizing;
	return NO;
}

/* The height and state of a row for a new geometry.  carried is the height it had before, negative for none. */
- (void)_startRow:(NSIndexPath *)path carried:(CGFloat)carried
{
	CGFloat height = UITableViewAutomaticDimension;
	enum UITableRowState state = UITableRowKnown;
	if ([[self delegate] respondsToSelector:@selector(tableView:heightForRowAtIndexPath:)] && [self _defersRowHeights])
		state = UITableRowEstimated;
	else
		height = [self _ownHeightOfRow:path];
	if (state == UITableRowKnown && height == UITableViewAutomaticDimension)
		state = UITableRowSelfSizing;
	if (state != UITableRowKnown)
		height = carried >= 0 ? carried : [self _estimatedHeightForRow:path];
	[self _setHeight:MAX(height, 0) state:state ofRow:path];
}

- (void)_forgetHeightOfRow:(NSIndexPath *)path
{
	if ([self _hasRow:path])
		[self _startRow:path carried:[self _heightOfRow:path]];
}

/* The heights of the rows down to the bottom edge of the visible part.  A reload starts from them, so that the rows that
 * are visible stay where they are, as they do on macOS. */
- (NSArray<NSData *> *)_heightsAboveBottomEdge
{
	NSMutableArray *heights = [NSMutableArray array];
	CGFloat bottom = CGRectGetMaxY([self bounds]);
	for (_UITableSection *section in _sections) {
		const CGFloat *tops = [section->rowTops bytes];
		NSInteger count = 0;
		while (count < section->rows && tops[count] < bottom)
			count++;
		[heights addObject:[section->rowHeights subdataWithRange:NSMakeRange(0, count * sizeof(CGFloat))]];
	}
	return heights;
}

/* UITableViewController answers the header and footer methods for a subclass
 * to call super; the table lays out as if the delegate had not implemented them. */
static BOOL delegateProvides(id delegate, SEL selector)
{
	return [delegate respondsToSelector:selector]
		&& !([delegate isKindOfClass:[UITableViewController class]]
		     && [delegate methodForSelector:selector] == [UITableViewController instanceMethodForSelector:selector]);
}

static CGFloat groupedAutomaticHeight(BOOL header, BOOL title)
{
	if (_UIKitHasMacIdiom())
		return header ? 24 : title ? 23 : groupedFooterHeight;
	return title ? (header ? 40.5 : 30) : groupedFooterHeight;
}

/* GUESS: a height that isn't given is one of whole pixels; the measured ones are from a display with two pixels a point. */
- (CGFloat)_wholePixels:(CGFloat)height
{
	CGFloat scale = MAX([[self traitCollection] displayScale], 1);
	return ceil(height * scale) / scale;
}

/* QUIRK: in a grouped table with automatic heights, a delegate that estimates a header or footer without a title at exactly 0
 * is not asked for its height, and the section is laid out as if there were no delegate methods for it: the first section
 * has no header at all, the others have the automatic height.
 * Evidence: black-box observation on macOS 27.3, Mac Catalyst, both idioms (tier 2).
 * Test: tests/src/uikit_table_grouped_sections.m */
- (BOOL)_delegateEstimatesNoHeader:(BOOL)header section:(NSInteger)section title:(NSString *)title
{
	id<UITableViewDelegate> delegate = [self delegate];
	if (_style == UITableViewStylePlain || _UIKitIsIOS() || title != nil
	    || (header ? _sectionHeaderHeight : _sectionFooterHeight) != UITableViewAutomaticDimension)
		return NO;
	if (header)
		return delegateProvides(delegate, @selector(tableView:estimatedHeightForHeaderInSection:))
		       && [delegate tableView:self estimatedHeightForHeaderInSection:section] == 0;
	return delegateProvides(delegate, @selector(tableView:estimatedHeightForFooterInSection:))
	       && [delegate tableView:self estimatedHeightForFooterInSection:section] == 0;
}

/* Whether the delegate decides about a header or footer.
 * QUIRK: in a grouped table, one without a title whose view the delegate cannot provide has the automatic height, and the
 * delegate is not asked for the height, unless the table's own height is set or its estimate is 0.
 * Evidence: black-box observation on macOS 27.3, Mac Catalyst, both idioms (tier 2).
 * Test: tests/src/uikit_table_grouped_sections.m */
- (BOOL)_asksDelegateAboutHeader:(BOOL)header title:(NSString *)title
{
	if (_style == UITableViewStylePlain || _UIKitIsIOS() || title != nil)
		return YES;
	if (delegateProvides([self delegate], header ? @selector(tableView:viewForHeaderInSection:)
	                                             : @selector(tableView:viewForFooterInSection:)))
		return YES;
	return (header ? _sectionHeaderHeight : _sectionFooterHeight) != UITableViewAutomaticDimension
	       || (header ? [self estimatedSectionHeaderHeight] : [self estimatedSectionFooterHeight]) == 0;
}

/* Only the first section of a grouped table goes without a header; the others have at least an empty one. */
- (BOOL)_groupedSectionHasHeader:(NSInteger)section title:(NSString *)title
{
	id<UITableViewDelegate> delegate = [self delegate];
	if (section > 0 || title != nil)
		return YES;
	if ([self _delegateEstimatesNoHeader:YES section:section title:title])
		return NO;
	if (!delegateProvides(delegate, @selector(tableView:viewForHeaderInSection:)))
		return delegateProvides(delegate, @selector(tableView:heightForHeaderInSection:))
		       && [self _asksDelegateAboutHeader:YES title:title];
	if (_UIKitIsIOS() || [self estimatedSectionHeaderHeight] != 0 || _sectionHeaderHeight != UITableViewAutomaticDimension)
		return YES;
	/* Without an estimate an automatic height is that of the view, at once. */
	if (delegateProvides(delegate, @selector(tableView:heightForHeaderInSection:))
	    && [delegate tableView:self heightForHeaderInSection:section] != UITableViewAutomaticDimension)
		return YES;
	return [delegate tableView:self viewForHeaderInSection:section] != nil;
}

- (CGFloat)_heightForHeader:(BOOL)header section:(NSInteger)section title:(NSString *)title
{
	id<UITableViewDelegate> delegate = [self delegate];
	CGFloat height = header ? _sectionHeaderHeight : _sectionFooterHeight;
	BOOL fromDelegate = NO, grouped = _style != UITableViewStylePlain;
	if (header && grouped && ![self _groupedSectionHasHeader:section title:title])
		return 0;
	if (grouped && [self _delegateEstimatesNoHeader:header section:section title:title])
		return [self _wholePixels:groupedAutomaticHeight(header, NO)];
	if (![self _asksDelegateAboutHeader:header title:title]) {
		/* The table's own height, or the automatic one, stands. */
	} else if (header && delegateProvides(delegate, @selector(tableView:heightForHeaderInSection:))) {
		height = [delegate tableView:self heightForHeaderInSection:section];
		fromDelegate = YES;
	} else if (!header && delegateProvides(delegate, @selector(tableView:heightForFooterInSection:))) {
		height = [delegate tableView:self heightForFooterInSection:section];
		fromDelegate = YES;
	}
	BOOL hasContent = title != nil
		|| delegateProvides(delegate, header ? @selector(tableView:viewForHeaderInSection:)
		                                     : @selector(tableView:viewForFooterInSection:));
	if (height != UITableViewAutomaticDimension)
		return fromDelegate || hasContent || grouped ? MAX(height, 0) : 0;
	if (!hasContent)
		return grouped ? [self _wholePixels:groupedAutomaticHeight(header, NO)] : 0;
	/* The view that the delegate gives sets an automatic height; it is measured when it is shown. */
	_UITableSection *stored = _sections[section];
	*(header ? &stored->headerFits : &stored->footerFits) = YES;
	if (header ? stored->headerKnown : stored->footerKnown)
		return header ? stored->headerHeight : stored->footerHeight;
	return grouped ? [self _wholePixels:groupedAutomaticHeight(header, title != nil)] : defaultHeaderHeight;
}

- (void)_readModel
{
	_needsReload = NO;
	NSArray<_UITableSection *> *before = _sections;
	_sections = [NSMutableArray array];
	NSInteger count = [self _dataSectionCount];
	for (NSInteger i = 0; i < count; i++) {
		_UITableSection *section = [[_UITableSection alloc] init];
		if (i < (NSInteger)[before count]) {
			section->headerHeight = before[i]->headerHeight;
			section->footerHeight = before[i]->footerHeight;
			section->headerKnown = before[i]->headerKnown;
			section->footerKnown = before[i]->footerKnown;
		}
		section->rows = [_dataSource tableView:self numberOfRowsInSection:i];
		if ([_dataSource respondsToSelector:@selector(tableView:titleForHeaderInSection:)])
			section->headerTitle = [_dataSource tableView:self titleForHeaderInSection:i];
		if ([_dataSource respondsToSelector:@selector(tableView:titleForFooterInSection:)])
			section->footerTitle = [_dataSource tableView:self titleForFooterInSection:i];
		[_sections addObject:section];
	}
	NSMutableArray *gone = [NSMutableArray array];
	for (NSIndexPath *path in _selected)
		if ([path section] >= count || [path row] >= _sections[[path section]]->rows)
			[gone addObject:path];
	[_selected removeObjectsInArray:gone];
	[self _computeGeometry];
}

/* QUIRK: a height that turns out to differ from the estimate moves the rows below it, and the rows that were on screen keep
 * their place there: the content offset follows.  The position of a row that is asked for (-rectForRowAtIndexPath:) counts
 * the estimates of the rows above it, its height is its own.  A reload and an update keep the visible rows in place too.
 * Not documented.  Evidence: black-box observation of Mac Catalyst on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_table_estimated_heights.m */
- (void)_computeGeometry
{
	NSArray<NSData *> *carried = _carried;
	_carried = nil;
	_geometryWidth = [self bounds].size.width;
	for (NSUInteger i = 0; i < [_sections count]; i++) {
		_UITableSection *section = _sections[i];
		section->leading = _style != UITableViewStylePlain && i == 0 && _tableHeaderView == nil
			&& ![self _groupedSectionHasHeader:i title:section->headerTitle] ? groupedTopSpacing : 0;
		section->headerHeight = [self _heightForHeader:YES section:i title:section->headerTitle];
		section->footerHeight = [self _heightForHeader:NO section:i title:section->footerTitle];
		section->rowTops = [NSMutableData dataWithLength:(section->rows + 1) * sizeof(CGFloat)];
		section->rowHeights = [NSMutableData dataWithLength:section->rows * sizeof(CGFloat)];
		section->rowStates = [NSMutableData dataWithLength:section->rows];
		NSData *before = i < [carried count] ? carried[i] : nil;
		NSInteger known = [before length] / sizeof(CGFloat);
		for (NSInteger row = 0; row < section->rows; row++) @autoreleasepool {
			[self _startRow:[NSIndexPath indexPathForRow:row inSection:i]
			        carried:row < known ? ((const CGFloat *)[before bytes])[row] : -1];
		}
	}
	[self _placeSections];
}

- (void)_placeSections
{
	CGFloat y = 0;
	if (_tableHeaderView != nil) {
		[_tableHeaderView setFrame:CGRectMake(0, 0, _geometryWidth, [_tableHeaderView bounds].size.height)];
		y = [_tableHeaderView bounds].size.height;
	}
	for (_UITableSection *section in _sections) {
		section->top = y;
		y += section->leading + section->headerHeight;
		const CGFloat *heights = [section->rowHeights bytes];
		CGFloat *tops = [section->rowTops mutableBytes];
		for (NSInteger row = 0; row < section->rows; row++) {
			tops[row] = y;
			y += heights[row];
		}
		tops[section->rows] = y;
		y += section->footerHeight;
		section->total = y - section->top;
	}
	if (_tableFooterView != nil) {
		[_tableFooterView setFrame:CGRectMake(0, y, _geometryWidth, [_tableFooterView bounds].size.height)];
		y += [_tableFooterView bounds].size.height;
	}
	if (_style != UITableViewStylePlain && [_sections count] > 0 && !_UIKitIsIOS())
		y += groupedBottomSpacing;
	[self setContentSize:CGSizeMake(_geometryWidth, y)];
}

/* Places the rows anew.  path, whose top was at top, keeps its place on the screen; nil for none. */
- (void)_placeSectionsKeeping:(NSIndexPath *)path at:(CGFloat)top
{
	CGFloat offset = [self contentOffset].y;
	[self _placeSections];
	if (path == nil)
		return;
	offset += [self _topOfRow:path] - top;
	if (![self isTracking])
		offset = MIN(offset, MAX([self _maximumOffset].y, [self _minimumOffset].y));
	[self _shiftContentOffsetBy:offset - [self contentOffset].y];
}

/* The heights of the last geometry hold for its width only. */
- (void)_followWidth
{
	if (_geometryWidth == [self bounds].size.width)
		return;
	NSMutableArray *heights = [NSMutableArray array];
	for (_UITableSection *section in _sections)
		[heights addObject:section->rowHeights];
	_carried = heights;
	[self _computeGeometry];
}

- (NSIndexPath *)_firstShownRowOf:(NSArray<NSIndexPath *> *)paths
{
	for (NSIndexPath *path in paths)
		if (_visible[path] != nil)
			return path;
	return nil;
}

/* The rows in the visible part, with their own heights.  A row that is lower than its estimate lets further ones in. */
- (NSArray<NSIndexPath *> *)_settleVisibleRows
{
	for (;;) {
		NSArray *paths = [self indexPathsForRowsInRect:[self bounds]];
		NSIndexPath *shown = [self _firstShownRowOf:paths];
		CGFloat top = [self _topOfRow:shown];
		CGFloat bottom = CGRectGetMaxY([self bounds]), moved = 0;
		BOOL changed = NO, below = shown == nil;
		for (NSIndexPath *path in paths) {
			/* Rows above the one that keeps its place push nothing down. */
			below = below || [path isEqual:shown];
			if (below && [self _topOfRow:path] + moved >= bottom)
				break;
			CGFloat height = [self _heightOfRow:path];
			changed |= [self _settleRow:path];
			if (below)
				moved += [self _heightOfRow:path] - height;
		}
		if (!changed)
			return paths;
		[self _placeSectionsKeeping:shown at:top];
	}
}

- (void)_ensureModel
{
	if (_needsReload) {
		[self _recycleAll];
		_carried = [self _heightsAboveBottomEdge];
		[self _readModel];
	}
}

- (void)reloadData
{
	_anchor = _rangeEnd = nil;
	[self _invalidate];
}

- (NSInteger)numberOfSections
{
	[self _ensureModel];
	return [_sections count];
}

- (NSInteger)numberOfRowsInSection:(NSInteger)section
{
	[self _ensureModel];
	return section >= 0 && section < (NSInteger)[_sections count] ? _sections[section]->rows : 0;
}

#pragma mark Geometry queries

- (CGRect)rectForSection:(NSInteger)section
{
	[self _ensureModel];
	if (section < 0 || section >= (NSInteger)[_sections count])
		return CGRectZero;
	return CGRectMake(0, _sections[section]->top, [self bounds].size.width, _sections[section]->total);
}

- (CGRect)rectForHeaderInSection:(NSInteger)section
{
	CGRect rect = [self rectForSection:section];
	if (CGRectIsEmpty(rect))
		return CGRectZero;
	rect.origin.y += _sections[section]->leading;
	rect.size.height = _sections[section]->headerHeight;
	return rect;
}

- (CGRect)rectForFooterInSection:(NSInteger)section
{
	CGRect rect = [self rectForSection:section];
	if (CGRectIsEmpty(rect))
		return CGRectZero;
	CGFloat height = _sections[section]->footerHeight;
	rect.origin.y = CGRectGetMaxY(rect) - height;
	rect.size.height = height;
	return rect;
}

- (CGRect)rectForRowAtIndexPath:(NSIndexPath *)path
{
	[self _ensureModel];
	if (path == nil || [path section] >= (NSInteger)[_sections count] || [path row] >= _sections[[path section]]->rows)
		return CGRectZero;
	CGFloat top = ((const CGFloat *)[_sections[[path section]]->rowTops bytes])[[path row]];
	CGFloat height = [self _heightOfRow:path];
	/* The height is the row's own, also where the rows above it still have estimates (see _computeGeometry). */
	if ([self _stateOfRow:path] == UITableRowEstimated) {
		CGFloat own = [self _ownHeightOfRow:path];
		if (own != UITableViewAutomaticDimension)
			height = MAX(own, 0);
	}
	/* The rows of an inset grouped table keep clear of the table's margins. */
	UIEdgeInsets margins = _style == UITableViewStyleInsetGrouped ? [self layoutMargins] : UIEdgeInsetsZero;
	return CGRectMake(margins.left, top, MAX([self bounds].size.width - margins.left - margins.right, 0), height);
}

- (NSArray<NSIndexPath *> *)indexPathsForRowsInRect:(CGRect)rect
{
	[self _ensureModel];
	NSMutableArray *paths = [NSMutableArray array];
	CGFloat low = CGRectGetMinY(rect), high = CGRectGetMaxY(rect);
	for (NSUInteger i = 0; i < [_sections count]; i++) {
		_UITableSection *section = _sections[i];
		if (section->top + section->total <= low || section->top >= high)
			continue;
		const CGFloat *tops = [section->rowTops bytes];
		NSInteger first = 0, last = section->rows;      /* first row ending below low */
		while (first < last) {
			NSInteger middle = (first + last) / 2;
			if (tops[middle + 1] <= low)
				first = middle + 1;
			else
				last = middle;
		}
		for (NSInteger row = first; row < section->rows && tops[row] < high; row++)
			[paths addObject:[NSIndexPath indexPathForRow:row inSection:i]];
	}
	return paths;
}

- (NSIndexPath *)indexPathForRowAtPoint:(CGPoint)point
{
	if (point.x < 0 || point.x >= [self bounds].size.width)
		return nil;
	return [[self indexPathsForRowsInRect:CGRectMake(point.x, point.y, 1, 0.01)] firstObject];
}

- (NSIndexPath *)indexPathForCell:(UITableViewCell *)cell
{
	for (NSIndexPath *path in _visible)
		if (_visible[path] == cell)
			return path;
	return nil;
}

- (UITableViewCell *)cellForRowAtIndexPath:(NSIndexPath *)path
{
	return _visible[path];
}

- (NSArray<NSIndexPath *> *)indexPathsForVisibleRows
{
	return [[_visible allKeys] sortedArrayUsingSelector:@selector(compare:)];
}

- (NSArray<UITableViewCell *> *)visibleCells
{
	NSMutableArray *cells = [NSMutableArray array];
	for (NSIndexPath *path in [self indexPathsForVisibleRows])
		[cells addObject:_visible[path]];
	return cells;
}

- (UITableViewHeaderFooterView *)headerViewForSection:(NSInteger)section
{
	UIView *view = _headers[@(section)];
	return [view isKindOfClass:[UITableViewHeaderFooterView class]] ? (id)view : nil;
}

- (UITableViewHeaderFooterView *)footerViewForSection:(NSInteger)section
{
	UIView *view = _footers[@(section)];
	return [view isKindOfClass:[UITableViewHeaderFooterView class]] ? (id)view : nil;
}

/* The offset that brings a row to a position; the row's place is that of the present geometry. */
- (CGPoint)_offsetForRow:(NSIndexPath *)path position:(UITableViewScrollPosition)position
{
	CGRect row = [self rectForRowAtIndexPath:path];
	UIEdgeInsets inset = [self adjustedContentInset];
	CGFloat visible = [self bounds].size.height - inset.top - inset.bottom;
	CGPoint offset = [self contentOffset];
	switch (position) {
	case UITableViewScrollPositionTop: offset.y = row.origin.y - inset.top; break;
	case UITableViewScrollPositionMiddle: offset.y = CGRectGetMidY(row) - inset.top - visible / 2; break;
	case UITableViewScrollPositionBottom: offset.y = CGRectGetMaxY(row) - inset.top - visible; break;
	default: return offset;
	}
	return [self _clampOffset:offset];
}

- (void)scrollToRowAtIndexPath:(NSIndexPath *)path atScrollPosition:(UITableViewScrollPosition)position animated:(BOOL)animated
{
	[self _ensureModel];
	[self _followWidth];
	if (![self _hasRow:path])
		return;
	/* The rows that will be visible get their own heights first, without cells unless a cell decides its height.  What is on
	 * the screen now stays in place until the scroll. */
	BOOL changed;
	do {
		NSIndexPath *shown = [self _firstShownRowOf:[self indexPathsForRowsInRect:[self bounds]]];
		CGFloat top = [self _topOfRow:shown];
		changed = [self _settleRow:path];
		if ([self _stateOfRow:path] == UITableRowSelfSizing) {
			[self layoutIfNeeded];
			break;
		}
		if (!changed && position != UITableViewScrollPositionNone) {
			CGRect target = [self bounds];
			target.origin = [self _offsetForRow:path position:position];
			for (NSIndexPath *row in [self indexPathsForRowsInRect:target])
				changed |= [self _settleRow:row];
		}
		if (changed)
			[self _placeSectionsKeeping:shown at:top];
	} while (changed);
	CGRect row = [self rectForRowAtIndexPath:path];
	if (CGRectIsEmpty(row))
		return;
	if (position == UITableViewScrollPositionNone) {
		row.origin.x = [self contentOffset].x;
		[self scrollRectToVisible:row animated:animated];
		return;
	}
	[self setContentOffset:[self _offsetForRow:path position:position] animated:animated];
}

#pragma mark Tiling

- (UIView *)_viewForHeader:(BOOL)header section:(NSInteger)i
{
	_UITableSection *section = _sections[i];
	id<UITableViewDelegate> delegate = [self delegate];
	NSString *title = header ? section->headerTitle : section->footerTitle;
	UIView *view = nil;
	if (header && [delegate respondsToSelector:@selector(tableView:viewForHeaderInSection:)])
		view = [delegate tableView:self viewForHeaderInSection:i];
	else if (!header && [delegate respondsToSelector:@selector(tableView:viewForFooterInSection:)])
		view = [delegate tableView:self viewForFooterInSection:i];
	if (view == nil && title != nil) {
		UITableViewHeaderFooterView *standard = [[UITableViewHeaderFooterView alloc] initWithReuseIdentifier:nil];
		[[standard textLabel] setText:title];
		[[standard textLabel] setTextColor:[UIColor grayColor]];
		if (_style == UITableViewStylePlain && header)
			[standard setBackgroundColor:[UIColor colorWithWhite:0.95 alpha:1]];
		view = standard;
	}
	return view;
}

/* Whether a header or footer turned out to have another height than the one it was placed with. */
- (BOOL)_tileSupplementary:(NSMutableDictionary<NSNumber *, UIView *> *)views header:(BOOL)header visible:(CGRect)visible
{
	BOOL changed = NO;
	NSMutableSet *keep = [NSMutableSet set];
	CGFloat top = visible.origin.y + [self adjustedContentInset].top;
	for (NSUInteger i = 0; i < [_sections count]; i++) {
		_UITableSection *section = _sections[i];
		CGFloat height = header ? section->headerHeight : section->footerHeight;
		if (height <= 0)
			continue;
		CGRect rect = header ? [self rectForHeaderInSection:i] : [self rectForFooterInSection:i];
		/* Plain headers stay at the top while their section is shown. */
		if (header && _style == UITableViewStylePlain && top > rect.origin.y)
			rect.origin.y = MIN(top, section->top + section->total - height);
		if (!CGRectIntersectsRect(rect, visible))
			continue;
		UIView *view = views[@(i)];
		if (view == nil) {
			view = [self _viewForHeader:header section:i];
			if (view == nil)
				continue;
			views[@(i)] = view;
			[self addSubview:view];
			if (header && [[self delegate] respondsToSelector:@selector(tableView:willDisplayHeaderView:forSection:)])
				[[self delegate] tableView:self willDisplayHeaderView:view forSection:i];
		}
		[view setFrame:rect];
		if (header ? section->headerFits : section->footerFits)
			changed |= [self _measureHeader:header view:view section:section];
		if (header)
			[self bringSubviewToFront:view];
		[keep addObject:@(i)];
	}
	for (NSNumber *key in [views allKeys]) {
		if (![keep containsObject:key]) {
			UIView *view = views[key];
			[views removeObjectForKey:key];
			[self _recycle:view identifier:[view isKindOfClass:[UITableViewHeaderFooterView class]]
			                                   ? [(UITableViewHeaderFooterView *)view reuseIdentifier] : nil];
		}
	}
	return changed;
}

- (BOOL)_measureHeader:(BOOL)header view:(UIView *)view section:(_UITableSection *)section
{
	CGFloat *height = header ? &section->headerHeight : &section->footerHeight;
	CGFloat before = *height;
	CGFloat fitting = ceil([view systemLayoutSizeFittingSize:CGSizeMake([view bounds].size.width, 0)
				   withHorizontalFittingPriority:UILayoutPriorityRequired
					 verticalFittingPriority:UILayoutPriorityFittingSizeLevel].height);
	if (_style != UITableViewStylePlain) {
		NSString *title = header ? section->headerTitle : section->footerTitle;
		CGFloat least = [self _wholePixels:groupedAutomaticHeight(header, title != nil)];
		*height = title != nil ? MAX(fitting, least) : fitting > 0 ? fitting : least;
	} else {
		*height = fitting > 0 ? fitting : defaultHeaderHeight;
	}
	*(header ? &section->headerFits : &section->footerFits) = NO;
	*(header ? &section->headerKnown : &section->footerKnown) = YES;
	return *height != before;
}

- (void)_tile
{
	NSArray *paths = [self _settleVisibleRows];
	CGRect visible = [self bounds];
	NSIndexPath *shown = [self _firstShownRowOf:paths];
	CGFloat shownTop = [self _topOfRow:shown];
	NSSet *wanted = [NSSet setWithArray:paths];
	for (NSIndexPath *path in [_visible allKeys])
		if (![wanted containsObject:path])
			[self _recycleCellAt:path];
	BOOL remeasured = NO;
	id<UITableViewDelegate> delegate = [self delegate];
	for (NSIndexPath *path in paths) @autoreleasepool {
		UITableViewCell *cell = _visible[path];
		CGRect rect = [self rectForRowAtIndexPath:path];
		if (cell == nil) {
			cell = [_dataSource tableView:self cellForRowAtIndexPath:path];
			if (cell == nil)
				[NSException raise:NSInternalInconsistencyException
				            format:@"the data source returned no cell for %@", path];
			_visible[path] = cell;
			[cell setTableViewStyle:[self style]];
			[cell setEditing:_editing animated:NO];
			[cell setSelected:[_selected containsObject:path] animated:NO];
			[cell setHighlighted:NO animated:NO];
			[cell setFrame:rect];
			[self insertSubview:cell atIndex:_backgroundView != nil ? 1 : 0];
			if ([delegate respondsToSelector:@selector(tableView:willDisplayCell:forRowAtIndexPath:)])
				[delegate tableView:self willDisplayCell:cell forRowAtIndexPath:path];
		}
		[cell setFrame:rect];
		/* A self-sizing row takes the height its cell asks for. */
		if ([self _stateOfRow:path] == UITableRowSelfSizing) {
			CGFloat height = ceil([cell systemLayoutSizeFittingSize:CGSizeMake(rect.size.width, 0)
					     withHorizontalFittingPriority:UILayoutPriorityRequired
						   verticalFittingPriority:UILayoutPriorityFittingSizeLevel].height);
			if (height <= 0)
				height = defaultRowHeight;
			remeasured |= [self _setHeight:height state:UITableRowKnown ofRow:path];
		}
		[self _configureCell:cell atIndexPath:path];
		BOOL inset = _style == UITableViewStyleInsetGrouped, last = [path row] == _sections[[path section]]->rows - 1;
		if (inset)
			[cell _roundCorners:([path row] == 0 ? kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner : 0)
			                    | (last ? kCALayerMinXMaxYCorner | kCALayerMaxXMaxYCorner : 0)
			             radius:_UIKitIsIOS() ? 10 : insetGroupedCornerRadius];
		[cell _setSeparatorColor:_separatorStyle == UITableViewCellSeparatorStyleNone || (inset && last) ? nil : _separatorColor
		                   inset:_separatorInset];
	}
	if (remeasured) {
		[self _placeSectionsKeeping:shown at:shownTop];
		[self _tile];
		return;
	}
	BOOL moved = [self _tileSupplementary:_headers header:YES visible:visible];
	moved |= [self _tileSupplementary:_footers header:NO visible:visible];
	if (moved) {
		[self _placeSectionsKeeping:shown at:shownTop];
		[self _tile];
	}
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if (_tiling)
		return;
	_tiling = YES;
	[self _ensureModel];
	[self _followWidth];
	[_backgroundView setFrame:[self bounds]];
	[self _tile];
	[self _layoutLists];
	_tiling = NO;
}

- (UIView *)tableHeaderView { return _tableHeaderView; }
- (UIView *)tableFooterView { return _tableFooterView; }
- (UIView *)backgroundView { return _backgroundView; }
- (UIColor *)separatorColor { return _separatorColor; }

- (void)setTableHeaderView:(UIView *)view
{
	[_tableHeaderView removeFromSuperview];
	_tableHeaderView = view;
	if (view != nil)
		[self addSubview:view];
	[self _invalidate];
}

- (void)setTableFooterView:(UIView *)view
{
	[_tableFooterView removeFromSuperview];
	_tableFooterView = view;
	if (view != nil)
		[self addSubview:view];
	[self _invalidate];
}

- (void)setBackgroundView:(UIView *)view
{
	if (view == _backgroundView)
		return;
	[_backgroundView removeFromSuperview];
	_backgroundView = view;
	if (view != nil)
		[self insertSubview:view atIndex:0];
	[self setNeedsLayout];
}

- (void)setSeparatorColor:(UIColor *)color
{
	if (color == _separatorColor || [color isEqual:_separatorColor])
		return;
	_separatorColor = color;
	[self setNeedsLayout];
}

- (void)setSeparatorStyle:(UITableViewCellSeparatorStyle)style
{
	if (style == _separatorStyle)
		return;
	_separatorStyle = style;
	[self setNeedsLayout];
}

#pragma mark Updates

- (void)beginUpdates
{
	if (_batch++ > 0)
		return;
	[self _ensureModel];
	_deletedRows = [NSMutableArray array];
	_insertedRows = [NSMutableArray array];
	_movedFrom = [NSMutableArray array];
	_movedTo = [NSMutableArray array];
	_deletedSections = [NSMutableIndexSet indexSet];
	_insertedSections = [NSMutableIndexSet indexSet];
}

/* The index in the new list of the item that was at old, given what was
 * deleted (old indexes) and inserted (new indexes). */
static NSInteger shiftedIndex(NSInteger old, NSIndexSet *deleted, NSIndexSet *inserted)
{
	__block NSInteger index = old - (NSInteger)[deleted countOfIndexesInRange:NSMakeRange(0, old)];
	[inserted enumerateIndexesUsingBlock:^(NSUInteger at, BOOL *stop) {
		if ((NSInteger)at <= index)
			index++;
		else
			*stop = YES;
	}];
	return index;
}

static NSIndexSet *rowsOfSection(NSArray<NSIndexPath *> *paths, NSInteger section)
{
	NSMutableIndexSet *rows = [NSMutableIndexSet indexSet];
	for (NSIndexPath *path in paths)
		if ([path section] == section)
			[rows addIndex:[path row]];
	return rows;
}

/* The heights of the rows that remain, in their new places. */
- (NSArray<NSData *> *)_heightsAfterUpdatesOf:(NSArray<_UITableSection *> *)old
{
	NSInteger count = (NSInteger)[old count] - (NSInteger)[_deletedSections count] + (NSInteger)[_insertedSections count];
	NSMutableArray *result = [NSMutableArray array];
	for (NSInteger i = 0; i < count; i++)
		[result addObject:[NSData data]];
	for (NSInteger i = 0; i < (NSInteger)[old count]; i++) {
		if ([_deletedSections containsIndex:i])
			continue;
		NSInteger now = shiftedIndex(i, _deletedSections, _insertedSections);
		NSMutableIndexSet *removed = [rowsOfSection(_deletedRows, i) mutableCopy];
		[removed addIndexes:rowsOfSection(_movedFrom, i)];
		NSMutableIndexSet *added = [rowsOfSection(_insertedRows, now) mutableCopy];
		[added addIndexes:rowsOfSection(_movedTo, now)];
		const CGFloat *before = [old[i]->rowHeights bytes];
		NSMutableData *heights = [NSMutableData data];
		const CGFloat none = -1;
		NSInteger row = 0;
		for (NSInteger from = 0; from < old[i]->rows; from++) {
			if ([removed containsIndex:from])
				continue;
			for (; [added containsIndex:row]; row++)
				[heights appendBytes:&none length:sizeof(none)];
			[heights appendBytes:&before[from] length:sizeof(CGFloat)];
			row++;
		}
		if (now < count)
			result[now] = heights;
	}
	return result;
}

- (void)endUpdates
{
	if (_batch == 0 || --_batch > 0)
		return;
	NSArray<_UITableSection *> *old = _sections;
	NSInteger count = [self _dataSectionCount];
	NSInteger expected = (NSInteger)[old count] - (NSInteger)[_deletedSections count] + (NSInteger)[_insertedSections count];
	if (count != expected)
		[NSException raise:NSInternalInconsistencyException
		            format:@"invalid update: %ld sections after the update, %ld expected", (long)count, (long)expected];
	/* Each surviving section's row count must follow from the changes. */
	for (NSInteger i = 0; i < (NSInteger)[old count]; i++) {
		if ([_deletedSections containsIndex:i])
			continue;
		NSInteger now = shiftedIndex(i, _deletedSections, _insertedSections);
		NSInteger rows = old[i]->rows
			- (NSInteger)[rowsOfSection(_deletedRows, i) count] - (NSInteger)[rowsOfSection(_movedFrom, i) count]
			+ (NSInteger)[rowsOfSection(_insertedRows, now) count] + (NSInteger)[rowsOfSection(_movedTo, now) count];
		NSInteger actual = [_dataSource tableView:self numberOfRowsInSection:now];
		if (rows != actual)
			[NSException raise:NSInternalInconsistencyException
			            format:@"invalid update: %ld rows in section %ld after the update, %ld expected",
			                   (long)actual, (long)now, (long)rows];
	}
	NSMutableArray *selected = [NSMutableArray array];
	for (NSIndexPath *path in _selected) {
		NSUInteger moved = [_movedFrom indexOfObject:path];
		if (moved != NSNotFound) {
			[selected addObject:_movedTo[moved]];
			continue;
		}
		if ([_deletedSections containsIndex:[path section]] || [_deletedRows containsObject:path])
			continue;
		NSInteger section = shiftedIndex([path section], _deletedSections, _insertedSections);
		NSMutableIndexSet *removed = [rowsOfSection(_deletedRows, [path section]) mutableCopy];
		[removed addIndexes:rowsOfSection(_movedFrom, [path section])];
		NSMutableIndexSet *added = [rowsOfSection(_insertedRows, section) mutableCopy];
		[added addIndexes:rowsOfSection(_movedTo, section)];
		[selected addObject:[NSIndexPath indexPathForRow:shiftedIndex([path row], removed, added) inSection:section]];
	}
	_selected = selected;
	_anchor = _rangeEnd = nil;
	_carried = [self _heightsAfterUpdatesOf:old];
	[self _recycleAll];
	[self _readModel];
	[self setNeedsLayout];
	[self layoutIfNeeded];
}

- (void)performBatchUpdates:(void (NS_NOESCAPE ^)(void))updates completion:(void (^)(BOOL))completion
{
	[self beginUpdates];
	if (updates != nil)
		updates();
	[self endUpdates];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), ^{ completion(YES); });
}

- (void)insertSections:(NSIndexSet *)sections withRowAnimation:(UITableViewRowAnimation)animation
{
	[self beginUpdates];
	[_insertedSections addIndexes:sections];
	[self endUpdates];
}

- (void)deleteSections:(NSIndexSet *)sections withRowAnimation:(UITableViewRowAnimation)animation
{
	[self beginUpdates];
	[_deletedSections addIndexes:sections];
	[self endUpdates];
}

/* A reload changes no counts: the cells are asked for again. */
- (void)reloadSections:(NSIndexSet *)sections withRowAnimation:(UITableViewRowAnimation)animation
{
	[self beginUpdates];
	[_deletedSections addIndexes:sections];
	[_insertedSections addIndexes:sections];
	[self endUpdates];
}

- (void)moveSection:(NSInteger)section toSection:(NSInteger)newSection
{
	[self beginUpdates];
	[_deletedSections addIndex:section];
	[_insertedSections addIndex:newSection];
	[self endUpdates];
}

- (void)insertRowsAtIndexPaths:(NSArray<NSIndexPath *> *)paths withRowAnimation:(UITableViewRowAnimation)animation
{
	[self beginUpdates];
	[_insertedRows addObjectsFromArray:paths];
	[self endUpdates];
}

- (void)deleteRowsAtIndexPaths:(NSArray<NSIndexPath *> *)paths withRowAnimation:(UITableViewRowAnimation)animation
{
	[self beginUpdates];
	[_deletedRows addObjectsFromArray:paths];
	[self endUpdates];
}

- (void)reloadRowsAtIndexPaths:(NSArray<NSIndexPath *> *)paths withRowAnimation:(UITableViewRowAnimation)animation
{
	[self _ensureModel];
	for (NSIndexPath *path in paths) {
		[self _forgetHeightOfRow:path];
		if (_visible[path] != nil)
			[self _recycleCellAt:path];
	}
	if (_batch == 0) {
		[self _placeSections];
		[self setNeedsLayout];
		[self layoutIfNeeded];
	}
}

- (void)moveRowAtIndexPath:(NSIndexPath *)path toIndexPath:(NSIndexPath *)newPath
{
	[self beginUpdates];
	[_movedFrom addObject:path];
	[_movedTo addObject:newPath];
	[self endUpdates];
}

#pragma mark Selection

- (void)setEditing:(BOOL)editing
{
	[self setEditing:editing animated:NO];
}

- (void)setEditing:(BOOL)editing animated:(BOOL)animated
{
	_editing = editing;
	for (NSIndexPath *path in _visible)
		[_visible[path] setEditing:editing animated:animated];
	[self _editingChanged:animated];
}

- (NSIndexPath *)indexPathForSelectedRow
{
	return [_selected firstObject];
}

- (NSArray<NSIndexPath *> *)indexPathsForSelectedRows
{
	return [_selected count] > 0 ? [_selected copy] : nil;
}

- (void)_setRow:(NSIndexPath *)path selected:(BOOL)selected animated:(BOOL)animated
{
	if (selected) {
		if (![_selected containsObject:path])
			[_selected addObject:path];
	} else {
		[_selected removeObject:path];
	}
	[_visible[path] setSelected:selected animated:animated];
}

/* Programmatic selection does not call the delegate. */
- (void)selectRowAtIndexPath:(NSIndexPath *)path animated:(BOOL)animated scrollPosition:(UITableViewScrollPosition)position
{
	[self _ensureModel];
	if (path == nil || !_allowsMultipleSelection)
		for (NSIndexPath *each in [_selected copy])
			if (![each isEqual:path])
				[self _setRow:each selected:NO animated:animated];
	if (path == nil)
		return;
	[self _setRow:path selected:YES animated:animated];
	if (position != UITableViewScrollPositionNone)
		[self scrollToRowAtIndexPath:path atScrollPosition:position animated:animated];
}

- (void)deselectRowAtIndexPath:(NSIndexPath *)path animated:(BOOL)animated
{
	if (path != nil)
		[self _setRow:path selected:NO animated:animated];
}

- (BOOL)_cellShouldHighlight:(UITableViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil || !(_editing ? _allowsSelectionDuringEditing : _allowsSelection))
		return NO;
	if ([[self delegate] respondsToSelector:@selector(tableView:shouldHighlightRowAtIndexPath:)])
		return [[self delegate] tableView:self shouldHighlightRowAtIndexPath:path];
	return YES;
}

- (void)_cell:(UITableViewCell *)cell highlighted:(BOOL)highlighted
{
	NSIndexPath *path = [self indexPathForCell:cell];
	[cell setHighlighted:highlighted animated:NO];
	id<UITableViewDelegate> delegate = [self delegate];
	if (highlighted && [delegate respondsToSelector:@selector(tableView:didHighlightRowAtIndexPath:)])
		[delegate tableView:self didHighlightRowAtIndexPath:path];
	else if (!highlighted && [delegate respondsToSelector:@selector(tableView:didUnhighlightRowAtIndexPath:)])
		[delegate tableView:self didUnhighlightRowAtIndexPath:path];
}

- (void)_userDeselect:(NSIndexPath *)path
{
	id<UITableViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(tableView:willDeselectRowAtIndexPath:)])
		path = [delegate tableView:self willDeselectRowAtIndexPath:path];
	if (path == nil)
		return;
	[self _setRow:path selected:NO animated:NO];
	if ([delegate respondsToSelector:@selector(tableView:didDeselectRowAtIndexPath:)])
		[delegate tableView:self didDeselectRowAtIndexPath:path];
}

/* QUIRK: in a table that selects several rows, a click with Command or Shift adds to
 * the selection (Command toggles an item, Shift takes a range) and is not
 * highlighted.  Not documented.  Evidence: black-box observation of Mac Catalyst
 * on macOS 26.7.3 (tier 2).  Test: tests/src/uikit_input_collection.m */
- (BOOL)_extendsSelectionWithModifiers:(UIKeyModifierFlags)flags
{
	return _allowsMultipleSelection && !_editing && (flags & (UIKeyModifierCommand | UIKeyModifierShift)) != 0;
}

- (NSIndexPath *)_willSelect:(NSIndexPath *)path
{
	if ([[self delegate] respondsToSelector:@selector(tableView:willSelectRowAtIndexPath:)])
		path = [[self delegate] tableView:self willSelectRowAtIndexPath:path];
	return path;
}

- (void)_select:(NSIndexPath *)path
{
	[self _setRow:path selected:YES animated:NO];
}

- (void)_didSelect:(NSIndexPath *)path
{
	if ([[self delegate] respondsToSelector:@selector(tableView:didSelectRowAtIndexPath:)])
		[[self delegate] tableView:self didSelectRowAtIndexPath:path];
}

- (NSArray<NSIndexPath *> *)_rowsFrom:(NSIndexPath *)from to:(NSIndexPath *)to
{
	NSIndexPath *first = [from compare:to] == NSOrderedDescending ? to : from;
	NSIndexPath *last = first == from ? to : from;
	NSMutableArray *paths = [NSMutableArray array];
	for (NSInteger section = [first section]; section <= [last section]; section++) {
		NSInteger row = section == [first section] ? [first row] : 0;
		NSInteger end = section == [last section] ? [last row] : [self numberOfRowsInSection:section] - 1;
		for (; row <= end; row++)
			[paths addObject:[NSIndexPath indexPathForRow:row inSection:section]];
	}
	return paths;
}

/* Shift selects from the anchor to path, in place of the range before. */
- (void)_extendSelectionTo:(NSIndexPath *)path
{
	if (_anchor == nil)
		_anchor = _rangeEnd = [_selected firstObject] ?: path;
	NSArray *range = [self _rowsFrom:_anchor to:path];
	NSArray *before = [self _rowsFrom:_anchor to:_rangeEnd ?: _anchor];
	_rangeEnd = path;
	for (NSIndexPath *each in range) {
		if ([_selected containsObject:each])
			continue;
		NSIndexPath *chosen = [self _willSelect:each];
		if (chosen == nil)
			continue;
		[self _select:chosen];
		[self _didSelect:chosen];
	}
	for (NSIndexPath *each in before)
		if (![range containsObject:each] && [_selected containsObject:each])
			[self _userDeselect:each];
}

/* Space on a focused row selects it as a click does. */
- (void)_cellTapped:(UITableViewCell *)cell
{
	[self _cellClicked:cell modifiers:0];
}

- (void)_cellClicked:(UITableViewCell *)cell modifiers:(UIKeyModifierFlags)flags
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil)
		return;
	id<UITableViewDelegate> delegate = [self delegate];
	BOOL multiple = _editing ? [self allowsMultipleSelectionDuringEditing] : _allowsMultipleSelection;
	if (_editing && !multiple && !_allowsSelectionDuringEditing)
		return;
	/* On iOS a tap adds a row to a multiple selection or takes it away, outside of editing too (documentation of
	 * allowsMultipleSelection, which describes the Mac separately). */
	BOOL toggles = multiple && (_editing || _UIKitIsIOS());
	BOOL extends = [self _extendsSelectionWithModifiers:flags];
	if (extends && (flags & UIKeyModifierShift)) {
		[self _extendSelectionTo:path];
	} else if ((extends || toggles) && [_selected containsObject:path]) {
		[self _userDeselect:path];
		_anchor = _rangeEnd = path;
	} else {
		path = [self _willSelect:path];
		if (path == nil)
			return;
		/* A plain click replaces the selection, the clicked row included,
		 * also where several rows can be selected (observed on macOS 26.7.3).
		 * While editing, and for one-row selection of an unselected row,
		 * only the other rows are deselected. */
		if (!extends && !toggles)
			for (NSIndexPath *each in [_selected copy])
				[self _userDeselect:each];
		[self _select:path];
		_anchor = _rangeEnd = path;
		[self _didSelect:path];
		if (!extends) {
			/* Extending a selection is no primary action. */
			if ([delegate respondsToSelector:@selector(tableView:performPrimaryActionForRowAtIndexPath:)] && !_editing
			    && (!toggles || [_selected count] == 1)
			    && (![delegate respondsToSelector:@selector(tableView:canPerformPrimaryActionForRowAtIndexPath:)]
			        || [delegate tableView:self canPerformPrimaryActionForRowAtIndexPath:path]))
				[delegate tableView:self performPrimaryActionForRowAtIndexPath:path];
			UINibPerformSelectionSegue(cell);
		}
	}
	[[NSNotificationCenter defaultCenter] postNotificationName:UITableViewSelectionDidChangeNotification object:self];
}

/* The focus moved to the row of a table whose selection follows it. */
- (void)_cellFocused:(UITableViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil || !_allowsSelection || [_selected isEqualToArray:@[ path ]])
		return;
	path = [self _willSelect:path];
	if (path == nil)
		return;
	for (NSIndexPath *each in [_selected copy])
		[self _userDeselect:each];
	[self _select:path];
	_anchor = _rangeEnd = path;
	[self _didSelect:path];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITableViewSelectionDidChangeNotification object:self];
}

- (void)_accessoryTapped:(UITableViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path != nil && [[self delegate] respondsToSelector:@selector(tableView:accessoryButtonTappedForRowWithIndexPath:)])
		[[self delegate] tableView:self accessoryButtonTappedForRowWithIndexPath:path];
}

@end

#pragma mark - Static table content

/* The rows, headers and footers of a table with static cells, as Interface
 * Builder archives them (connected to the table view controller's
 * staticDataSource). */
@interface UINibStaticRow : NSObject <NSCoding> {
@public
	UITableViewCell *_cell;
	CGFloat _height;
}
@end

@implementation UINibStaticRow
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_cell = [coder decodeObjectForKey:@"UITableRowCell"];
		_height = [coder containsValueForKey:@"UITableRowHeight"] ? [coder decodeDoubleForKey:@"UITableRowHeight"]
		                                                          : UITableViewAutomaticDimension;
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

@interface UINibStaticSection : NSObject <NSCoding> {
@public
	NSString *_header;
	NSString *_footer;
	NSArray<UINibStaticRow *> *_rows;
}
@end

@implementation UINibStaticSection
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_header = [coder decodeObjectForKey:@"UITableSectionHeaderTitle"];
		_footer = [coder decodeObjectForKey:@"UITableSectionFooterTitle"];
		_rows = [coder decodeObjectForKey:@"UITableSectionRows"];
	}
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

@interface UINibStaticDataSource : NSObject <NSCoding> {
@public
	NSArray<UINibStaticSection *> *_sections;
}
@end

@implementation UINibStaticDataSource
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init]))
		_sections = [coder decodeObjectForKey:@"UITableSections"];
	return self;
}
- (void)encodeWithCoder:(NSCoder *)coder
{
}
@end

#pragma mark - UITableViewController

@implementation UITableViewController {
	UITableViewStyle _style;
	BOOL _clearsSelection;
	UINibStaticDataSource *_staticDataSource;
}

- (void)setStaticDataSource:(UINibStaticDataSource *)source
{
	_staticDataSource = source;
}

- (UINibStaticRow *)_staticRowAtIndexPath:(NSIndexPath *)path
{
	NSArray *sections = _staticDataSource != nil ? _staticDataSource->_sections : nil;
	NSInteger section = [path section], row = [path row];
	if (section < 0 || section >= (NSInteger)[sections count])
		return nil;
	NSArray *rows = ((UINibStaticSection *)sections[section])->_rows;
	return row >= 0 && row < (NSInteger)[rows count] ? rows[row] : nil;
}

- (UINibStaticSection *)_staticSection:(NSInteger)section
{
	NSArray *sections = _staticDataSource != nil ? _staticDataSource->_sections : nil;
	return section >= 0 && section < (NSInteger)[sections count] ? sections[section] : nil;
}

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super _initControllerWithNibName:nibName bundle:bundle]))
		_clearsSelection = YES;
	return self;
}

- (instancetype)init { return [self initWithStyle:UITableViewStylePlain]; }

- (instancetype)initWithStyle:(UITableViewStyle)style
{
	if ((self = [self _initControllerWithNibName:nil bundle:nil]))
		_style = style;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_clearsSelection = YES;
	if (self != nil)
		UINibDecodeTableViewController(self, coder);
	return self;
}

/* A controller with a nib (a storyboard scene's view nib included) loads its
 * table view from it; otherwise it makes one of its style. */
- (void)loadView
{
	if ([self nibName] != nil) {
		[super loadView];
		return;
	}
	UITableView *table = [[UITableView alloc] initWithFrame:[[UIScreen mainScreen] bounds] style:_style];
	[table setDelegate:self];
	[table setDataSource:self];
	[self setView:table];
}

- (UITableView *)tableView
{
	return (UITableView *)[self view];
}

- (void)setTableView:(UITableView *)table
{
	[self setView:table];
}

- (BOOL)clearsSelectionOnViewWillAppear { return _clearsSelection; }
- (void)setClearsSelectionOnViewWillAppear:(BOOL)clears { _clearsSelection = clears; }
- (UIRefreshControl *)refreshControl { return [[self tableView] refreshControl]; }
- (void)setRefreshControl:(UIRefreshControl *)control { [[self tableView] setRefreshControl:control]; }

- (void)viewWillAppear:(BOOL)animated
{
	[super viewWillAppear:animated];
	if (_clearsSelection)
		for (NSIndexPath *path in [[self tableView] indexPathsForSelectedRows])
			[[self tableView] deselectRowAtIndexPath:path animated:animated];
}

/* With static cells these return the archived content; a subclass may
 * override them and call super. */
- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView
{
	return _staticDataSource != nil ? (NSInteger)[_staticDataSource->_sections count] : 1;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section
{
	UINibStaticSection *content = [self _staticSection:section];
	return content != nil ? (NSInteger)[content->_rows count] : 0;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath
{
	UINibStaticRow *row = [self _staticRowAtIndexPath:indexPath];
	if (row != nil)
		return row->_cell;
	return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section
{
	UINibStaticSection *content = [self _staticSection:section];
	return content != nil ? content->_header : nil;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section
{
	UINibStaticSection *content = [self _staticSection:section];
	return content != nil ? content->_footer : nil;
}

- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)indexPath
{
	UINibStaticRow *row = [self _staticRowAtIndexPath:indexPath];
	if (row != nil && row->_height != UITableViewAutomaticDimension)
		return row->_height;
	return [tableView rowHeight];
}

/* A static table has automatic header and footer heights and no views of its
 * own; a dynamic one answers 0 to a subclass that calls super.  Observed on
 * macOS 26.7.3, Mac Catalyst.
 * GUESS: the dynamic 0 holds for a table in a window too.  It was observed on
 * tables outside one, with sectionHeaderHeight both automatic and set. */
- (CGFloat)tableView:(UITableView *)tableView heightForHeaderInSection:(NSInteger)section
{
	return _staticDataSource != nil ? UITableViewAutomaticDimension : 0;
}

- (CGFloat)tableView:(UITableView *)tableView heightForFooterInSection:(NSInteger)section
{
	return _staticDataSource != nil ? UITableViewAutomaticDimension : 0;
}

- (UIView *)tableView:(UITableView *)tableView viewForHeaderInSection:(NSInteger)section { return nil; }
- (UIView *)tableView:(UITableView *)tableView viewForFooterInSection:(NSInteger)section { return nil; }
- (NSInteger)tableView:(UITableView *)tableView indentationLevelForRowAtIndexPath:(NSIndexPath *)indexPath { return 0; }
- (void)tableView:(UITableView *)tableView willBeginEditingRowAtIndexPath:(NSIndexPath *)indexPath {}
- (void)tableView:(UITableView *)tableView didEndEditingRowAtIndexPath:(NSIndexPath *)indexPath {}
- (void)tableView:(UITableView *)tableView didBeginMultipleSelectionInteractionAtIndexPath:(NSIndexPath *)indexPath {}

/* Only a static table (or a subclass that overrides them) answers for these, so
 * that the table does not ask for every row and section. */
- (BOOL)respondsToSelector:(SEL)selector
{
	if (_staticDataSource == nil
	    && (selector == @selector(tableView:heightForRowAtIndexPath:)
	        || selector == @selector(tableView:heightForHeaderInSection:)
	        || selector == @selector(tableView:heightForFooterInSection:)
	        || selector == @selector(tableView:viewForHeaderInSection:)
	        || selector == @selector(tableView:viewForFooterInSection:)
	        || selector == @selector(tableView:titleForHeaderInSection:)
	        || selector == @selector(tableView:titleForFooterInSection:)
	        || selector == @selector(tableView:indentationLevelForRowAtIndexPath:))
	    && [self methodForSelector:selector] == [UITableViewController instanceMethodForSelector:selector])
		return NO;
	return [super respondsToSelector:selector];
}

@end

@implementation UIContextualAction {
	UIContextualActionStyle _style;
	UIContextualActionHandler _handler;
	UIColor *_backgroundColor;
}

@synthesize style = _style;
@synthesize handler = _handler;
@synthesize title = _title;
@synthesize image = _image;

+ (instancetype)contextualActionWithStyle:(UIContextualActionStyle)style title:(NSString *)title handler:(UIContextualActionHandler)handler
{
	UIContextualAction *action = [[self alloc] init];
	action->_style = style;
	action->_title = [title copy];
	action->_handler = [handler copy];
	return action;
}

- (UIColor *)backgroundColor
{
	return _backgroundColor ?: (_style == UIContextualActionStyleDestructive ? [UIColor redColor] : [UIColor grayColor]);
}

- (void)setBackgroundColor:(UIColor *)color
{
	_backgroundColor = [color copy];
}

@end

@implementation UISwipeActionsConfiguration {
	NSArray<UIContextualAction *> *_actions;
}

@synthesize actions = _actions;
@synthesize performsFirstActionWithFullSwipe = _performsFirstActionWithFullSwipe;

+ (instancetype)configurationWithActions:(NSArray<UIContextualAction *> *)actions
{
	UISwipeActionsConfiguration *configuration = [[self alloc] init];
	configuration->_actions = [actions copy];
	configuration->_performsFirstActionWithFullSwipe = YES;
	return configuration;
}

@end
