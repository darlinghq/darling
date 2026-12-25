#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Source : NSObject <UITableViewDataSource, UITableViewDelegate> {
@public
    NSMutableArray *rows;
    int selected;
}
@end

@implementation Source
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s { return rows.count; }
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p
{
    UITableViewCell *cell = [t dequeueReusableCellWithIdentifier:@"c" forIndexPath:p];
    cell.textLabel.text = rows[p.row];
    return cell;
}
- (NSString *)tableView:(UITableView *)t titleForHeaderInSection:(NSInteger)s { return @"header"; }
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p { selected++; }
@end

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        Source *source = [[Source alloc] init];
        source->rows = [NSMutableArray array];
        for (int i = 0; i < 100; i++)
            [source->rows addObject:[NSString stringWithFormat:@"row %d", i]];
        UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 200, 300) style:UITableViewStylePlain];
        [table registerClass:[UITableViewCell class] forCellReuseIdentifier:@"c"];
        table.rowHeight = 30;
        table.dataSource = source;
        table.delegate = source;
        [table layoutIfNeeded];

        CHECK(table.numberOfSections == 1 && [table numberOfRowsInSection:0] == 100);
        CGRect header = [table rectForHeaderInSection:0];
        CHECK(header.size.height > 0);
        CGRect third = [table rectForRowAtIndexPath:[NSIndexPath indexPathForRow:2 inSection:0]];
        CHECK(third.origin.y == header.size.height + 60 && third.size.height == 30);
        CHECK(table.contentSize.height == header.size.height + 3000);
        CHECK([table indexPathForRowAtPoint:CGPointMake(10, header.size.height + 65)].row == 2);
        // Only rows on screen have cells.
        CHECK(table.visibleCells.count > 5 && table.visibleCells.count < 15);
        CHECK([table cellForRowAtIndexPath:[NSIndexPath indexPathForRow:50 inSection:0]] == nil);

        [table scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:50 inSection:0]
                     atScrollPosition:UITableViewScrollPositionTop animated:NO];
        [table layoutIfNeeded];
        CHECK([[table cellForRowAtIndexPath:[NSIndexPath indexPathForRow:50 inSection:0]] reuseIdentifier] != nil);

        // Programmatic selection is silent, and moves with deletions before it.
        [table selectRowAtIndexPath:[NSIndexPath indexPathForRow:50 inSection:0] animated:NO
                     scrollPosition:UITableViewScrollPositionNone];
        CHECK(source->selected == 0);
        [source->rows removeObjectAtIndex:0];
        [table deleteRowsAtIndexPaths:@[ [NSIndexPath indexPathForRow:0 inSection:0] ]
                     withRowAnimation:UITableViewRowAnimationNone];
        CHECK(table.indexPathForSelectedRow.row == 49 && [table numberOfRowsInSection:0] == 99);

        // An update the data source does not agree with raises.
        BOOL raised = NO;
        @try {
            [table insertRowsAtIndexPaths:@[ [NSIndexPath indexPathForRow:0 inSection:0] ]
                         withRowAnimation:UITableViewRowAnimationNone];
        } @catch (NSException *exception) {
            raised = [exception.name isEqualToString:NSInternalInconsistencyException];
        }
        CHECK(raised);

        // Automatic row height asks the cell.
        UITableView *automatic = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 200, 300)];
        CHECK(automatic.rowHeight == UITableViewAutomaticDimension);
        CHECK(automatic.alwaysBounceVertical && automatic.separatorInset.left == 0);
        [automatic registerClass:[UITableViewCell class] forCellReuseIdentifier:@"c"];
        automatic.dataSource = source;
        [automatic layoutIfNeeded];
        CHECK([automatic rectForRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0]].size.height >= 44);
        puts("PASS UITableView");
    }
    return 0;
}
