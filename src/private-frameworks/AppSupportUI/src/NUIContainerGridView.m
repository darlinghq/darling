// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "NUIContainerView.h"

extern const CGFloat NUIContainerViewLengthUseDefault;

@class NUIContainerGridView;

// Stands for a cell without a view in arrangedSubviewRows.
@interface NUIGridEmptyCell : NUIPlatformView
@end

@implementation NUIGridEmptyCell
@end

// A row or a column.
@interface NUIGridDimension : NSObject
@property (nonatomic, weak) NUIContainerGridView *grid;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) CGFloat length; // instead of the length of its largest view
@property (nonatomic) NSInteger alignment; // vertical in a row, horizontal in a column
@property (nonatomic, readonly) NSArray<NUIPlatformView *> *arrangedSubviews;
@end

EXPORT
@interface NUIContainerGridView : NUIContainerView
@property (nonatomic) NSInteger horizontalAlignment;
@property (nonatomic) NSInteger verticalAlignment;
@property (nonatomic) CGFloat rowSpacing;
@property (nonatomic) CGFloat columnSpacing;
@property (nonatomic, copy) NSArray<NSArray *> *arrangedSubviewRows;
@end

@implementation NUIContainerGridView {
	// Every row has a view for each column, or NSNull where it is too short.
	NSMutableArray<NSMutableArray *> *_cells;
	NSMutableArray<NUIGridDimension *> *_rows, *_columns;
}

- (NUIGridDimension *)_newDimension
{
	NUIGridDimension *dimension = [NUIGridDimension new];
	dimension.grid = self;
	return dimension;
}

- (NSArray<NUIPlatformView *> *)_viewsOfDimension:(NUIGridDimension *)dimension
{
	NSMutableArray *views = [NSMutableArray new];
	NSUInteger row = [_rows indexOfObjectIdenticalTo:dimension], column = [_columns indexOfObjectIdenticalTo:dimension];
	if (row != NSNotFound) [views addObjectsFromArray:_cells[row]];
	else if (column != NSNotFound)
		for (NSArray *cells in _cells) [views addObject:cells[column]];
	[views removeObjectIdenticalTo:NSNull.null];
	return views;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) [self _setUpGrid];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) [self _setUpGrid];
	return self;
}

- (instancetype)initWithArrangedSubviewRows:(NSArray<NSArray *> *)rows
{
	if ((self = [self initWithFrame:CGRectZero])) self.arrangedSubviewRows = rows;
	return self;
}

- (void)_setUpGrid
{
	_cells = [NSMutableArray new];
	_rows = [NSMutableArray new];
	_columns = [NSMutableArray new];
	_rowSpacing = _columnSpacing = 6;
	_horizontalAlignment = _verticalAlignment = NUIAlignmentLeading;
}

SETTER(setHorizontalAlignment, NSInteger, _horizontalAlignment)
SETTER(setVerticalAlignment, NSInteger, _verticalAlignment)
SETTER(setRowSpacing, CGFloat, _rowSpacing)
SETTER(setColumnSpacing, CGFloat, _columnSpacing)

#pragma mark Rows and columns

// QUIRK: on macOS 26.7.3 showing a row shows also its views that were hidden on their own, unless their column is hidden, and a
// view that comes into a hidden row stays visible (run 52027940890 in PROVENANCE.md, tests/src/appsupportui_grid.m).
- (void)_updateHiddenViewsOfDimension:(NUIGridDimension *)dimension
{
	for (NSUInteger row = 0; row < _rows.count; row++)
		for (NSUInteger column = 0; column < _columns.count; column++)
			if ((_rows[row] == dimension || _columns[column] == dimension) && _cells[row][column] != NSNull.null)
				[(NUIPlatformView *)_cells[row][column] setHidden:_rows[row].isHidden || _columns[column].isHidden];
	[self _arrangementDidChange];
}

- (NSInteger)numberOfRows
{
	return _rows.count;
}

- (NSInteger)numberOfColumns
{
	return _columns.count;
}

- (id)rowAtIndex:(NSInteger)index
{
	return _rows[index];
}

- (id)columnAtIndex:(NSInteger)index
{
	return _columns[index];
}

- (NSArray<NSArray *> *)arrangedSubviewRows
{
	NSMutableArray *rows = [NSMutableArray new];
	for (NSArray *cells in _cells) {
		NSMutableArray *row = [NSMutableArray new];
		for (id view in cells) [row addObject:view == NSNull.null ? [NUIGridEmptyCell new] : view];
		[rows addObject:row];
	}
	return rows;
}

- (void)setArrangedSubviewRows:(NSArray<NSArray *> *)rows
{
	self.arrangedSubviews = @[];
	[_cells removeAllObjects];
	[_rows removeAllObjects];
	[_columns removeAllObjects];
	for (NSArray *row in rows) [self addRowWithArrangedSubviews:row];
	[self _arrangementDidChange];
}

- (id)addRowWithArrangedSubviews:(NSArray *)views
{
	return [self insertRowAtIndex:_rows.count withArrangedSubviews:views];
}

