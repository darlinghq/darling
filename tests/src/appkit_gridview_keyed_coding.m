// CFLAGS: -framework AppKit -framework Foundation
// Contract test for NSGridView's NSCoding conformance and documented grid state.
#import <AppKit/NSGridView.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSData.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSKeyedUnarchiver.h>
#include <stdio.h>

static int failures;

static void verifyCondition(BOOL condition, const char *description)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", description);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		NSView *a = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
		NSView *b = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 20, 10)] autorelease];
		NSView *c = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 10, 20)] autorelease];
		NSView *d = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 20, 20)] autorelease];
		NSGridView *grid = [NSGridView gridViewWithViews:@[@[a, b], @[c, d]]];
		grid.rowSpacing = 11;
		grid.columnSpacing = 13;
		grid.xPlacement = NSGridCellPlacementCenter;
		grid.yPlacement = NSGridCellPlacementFill;
		grid.rowAlignment = NSGridRowAlignmentFirstBaseline;
		[grid rowAtIndex:0].height = 31;
		[grid rowAtIndex:0].topPadding = 3;
		[grid rowAtIndex:0].bottomPadding = 4;
		[grid rowAtIndex:0].hidden = YES;
		[grid rowAtIndex:0].yPlacement = NSGridCellPlacementTop;
		[grid rowAtIndex:0].rowAlignment = NSGridRowAlignmentLastBaseline;
		[grid columnAtIndex:1].width = 42;
		[grid columnAtIndex:1].leadingPadding = 5;
		[grid columnAtIndex:1].trailingPadding = 6;
		[grid columnAtIndex:1].hidden = YES;
		[grid columnAtIndex:1].xPlacement = NSGridCellPlacementLeading;
		[grid cellAtColumnIndex:1 rowIndex:0].xPlacement = NSGridCellPlacementTrailing;
		[grid cellAtColumnIndex:1 rowIndex:0].yPlacement = NSGridCellPlacementBottom;
		[grid cellAtColumnIndex:1 rowIndex:0].customPlacementConstraints = @[];

		NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:grid];
		NSGridView *restored = archive ? [NSKeyedUnarchiver unarchiveObjectWithData:archive] : nil;
		verifyCondition(restored != nil, "grid can be keyed archived and decoded");
		if (restored != nil) {
			verifyCondition(restored.numberOfRows == 2 && restored.numberOfColumns == 2,
				"row and column counts survive round trip");
			verifyCondition(restored.rowSpacing == 11 && restored.columnSpacing == 13,
				"grid spacing survives round trip");
			verifyCondition(restored.xPlacement == NSGridCellPlacementCenter &&
				restored.yPlacement == NSGridCellPlacementFill &&
				restored.rowAlignment == NSGridRowAlignmentFirstBaseline,
				"grid placement and alignment survive round trip");
			NSGridRow *row = [restored rowAtIndex:0];
			NSGridColumn *column = [restored columnAtIndex:1];
			NSGridCell *cell = [restored cellAtColumnIndex:1 rowIndex:0];
			verifyCondition(row.gridView == restored && column.gridView == restored,
				"decoded rows and columns refer to their grid");
			verifyCondition(row.height == 31 && row.topPadding == 3 && row.bottomPadding == 4 && row.isHidden,
				"row sizing and visibility survive round trip");
			verifyCondition(row.yPlacement == NSGridCellPlacementTop &&
				row.rowAlignment == NSGridRowAlignmentLastBaseline,
				"row placement and alignment survive round trip");
			verifyCondition(column.width == 42 && column.leadingPadding == 5 &&
				column.trailingPadding == 6 && column.isHidden,
				"column sizing and visibility survive round trip");
			verifyCondition(column.xPlacement == NSGridCellPlacementLeading,
				"column placement survives round trip");
			verifyCondition(cell.row == row && cell.column == column && cell.contentView != nil,
				"decoded cell keeps its row, column, and content view");
			verifyCondition(cell.xPlacement == NSGridCellPlacementTrailing &&
				cell.yPlacement == NSGridCellPlacementBottom &&
				cell.customPlacementConstraints != nil &&
				cell.customPlacementConstraints.count == 0,
				"cell placement and constraints survive round trip");
		}
	}
	if (!failures)
		puts("PASS");
	return failures ? 1 : 0;
}
