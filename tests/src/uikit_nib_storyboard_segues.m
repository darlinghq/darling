// ARGS: tests/uikit-nib-fixtures
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UIStoryboard and segues with tests/uikit-nib-fixtures/Main.storyboardc and
 * Containers.storyboardc (ibtool output, see the README there): the initial
 * controller and its relationship children, view nibs and prototype cells,
 * show, present modally, popover, custom, embed and unwind segues,
 * shouldPerformSegueWithIdentifier:sender: for triggered segues only,
 * creator blocks, storyboard references, tab bar and split view controllers.
 * Needs a display.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static NSMutableArray *sEvents;

@interface NibTableCell : UITableViewCell
@property (nonatomic, weak) UILabel *titleLabel;
@end
@implementation NibTableCell
@end

@interface MasterViewController : UITableViewController
@property (nonatomic) BOOL allowSegues;
@property (nonatomic, strong) UIStoryboardSegue *lastSegue;
@property (nonatomic, strong) id lastSender;
@end
@implementation MasterViewController
- (IBAction)addItem:(id)sender { [sEvents addObject:@"add"]; }
- (BOOL)shouldPerformSegueWithIdentifier:(NSString *)identifier sender:(id)sender
{
    [sEvents addObject:[@"should:" stringByAppendingString:identifier]];
    return self.allowSegues;
}
- (void)prepareForSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
    [sEvents addObject:[@"prepare:" stringByAppendingString:segue.identifier ?: @"(none)"]];
    self.lastSegue = segue;
    self.lastSender = sender;
}
- (IBAction)unwindToMaster:(UIStoryboardSegue *)segue
{
    [sEvents addObject:@"unwound"];
    self.lastSegue = segue;
}
- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section { return 0; }
@end

@interface DetailViewController : UIViewController
@property (nonatomic, weak) UILabel *detailLabel;
@property (nonatomic) BOOL madeByCreator;
@end
@implementation DetailViewController
- (void)prepareForSegue:(UIStoryboardSegue *)segue sender:(id)sender
{
    [sEvents addObject:[@"detail-prepare:" stringByAppendingString:segue.identifier ?: @"(none)"]];
}
@end

@interface ContainerViewController : UIViewController
@property (nonatomic, strong) UIStoryboardSegue *embedSegue;
@end
@implementation ContainerViewController
- (void)prepareForSegue:(UIStoryboardSegue *)segue sender:(id)sender { self.embedSegue = segue; }
@end

@interface ChildViewController : UIViewController
@end
@implementation ChildViewController
@end

@interface GridViewController : UICollectionViewController
@end
@implementation GridViewController
- (NSInteger)collectionView:(UICollectionView *)collectionView numberOfItemsInSection:(NSInteger)section { return 0; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)collectionView cellForItemAtIndexPath:(NSIndexPath *)indexPath
{
    return [collectionView dequeueReusableCellWithReuseIdentifier:@"GridCell" forIndexPath:indexPath];
}
@end

@interface NibCustomSegue : UIStoryboardSegue
@end
@implementation NibCustomSegue
- (void)perform { [sEvents addObject:@"custom-perform"]; }
@end

static UIButton *FindButton(UIView *view)
{
    if ([view isKindOfClass:[UIButton class]])
        return (UIButton *)view;
    for (UIView *subview in view.subviews) {
        UIButton *found = FindButton(subview);
        if (found != nil)
            return found;
    }
    return nil;
}

static BOOL Raises(void (^block)(void), NSString *name)
{
    @try {
        block();
    } @catch (NSException *exception) {
        return name == nil || [[exception name] isEqual:name];
    }
    return NO;
}