- (id)addColumnWithArrangedSubviews:(NSArray *)views
{
	return [self insertColumnAtIndex:_columns.count withArrangedSubviews:views];
}

- (void)_growToRows:(NSUInteger)rows columns:(NSUInteger)columns
{
	while (_columns.count < columns) [_columns addObject:[self _newDimension]];
	while (_rows.count < rows) {
		[_rows addObject:[self _newDimension]];
		[_cells addObject:[NSMutableArray new]];
	}
	for (NSMutableArray *row in _cells)
		while (row.count < _columns.count) [row addObject:NSNull.null];
}

- (id)insertRowAtIndex:(NSInteger)index withArrangedSubviews:(NSArray *)views
{
	NUIGridDimension *row = [self _newDimension];
	[_rows insertObject:row atIndex:index];
	[_cells insertObject:[NSMutableArray new] atIndex:index];
	[self _growToRows:0 columns:views.count];
	for (NSUInteger column = 0; column < views.count; column++) [self _put:views[column] row:index column:column];
	[self _arrangementDidChange];
	return row;
}

- (id)insertColumnAtIndex:(NSInteger)index withArrangedSubviews:(NSArray *)views
{
	NUIGridDimension *column = [self _newDimension];
	[_columns insertObject:column atIndex:index];
	for (NSMutableArray *row in _cells) [row insertObject:NSNull.null atIndex:index];
	[self _growToRows:views.count columns:0];
	for (NSUInteger row = 0; row < views.count; row++) [self _put:views[row] row:row column:index];
	[self _arrangementDidChange];
	return column;
}

- (void)_put:(id)view row:(NSUInteger)row column:(NSUInteger)column
{
	if ([view isKindOfClass:NUIGridEmptyCell.class]) return;
	[self _clearCellOfView:view];
	[self addArrangedSubview:view];
	_cells[row][column] = view;
}

- (void)moveRowAtIndex:(NSInteger)index toIndex:(NSInteger)newIndex
{
	if ((NSUInteger)newIndex >= _rows.count) [NSException raise:NSRangeException format:@"row %ld of %lu", (long)newIndex, (unsigned long)_rows.count];
	id row = _rows[index], cells = _cells[index];
	[_rows removeObjectAtIndex:index];
	[_cells removeObjectAtIndex:index];
	[_rows insertObject:row atIndex:newIndex];
	[_cells insertObject:cells atIndex:newIndex];
	[self _arrangementDidChange];
}

- (void)removeRowAtIndex:(NSInteger)index
{
	NSArray *views = _cells[index];
	[_cells removeObjectAtIndex:index];
	[_rows removeObjectAtIndex:index];
	[self _removeViews:views];
}

- (void)removeColumnAtIndex:(NSInteger)index
{
	NSMutableArray *views = [NSMutableArray new];
	for (NSMutableArray *row in _cells) {
		[views addObject:row[index]];
		[row removeObjectAtIndex:index];
	}
	[_columns removeObjectAtIndex:index];
	[self _removeViews:views];
}

// The views stay subviews, at their place.
- (void)_removeViews:(NSArray *)views
{
	for (id view in views)
		if (view != NSNull.null) [self removeArrangedSubview:view];
	[self _arrangementDidChange];
}

// QUIRK: on macOS 26.7.3 a view keeps its cell after removeArrangedSubview: and removeFromSuperview (runs 52023099842 and
// 52023912294 in PROVENANCE.md, tests/src/appsupportui_grid.m). So only a new cell takes it out of the old one.
- (void)_clearCellOfView:(NUIPlatformView *)view
{
	for (NSMutableArray *row in _cells) {
		NSUInteger column = [row indexOfObjectIdenticalTo:view];
		if (column != NSNotFound) row[column] = NSNull.null;
	}
}

#pragma mark Size and layout

static NSUInteger visibleCount(NSArray<NUIGridDimension *> *dimensions)
{
	NSUInteger count = 0;
	for (NUIGridDimension *dimension in dimensions) count += !dimension.isHidden;
	return count;
}

static CGFloat total(NSArray<NUIGridDimension *> *dimensions, const CGFloat *lengths, CGFloat spacing)
{
	NSUInteger count = visibleCount(dimensions);
	CGFloat sum = count ? spacing * (count - 1) : 0;
	for (NSUInteger i = 0; i < dimensions.count; i++)
		if (!dimensions[i].isHidden) sum += lengths[i];
	return sum;
}

