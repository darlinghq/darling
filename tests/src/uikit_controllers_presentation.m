/* Modal presentation and UIAlertController, from the documented contracts:
 * the presented/presenting relations, the view appearance and presentation
 * controller callbacks, completion handlers, and dismissal of a chain.  Needs
 * a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static NSMutableArray *events;

@interface Probe : UIViewController
@property (copy) NSString *name;
@end
@implementation Probe
- (void)viewWillAppear:(BOOL)a { [events addObject:[_name stringByAppendingString:@" willAppear"]]; }
- (void)viewDidAppear:(BOOL)a { [events addObject:[_name stringByAppendingString:@" didAppear"]]; }
- (void)viewWillDisappear:(BOOL)a { [events addObject:[_name stringByAppendingString:@" willDisappear"]]; }
- (void)viewDidDisappear:(BOOL)a { [events addObject:[_name stringByAppendingString:@" didDisappear"]]; }
@end

static Probe *Make(NSString *name)
{
    Probe *p = [[Probe alloc] init];
    p.name = name;
    return p;
}

static void Spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

int main(void)
{
    @autoreleasepool {
        events = [NSMutableArray array];
        UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
        UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 600, 500)];
        window.windowScene = scene;
        Probe *root = Make(@"root");
        window.rootViewController = root;
        [window makeKeyAndVisible];
        Spin(0.3);

        Probe *a = Make(@"a");
        /* As under Mac Catalyst on macOS 27.3; an iOS program can have a page sheet. */
        CHECK(a.modalPresentationStyle == UIModalPresentationFormSheet);
        a.modalPresentationStyle = UIModalPresentationFullScreen;
        __block int done = 0;
        [events removeAllObjects];
        [root presentViewController:a animated:YES completion:^{ done++; }];
        CHECK(root.presentedViewController == a && a.presentingViewController == root);
        CHECK(a.isBeingPresented && done == 0 && a.transitionCoordinator != nil);
        Spin(1);
        CHECK(done == 1 && !a.isBeingPresented && a.view.window == window && root.view.window == nil);
        CHECK([events containsObject:@"a didAppear"] && [events containsObject:@"root didDisappear"]);

        // A second presentation from a presenting controller is refused.
        [root presentViewController:Make(@"x") animated:NO completion:nil];
        CHECK(root.presentedViewController == a);

        Probe *b = Make(@"b");
        b.modalPresentationStyle = UIModalPresentationFormSheet;
        b.preferredContentSize = CGSizeMake(200, 100);
        [a presentViewController:b animated:NO completion:nil];
        Spin(0.1);
        CHECK(a.presentedViewController == b && a.view.window == window);
        CHECK(b.view.frame.size.width == 200 && b.view.frame.size.height == 100);
        CHECK(b.presentationController.presentingViewController == a);

        // Dismissing from the root removes the whole chain.
        done = 0;
        [root dismissViewControllerAnimated:YES completion:^{ done++; }];
        Spin(1.5);
        CHECK(done == 1 && root.presentedViewController == nil);
        CHECK(a.presentingViewController == nil && b.presentingViewController == nil);
        CHECK(root.view.window == window);

        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"T" message:@"M"
                                                                preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
        [root presentViewController:alert animated:NO completion:nil];
        Spin(0.3);
        CHECK(alert.view.window == window && alert.view.frame.size.width == 270);
        [alert dismissViewControllerAnimated:NO completion:nil];
        Spin(0.3);
        CHECK(root.presentedViewController == nil && alert.view.window == nil);

        puts("PASS UIKit presentation");
    }
    return 0;
}
