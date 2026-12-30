// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A storyboard table view controller with static cells (ibtool output for
 * src/Static.storyboard, see tests/uikit-nib-fixtures/README.md): the
 * archived sections, rows, header and footer titles and row heights back the
 * table, the controller's outlets are connected to cell subviews, a subclass
 * can call super, and the navigation item and toolbar items are decoded.
 * Needs a display.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface StaticTableController : UITableViewController
@property (nonatomic, weak) UILabel *nameLabel;
@property (nonatomic, weak) UISwitch *flag;
@end
@implementation StaticTableController
- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section
{
    return [super tableView:tableView numberOfRowsInSection:section];
}
@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        CHECK(argc > 1);
        NSString *path = [[[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Static.storyboardc"]
            stringByStandardizingPath];
        NSString *bundlePath = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
        NSString *lproj = [bundlePath stringByAppendingPathComponent:@"Base.lproj"];
        CHECK([[NSFileManager defaultManager] createDirectoryAtPath:lproj withIntermediateDirectories:YES attributes:nil error:NULL]);
        CHECK([[NSFileManager defaultManager] copyItemAtPath:path
            toPath:[lproj stringByAppendingPathComponent:@"Static.storyboardc"] error:NULL]);
        UIStoryboard *storyboard = [UIStoryboard storyboardWithName:@"Static" bundle:[NSBundle bundleWithPath:bundlePath]];
        UINavigationController *nav = [storyboard instantiateInitialViewController];
        CHECK([nav isKindOfClass:[UINavigationController class]]);
        StaticTableController *table = (StaticTableController *)[[nav viewControllers] firstObject];
        CHECK([table isKindOfClass:[StaticTableController class]]);
        [table loadViewIfNeeded];
        CHECK(table.nameLabel != nil && [table.nameLabel.text isEqualToString:@"Value"]);
        CHECK(table.flag != nil);
        UITableView *view = table.tableView;
        CHECK(view.style == UITableViewStyleGrouped);
        CHECK(view.dataSource == table && view.delegate == table);
        CHECK([view numberOfSections] == 2);
        CHECK([view numberOfRowsInSection:0] == 2);
        CHECK([view numberOfRowsInSection:1] == 1);
        CHECK([table numberOfSectionsInTableView:view] == 2);
        CHECK([[table tableView:view titleForHeaderInSection:0] isEqualToString:@"General"]);
        CHECK([[table tableView:view titleForFooterInSection:0] isEqualToString:@"Footer one"]);
        CHECK([[table tableView:view titleForHeaderInSection:1] isEqualToString:@"More"]);
        /* What a subclass gets from super in a static table. */
        CHECK([table respondsToSelector:@selector(tableView:viewForHeaderInSection:)]);
        CHECK([table tableView:view viewForHeaderInSection:0] == nil);
        CHECK([table tableView:view heightForHeaderInSection:0] == UITableViewAutomaticDimension);
        CHECK([table tableView:view heightForFooterInSection:1] == UITableViewAutomaticDimension);
        NSIndexPath *first = [NSIndexPath indexPathForRow:0 inSection:0];
        NSIndexPath *second = [NSIndexPath indexPathForRow:1 inSection:0];
        NSIndexPath *third = [NSIndexPath indexPathForRow:0 inSection:1];
        UITableViewCell *cell = [table tableView:view cellForRowAtIndexPath:first];
        CHECK([cell.textLabel.text isEqualToString:@"Name"]);
        CHECK(cell.detailTextLabel == table.nameLabel);
        CHECK([table tableView:view cellForRowAtIndexPath:first] == cell);
        CHECK([table tableView:view heightForRowAtIndexPath:second] == 60);
        CHECK([table tableView:view cellForRowAtIndexPath:third].accessoryType == UITableViewCellAccessoryDisclosureIndicator);
        [view reloadData];
        [view layoutIfNeeded];
        CHECK([view cellForRowAtIndexPath:first] == cell);
        CHECK(CGRectGetHeight([view rectForRowAtIndexPath:second]) == 60);
        CHECK(table.flag.superview.superview == [view cellForRowAtIndexPath:second]);

        CHECK([table.navigationItem.title isEqualToString:@"Settings"]);
        CHECK([table.navigationItem.prompt isEqualToString:@"Prompt"]);
        CHECK(table.navigationItem.largeTitleDisplayMode == UINavigationItemLargeTitleDisplayModeAlways);
        CHECK(table.navigationItem.rightBarButtonItems.count == 2);
        CHECK(table.toolbarItems.count == 3);
        CHECK([table.toolbarItems[2].title isEqualToString:@"Done"]);
        CHECK(table.toolbarItems[2].style == UIBarButtonItemStyleDone);
        CHECK(nav.navigationBar.prefersLargeTitles);
        [[NSFileManager defaultManager] removeItemAtPath:bundlePath error:NULL];
        printf("PASS\n");
        return 0;
    }
}