// The size of the largest view of each column and row in SIZE. Hidden rows and columns do not count, but views that are
// hidden alone do.
- (void)_getWidths:(CGFloat *)widths heights:(CGFloat *)heights in:(CGSize)size
{
	memset(widths, 0, _columns.count * sizeof(CGFloat));
	memset(heights, 0, _rows.count * sizeof(CGFloat));
	[self _enumerateCells:^(NUIPlatformView *view, NSUInteger row, NSUInteger column) {
		widths[column] = MAX(widths[column], NUIOwnSize(view).width);
	}];
	for (NSUInteger column = 0; column < _columns.count; column++)
		if (_columns[column].length != NUIContainerViewLengthUseDefault) widths[column] = _columns[column].length;

	CGFloat missing = MIN(size.width - total(_columns, widths, _columnSpacing), 0) / MAX(visibleCount(_columns), 1);
	[self _enumerateCells:^(NUIPlatformView *view, NSUInteger row, NSUInteger column) {
		heights[row] = MAX(heights[row], NUIHeightIn(view, NUIOwnSize(view), CGSizeMake(widths[column] + missing, size.height)));
	}];
	for (NSUInteger row = 0; row < _rows.count; row++)
		if (_rows[row].length != NUIContainerViewLengthUseDefault) heights[row] = _rows[row].length;
}

- (void)_enumerateCells:(void (^)(NUIPlatformView *view, NSUInteger row, NSUInteger column))block
{
	for (NSUInteger row = 0; row < _rows.count; row++)
		for (NSUInteger column = 0; column < _columns.count; column++)
			if (!_rows[row].isHidden && !_columns[column].isHidden && _cells[row][column] != NSNull.null) block(_cells[row][column], row, column);
}

- (CGSize)calculateArrangedSizeFittingSize:(CGSize)size
{
	CGFloat heights[_rows.count + 1], widths[_columns.count + 1];
	[self _getWidths:widths heights:heights in:size];
	return CGSizeMake(total(_columns, widths, _columnSpacing), total(_rows, heights, _rowSpacing));
}

// The alignment of the view comes first, then that of its row or column, then that of the grid.
- (NSInteger)_alignmentOf:(NUIPlatformView *)view inAxis:(NSInteger)axis dimension:(NUIGridDimension *)dimension grid:(NSInteger)grid
{
	NSInteger alignment = [self alignmentForView:view inAxis:axis];
	if (alignment == NUIAlignmentDefault) alignment = dimension.alignment;
	return alignment == NUIAlignmentDefault ? grid : alignment;
}

- (void)layoutArrangedSubviewsInBounds:(CGRect)bounds
{
	NSUInteger visibleRows = visibleCount(_rows), visibleColumns = visibleCount(_columns);
	if (!visibleRows || !visibleColumns) return;

	CGFloat heights[_rows.count], widths[_columns.count];
	[self _getWidths:widths heights:heights in:bounds.size];

	// Every row, and every column, gets the same part of the space that is left or missing.
	CGFloat extraHeight = (bounds.size.height - total(_rows, heights, _rowSpacing)) / visibleRows;
	CGFloat extraWidth = (bounds.size.width - total(_columns, widths, _columnSpacing)) / visibleColumns;
	CGFloat x = bounds.origin.x, y = bounds.origin.y, *widthOf = widths, *heightOf = heights;
	CGFloat xOf[_columns.count], yOf[_rows.count], *left = xOf, *top = yOf;
	for (NSUInteger column = 0; column < _columns.count; column++) {
		if (_columns[column].isHidden) continue;
		widths[column] = MAX(widths[column] + extraWidth, 0);
		xOf[column] = x;
		x += widths[column] + _columnSpacing;
	}
	for (NSUInteger row = 0; row < _rows.count; row++) {
		if (_rows[row].isHidden) continue;
		heights[row] = MAX(heights[row] + extraHeight, 0);
		yOf[row] = y;
		y += heights[row] + _rowSpacing;
	}
	[self _enumerateCells:^(NUIPlatformView *view, NSUInteger row, NSUInteger column) {
		CGSize own = NUIOwnSize(view);
		own.height = NUIHeightIn(view, own, CGSizeMake(widthOf[column], bounds.size.height));
		NSInteger horizontal = [self _alignmentOf:view inAxis:0 dimension:_columns[column] grid:_horizontalAlignment];
		NSInteger vertical = [self _alignmentOf:view inAxis:1 dimension:_rows[row] grid:_verticalAlignment];
		CGRect frame;
		frame.size.width = NUIAlign(horizontal, own.width, widthOf[column], &frame.origin.x);
		frame.size.height = NUIAlign(vertical, own.height, heightOf[row], &frame.origin.y);
		[self _place:view in:CGRectOffset(frame, left[column], top[row])];
	}];
}

@end

@implementation NUIGridDimension

- (instancetype)init
{
	if ((self = [super init])) {
		_length = NUIContainerViewLengthUseDefault;
		_alignment = NUIAlignmentDefault;
	}
	return self;
}

- (NSArray<NUIPlatformView *> *)arrangedSubviews
{
	return [_grid _viewsOfDimension:self];
}

- (void)setHidden:(BOOL)hidden
{
	_hidden = hidden;
	[_grid _updateHiddenViewsOfDimension:self];
}

- (void)setLength:(CGFloat)length
{
	_length = length;
	[_grid _arrangementDidChange];
}

- (void)setAlignment:(NSInteger)alignment
{
	_alignment = alignment;
	[_grid _arrangementDidChange];
}

@end
