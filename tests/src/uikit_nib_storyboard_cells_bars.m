// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Cells registered from a nib (registerNib: on UITableView and
 * UICollectionView, tests/uikit-nib-fixtures/Cells.nib), and the bars, bar
 * items, gesture recognizers and window of Bars.nib.  Needs a display.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

@interface NibTableCell : UITableViewCell
@property (nonatomic, weak) UILabel *titleLabel;
@property (nonatomic) BOOL awoken;
@end
@implementation NibTableCell
- (void)awakeFromNib { [super awakeFromNib]; self.awoken = YES; }
@end

@interface NibCollectionCell : UICollectionViewCell
@property (nonatomic, weak) UILabel *titleLabel;
@end
@implementation NibCollectionCell
@end

@interface NibBarsOwner : NSObject <UIPickerViewDataSource, UIPickerViewDelegate, UIGestureRecognizerDelegate>
@property (nonatomic, strong) UIView *view;
@property (nonatomic, weak) UINavigationBar *navigationBar;
@property (nonatomic, weak) UIToolbar *toolbar;
@property (nonatomic, weak) UITabBar *tabBar;
@property (nonatomic, weak) UISearchBar *searchBar;
@property (nonatomic, strong) UIWindow *window;
@property (nonatomic, weak) UIPickerView *picker;
@end
@implementation NibBarsOwner
- (IBAction)cancel:(id)sender {}
- (IBAction)trash:(id)sender {}
- (IBAction)pan:(id)sender {}
- (NSInteger)numberOfComponentsInPickerView:(UIPickerView *)pickerView { return 1; }
- (NSInteger)pickerView:(UIPickerView *)pickerView numberOfRowsInComponent:(NSInteger)component { return 3; }
@end

static int CheckCells(NSString *dir)
{
    UINib *nib = [UINib nibWithNibName:@"Cells" bundle:[NSBundle bundleWithPath:dir]];
    UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 300, 400) style:UITableViewStylePlain];
    [table registerNib:nib forCellReuseIdentifier:@"NibCell"];
    NibTableCell *cell = (NibTableCell *)[table dequeueReusableCellWithIdentifier:@"NibCell"];
    CHECK([cell isKindOfClass:[NibTableCell class]] && cell.awoken);
    CHECK([cell.reuseIdentifier isEqual:@"NibCell"]);
    CHECK(cell.accessoryType == UITableViewCellAccessoryDisclosureIndicator);
    CHECK(cell.selectionStyle == UITableViewCellSelectionStyleNone);
    CHECK(cell.indentationLevel == 2 && cell.indentationWidth == 12);
    CHECK(cell.titleLabel != nil && [cell.titleLabel isDescendantOfView:cell.contentView]);
    CHECK(cell.contentView.superview == cell);
    /* Each dequeue without a cell to reuse instantiates the nib again. */
    NibTableCell *second = (NibTableCell *)[table dequeueReusableCellWithIdentifier:@"NibCell"];
    CHECK(second != cell && second.titleLabel != cell.titleLabel);

    /* A class registered afterwards replaces the nib. */
    [table registerClass:[UITableViewCell class] forCellReuseIdentifier:@"NibCell"];
    CHECK([[table dequeueReusableCellWithIdentifier:@"NibCell"] class] == [UITableViewCell class]);

    UICollectionViewFlowLayout *layout = [[UICollectionViewFlowLayout alloc] init];
    layout.itemSize = CGSizeMake(50, 50);
    UICollectionView *collection = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 300, 300) collectionViewLayout:layout];
    [collection registerNib:nib forCellWithReuseIdentifier:@"NibItem"];
    NibCollectionCell *item = (NibCollectionCell *)[collection dequeueReusableCellWithReuseIdentifier:@"NibItem"
                                                                                       forIndexPath:[NSIndexPath indexPathForItem:0 inSection:0]];
    CHECK([item isKindOfClass:[NibCollectionCell class]] && [item.reuseIdentifier isEqual:@"NibItem"]);
    CHECK(item.titleLabel != nil && [item.titleLabel isDescendantOfView:item.contentView]);
    return 0;
}