static int CheckMain(NSBundle *bundle, UIWindow *window)
{
    UIStoryboard *storyboard = [UIStoryboard storyboardWithName:@"Main" bundle:bundle];
    CHECK(storyboard != nil);
    CHECK(Raises(^{ [UIStoryboard storyboardWithName:@"NoSuchStoryboard" bundle:bundle]; }, NSInvalidArgumentException));
    CHECK(Raises(^{ [storyboard instantiateViewControllerWithIdentifier:@"NoSuchScene"]; }, NSInvalidArgumentException));

    /* The initial controller, with its root controller related to it. */
    UINavigationController *nav = [storyboard instantiateInitialViewController];
    CHECK([nav isKindOfClass:[UINavigationController class]] && nav.storyboard == storyboard);
    MasterViewController *master = (MasterViewController *)nav.topViewController;
    CHECK([master isKindOfClass:[MasterViewController class]] && master.storyboard == storyboard);
    CHECK([nav.viewControllers count] == 1 && master.navigationController == nav);
    CHECK([master.title isEqual:@"Master"] && !master.clearsSelectionOnViewWillAppear);
    CHECK([master.navigationItem.title isEqual:@"Items"] && [master.navigationItem.prompt isEqual:@"Prompt text"]);
    UIBarButtonItem *present = master.navigationItem.leftBarButtonItem;
    CHECK([present.title isEqual:@"Present"]);
    NSArray *right = master.navigationItem.rightBarButtonItems;
    CHECK([right count] == 2);
    UIBarButtonItem *add = right[0], *pop = right[1];
    CHECK(add.target == master && add.action == @selector(addItem:));
    CHECK([pop.title isEqual:@"Pop"] && pop.style == UIBarButtonItemStyleDone);

    window.rootViewController = nav;
    [window makeKeyAndVisible];
    Spin(0.3);

    /* The view nib of the scene and its prototype cells. */
    UITableView *table = master.tableView;
    CHECK([table isKindOfClass:[UITableView class]] && table.style == UITableViewStyleInsetGrouped);
    CHECK(table.dataSource == master && table.delegate == master);
    UITableViewCell *basic = [table dequeueReusableCellWithIdentifier:@"Basic"];
    CHECK(basic != nil && basic.textLabel != nil && basic.accessoryType == UITableViewCellAccessoryDisclosureIndicator);
    NibTableCell *custom = (NibTableCell *)[table dequeueReusableCellWithIdentifier:@"Custom"];
    CHECK([custom isKindOfClass:[NibTableCell class]] && custom.titleLabel != nil);

    /* performSegueWithIdentifier: does not ask shouldPerform. */
    sEvents = [NSMutableArray array];
    [master performSegueWithIdentifier:@"showDetail" sender:@"me"];
    Spin(0.5);
    CHECK([sEvents isEqualToArray:@[ @"prepare:showDetail" ]]);
    CHECK([master.lastSender isEqual:@"me"] && master.lastSegue.sourceViewController == master);
    DetailViewController *detail = (DetailViewController *)master.lastSegue.destinationViewController;
    CHECK([detail isKindOfClass:[DetailViewController class]] && detail.storyboard == storyboard);
    CHECK(nav.topViewController == detail && [detail.navigationItem.title isEqual:@"Detail item"]);
    CHECK(detail.detailLabel != nil && [detail.detailLabel isDescendantOfView:detail.view]);
    CHECK(Raises(^{ [master performSegueWithIdentifier:@"noSuchSegue" sender:nil]; }, NSInvalidArgumentException));

    /* The unwind segue of the detail's button: the destination is found by
     * the unwind search, the source prepares, the destination's action runs,
     * the navigation controller pops. */
    sEvents = [NSMutableArray array];
    UIButton *back = FindButton(detail.view);
    CHECK(back != nil);
    [back sendActionsForControlEvents:UIControlEventTouchUpInside];
    Spin(0.5);
    CHECK([sEvents isEqualToArray:@[ @"detail-prepare:unwindBack", @"unwound" ]]);
    CHECK(master.lastSegue.sourceViewController == detail && master.lastSegue.destinationViewController == master);
    CHECK(nav.topViewController == master);

    /* A triggered segue asks shouldPerform first. */
    sEvents = [NSMutableArray array];
    master.allowSegues = NO;
    ((void (*)(id, SEL, id))[present.target methodForSelector:present.action])(present.target, present.action, present);
    CHECK([sEvents isEqualToArray:@[ @"should:present" ]] && master.presentedViewController == nil);
    master.allowSegues = YES;
    sEvents = [NSMutableArray array];
    ((void (*)(id, SEL, id))[present.target methodForSelector:present.action])(present.target, present.action, present);
    Spin(0.5);
    CHECK([sEvents isEqualToArray:@[ @"should:present", @"prepare:present" ]]);
    UIViewController *modal = master.presentedViewController ?: nav.presentedViewController;
    CHECK(modal != nil && modal == master.lastSegue.destinationViewController);
    CHECK(modal.modalPresentationStyle == UIModalPresentationFormSheet);
    CHECK(modal.modalTransitionStyle == UIModalTransitionStyleCrossDissolve);
    [modal dismissViewControllerAnimated:NO completion:nil];
    Spin(0.3);

    /* Popover anchored to its bar button item. */
    [master performSegueWithIdentifier:@"popover" sender:pop];
    Spin(0.5);
    UIViewController *popover = master.lastSegue.destinationViewController;
    CHECK(popover.modalPresentationStyle == UIModalPresentationPopover);
    CHECK(popover.popoverPresentationController.barButtonItem == pop);
    [popover dismissViewControllerAnimated:NO completion:nil];
    Spin(0.3);

    /* A custom segue class performs itself. */
    sEvents = [NSMutableArray array];
    [master performSegueWithIdentifier:@"custom" sender:nil];
    CHECK([master.lastSegue isKindOfClass:[NibCustomSegue class]]);
    CHECK([sEvents isEqualToArray:@[ @"prepare:custom", @"custom-perform" ]]);

    /* Embed: the child is added when the container loads its view. */
    ContainerViewController *container = [storyboard instantiateViewControllerWithIdentifier:@"Container"];
    CHECK([container isKindOfClass:[ContainerViewController class]] && [container.childViewControllers count] == 0);
    [container loadViewIfNeeded];
    CHECK([container.childViewControllers count] == 1);
    ChildViewController *child = container.childViewControllers[0];
    CHECK([child isKindOfClass:[ChildViewController class]] && child.parentViewController == container);
    CHECK([container.embedSegue.identifier isEqual:@"embedChild"] && container.embedSegue.destinationViewController == child);
    CHECK(child.view.superview != nil && child.view.superview != container.view &&
          [child.view.superview isDescendantOfView:container.view]);

    /* A creator block makes the scene's controller. */
    __block NSUInteger calls = 0;
    DetailViewController *created = [storyboard instantiateViewControllerWithIdentifier:@"Detail"
                                                                                creator:^UIViewController *(NSCoder *coder) {
        calls++;
        DetailViewController *c = [[DetailViewController alloc] initWithCoder:coder];
        c.madeByCreator = YES;
        return c;
    }];
    CHECK(calls == 1 && [created isKindOfClass:[DetailViewController class]] && created.madeByCreator);
    CHECK(created.storyboard == storyboard && [created.title isEqual:@"Detail"]);
    /* A nil from the block means the storyboard makes it. */
    DetailViewController *plain = [storyboard instantiateViewControllerWithIdentifier:@"Detail"
                                                                              creator:^UIViewController *(NSCoder *coder) { return nil; }];
    CHECK([plain isKindOfClass:[DetailViewController class]] && !plain.madeByCreator);
    return 0;
}

