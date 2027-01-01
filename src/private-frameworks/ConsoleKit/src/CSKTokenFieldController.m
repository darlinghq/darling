#import <AppKit/AppKit.h>

@interface CSKTokenFieldCell : NSTokenFieldCell
@end

// Our own design choice: the filter field looks like a search field, at its normal height and vertically centred.
@implementation CSKTokenFieldCell

// A search field cell without text draws only the bezel and the magnifying glass.
- (NSSearchFieldCell *)CSK_searchCell
{
	NSSearchFieldCell *cell = [[NSSearchFieldCell alloc] initTextCell:@""];
	cell.bezeled = YES;
	cell.controlSize = self.controlSize;
	cell.enabled = self.enabled;
	return cell;
}

- (NSRect)CSK_bezelRectForBounds:(NSRect)rect
{
	CGFloat height = [self CSK_searchCell].cellSize.height;
	if (NSHeight(rect) > height) {
		rect.origin.y += ceil((NSHeight(rect) - height) / 2);
		rect.size.height = height;
	}
	return rect;
}

// Drawing, editing, selecting and clicking all ask for this rect.
- (NSRect)drawingRectForBounds:(NSRect)rect
{
	return [[self CSK_searchCell] searchTextRectForBounds:[self CSK_bezelRectForBounds:rect]];
}

// The I-beam cursor asks for this one.
- (NSRect)titleRectForBounds:(NSRect)rect
{
	return [self drawingRectForBounds:rect];
}

- (void)drawWithFrame:(NSRect)frame inView:(NSView *)view
{
	self.controlView = view;
	[[self CSK_searchCell] drawWithFrame:[self CSK_bezelRectForBounds:frame] inView:view];
	[self drawInteriorWithFrame:frame inView:view];
}

@end

@interface CSKTokenField : NSTokenField
@end

@implementation CSKTokenField

- (NSRect)focusRingMaskBounds
{
	NSRect mask = [super focusRingMaskBounds];
	if (NSIsEmptyRect(mask) || ![self.cell isKindOfClass:[CSKTokenFieldCell class]])
		return mask;
	return [(CSKTokenFieldCell *)self.cell CSK_bezelRectForBounds:self.bounds];
}

- (void)drawFocusRingMask
{
	if (![self.cell isKindOfClass:[CSKTokenFieldCell class]]) {
		[super drawFocusRingMask];
		return;
	}
	[[NSBezierPath bezierPathWithRoundedRect:self.focusRingMaskBounds xRadius:4 yRadius:4] fill];
}

@end

@interface CSKTokenFieldController : NSObject
@property (strong) NSTokenField *tokenField;
@property (weak) id delegate;
@property BOOL isBasicSearchEnabled;
@property (readonly, copy) NSArray *filters;
- (void)updateSearchWithFilters:(NSArray *)filters;
@end

@implementation CSKTokenFieldController

- (void)updateSearchWithFilters:(NSArray *)filters
{
	_filters = [filters copy];
	self.tokenField.objectValue = _filters;
}

@end