static int CheckBars(NSString *dir)
{
    NibBarsOwner *owner = [[NibBarsOwner alloc] init];
    NSArray *top = [[UINib nibWithNibName:@"Bars" bundle:[NSBundle bundleWithPath:dir]] instantiateWithOwner:owner options:nil];
    CHECK([top containsObject:owner.view] && [top containsObject:owner.window]);

    UINavigationBar *bar = owner.navigationBar;
    /* ibtool writes no key for the bar's prefersLargeTitles in the Mac Catalyst nib, so only translucency is read. */
    CHECK(!bar.translucent);
    UINavigationItem *item = bar.topItem;
    CHECK([item.title isEqual:@"Nav title"] && [item.backBarButtonItem.title isEqual:@"Go back"]);
    CHECK(item.leftBarButtonItem.target == owner && item.leftBarButtonItem.action == @selector(cancel:));
    CHECK([item.rightBarButtonItem.title isEqual:@"Save"] && item.rightBarButtonItem.style == UIBarButtonItemStyleDone);

    NSArray *items = owner.toolbar.items;
    CHECK([items count] == 3);
    UIBarButtonItem *first = items[0], *disabled = items[2];
    CHECK([first.title isEqual:@"Item"] && first.width == 42 && first.image != nil && first.enabled);
    CHECK(first.target == owner && first.action == @selector(trash:));
    CHECK(!disabled.enabled && disabled.tag == 3);

    CHECK([owner.tabBar.items count] == 2);
    UITabBarItem *tab = owner.tabBar.items[0];
    CHECK([tab.title isEqual:@"First"] && tab.tag == 1 && tab.image != nil);
    CHECK(owner.tabBar.items[1].tag == 2);

    UISearchBar *search = owner.searchBar;
    CHECK([search.text isEqual:@"query"] && [search.placeholder isEqual:@"Search"] && [search.prompt isEqual:@"Find"]);
    CHECK(search.showsCancelButton && search.searchBarStyle == UISearchBarStyleMinimal);

    CHECK(owner.picker.dataSource == owner && owner.picker.delegate == owner);
    /* The compiled nib holds no bounds for the window (ibtool drops the 400 x 300 of the source), so it keeps the size a
     * new window gets; it stays hidden. */
    CHECK(!CGRectIsEmpty(owner.window.frame) && owner.window.hidden);

    UIVisualEffectView *effect = nil;
    for (UIView *view in owner.view.subviews)
        if ([view isKindOfClass:[UIVisualEffectView class]])
            effect = (UIVisualEffectView *)view;
    CHECK([effect.effect isKindOfClass:[UIBlurEffect class]] && effect.contentView.superview == effect);

    UIPanGestureRecognizer *pan = nil;
    UISwipeGestureRecognizer *swipe = nil;
    UIPinchGestureRecognizer *pinch = nil;
    UIRotationGestureRecognizer *rotation = nil;
    UILongPressGestureRecognizer *press = nil;
    UIScreenEdgePanGestureRecognizer *edge = nil;
    for (UIGestureRecognizer *g in owner.view.gestureRecognizers) {
        if ([g isKindOfClass:[UIScreenEdgePanGestureRecognizer class]]) edge = (id)g;
        else if ([g isKindOfClass:[UIPanGestureRecognizer class]]) pan = (id)g;
        else if ([g isKindOfClass:[UISwipeGestureRecognizer class]]) swipe = (id)g;
        else if ([g isKindOfClass:[UIPinchGestureRecognizer class]]) pinch = (id)g;
        else if ([g isKindOfClass:[UIRotationGestureRecognizer class]]) rotation = (id)g;
        else if ([g isKindOfClass:[UILongPressGestureRecognizer class]]) press = (id)g;
    }
    CHECK([owner.view.gestureRecognizers count] == 6);
    CHECK(!pan.cancelsTouchesInView && pan.minimumNumberOfTouches == 2 && pan.delegate == owner);
    CHECK(swipe.direction == UISwipeGestureRecognizerDirectionLeft && swipe.numberOfTouchesRequired == 2);
    CHECK(pinch.delaysTouchesBegan && !rotation.enabled);
    CHECK(press.allowableMovement == 20 && press.minimumPressDuration == 1.5);
    CHECK(edge.edges == UIRectEdgeLeft);
    return 0;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        NSString *dir = argc > 1 ? @(argv[1]) : @"tests/uikit-nib-fixtures";
        int failed = CheckCells(dir);
        if (!failed)
            failed = CheckBars(dir);
        if (failed)
            return failed;
        puts("PASS UIKit nib loading: registered cell nibs, bars, bar items, gesture recognizers");
    }
    return 0;
}