static int CheckContainers(NSBundle *bundle)
{
    UIStoryboard *storyboard = [UIStoryboard storyboardWithName:@"Containers" bundle:bundle];
    UITabBarController *tabs = [storyboard instantiateInitialViewController];
    CHECK([tabs isKindOfClass:[UITabBarController class]]);
    CHECK([tabs.viewControllers count] == 3);

    GridViewController *grid = tabs.viewControllers[0];
    CHECK([grid isKindOfClass:[GridViewController class]]);
    CHECK([grid.tabBarItem.title isEqual:@"Grid"] && grid.tabBarItem.tag == 1);
    UICollectionView *collection = grid.collectionView;
    CHECK([collection.collectionViewLayout isKindOfClass:[UICollectionViewFlowLayout class]]);
    UICollectionViewCell *cell = [collection dequeueReusableCellWithReuseIdentifier:@"GridCell"
                                                                       forIndexPath:[NSIndexPath indexPathForItem:0 inSection:0]];
    CHECK([cell.reuseIdentifier isEqual:@"GridCell"]);

    UISplitViewController *split = tabs.viewControllers[1];
    CHECK([split isKindOfClass:[UISplitViewController class]] && [split.viewControllers count] == 2);
    CHECK([split.viewControllers[0].title isEqual:@"Side"] && [split.viewControllers[1].title isEqual:@"Main"]);

    /* The storyboard reference: the Detail scene of Main. */
    UIViewController *referenced = tabs.viewControllers[2];
    CHECK([referenced isKindOfClass:[DetailViewController class]]);
    CHECK([referenced.storyboard isKindOfClass:[UIStoryboard class]] && referenced.storyboard != storyboard);

    UIViewController *launch = [[UIStoryboard storyboardWithName:@"Launch" bundle:bundle] instantiateInitialViewController];
    CHECK(launch != nil && launch.view != nil);
    return 0;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        NSString *dir = argc > 1 ? @(argv[1]) : @"tests/uikit-nib-fixtures";
        NSBundle *bundle = [NSBundle bundleWithPath:dir];
        id none = nil;
        UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:none connectionOptions:none];
        UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 600)];
        window.windowScene = scene;
        int failed = CheckMain(bundle, window);
        if (!failed)
            failed = CheckContainers(bundle);
        if (failed)
            return failed;
        puts("PASS UIKit storyboards: scenes, view nibs, prototype cells, segues, unwinding, references");
    }
    return 0;
}
