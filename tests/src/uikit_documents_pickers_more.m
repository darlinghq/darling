// Copyright (C) 2026 Lubos Dolezel
//
// Searching, document browser, activity, printing and legacy document API
// added after the first documents and pickers tests.
#import <UIKit/UIKit.h>
#include <stdio.h>

/* The optional methods of UIActivityItemsConfigurationReading. */
@interface UIActivityItemsConfiguration (Test)
- (id)activityItemsConfigurationMetadataForItemAtIndex:(NSInteger)index key:(NSString *)key;
- (NSArray *)applicationActivitiesForActivityItemsConfiguration;
@end

static int failures;
static void expect(BOOL condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        UIActivityItemsConfiguration *configuration = [[UIActivityItemsConfiguration alloc] initWithObjects:@[@"text"]];
        configuration.perItemMetadataProvider = ^id(NSInteger index, NSString *key) { return @(index); };
        expect([[configuration activityItemsConfigurationMetadataForItemAtIndex:3 key:@"title"] isEqual:@3],
               "per item metadata comes from the provider");
        expect([configuration applicationActivitiesForActivityItemsConfiguration] == nil, "no activities by default");

        UIViewController *controller = [[UIViewController alloc] init];
        controller.view.frame = CGRectMake(0, 0, 320, 480);
        UIView *child = [[UIView alloc] init];
        [controller.view addSubview:child];
        expect(child.undoManager == nil, "no undo manager outside a window");

        UIImagePickerController *picker = [[UIImagePickerController alloc] init];
        expect(picker.videoMaximumDuration == 600 && picker.videoQuality == UIImagePickerControllerQualityTypeMedium,
               "video defaults");
        picker.allowsImageEditing = YES;
        expect(picker.allowsEditing, "allowsImageEditing is allowsEditing");

        UIDocumentBrowserViewController *browser =
            [[UIDocumentBrowserViewController alloc] initForOpeningContentTypes:nil];
        __block NSUInteger runs = 0;
        UIDocumentBrowserAction *action = [[UIDocumentBrowserAction alloc]
            initWithIdentifier:@"a" localizedTitle:@"A" availability:UIDocumentBrowserActionAvailabilityMenu
                       handler:^(NSArray<NSURL *> *urls) { runs++; }];
        expect(!action.supportsMultipleItems && action.supportedContentTypes.count == 1, "action defaults");
        browser.customActions = @[action];
        (void)browser.view;
        expect(browser.customActions.count == 1 && runs == 0, "custom actions are kept");

        NSString *directory = [NSTemporaryDirectory() stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
        [[NSFileManager defaultManager] createDirectoryAtPath:directory withIntermediateDirectories:YES
                                                   attributes:nil error:NULL];
        NSString *file = [directory stringByAppendingPathComponent:@"a.txt"];
        NSString *taken = [directory stringByAppendingPathComponent:@"b.txt"];
        [@"a" writeToFile:file atomically:NO encoding:NSUTF8StringEncoding error:NULL];
        [@"b" writeToFile:taken atomically:NO encoding:NSUTF8StringEncoding error:NULL];
        __block NSString *renamed = nil;
        [browser renameDocumentAtURL:[NSURL fileURLWithPath:file] proposedName:@"b"
                   completionHandler:^(NSURL *url, NSError *error) { renamed = url.lastPathComponent; }];
        expect([renamed isEqualToString:@"b 2.txt"], "renaming numbers a taken name and keeps the extension");

        UISearchController *search = [[UISearchController alloc] initWithSearchResultsController:nil];
        /* The same on macOS 26.7.3 (Catalyst, both idioms). */
        expect(!search.automaticallyShowsCancelButton && !search.automaticallyShowsScopeBar
               && search.automaticallyShowsSearchResultsController, "automatic search controller defaults");
        search.showsSearchResultsController = YES;
        expect(!search.automaticallyShowsSearchResultsController, "showing results by hand turns automatic off");

        UIPrintPageRenderer *renderer = [[UIPrintPageRenderer alloc] init];
        expect([renderer currentRenderingQualityForRequestedRenderingQuality:UIPrintRenderingQualityResponsive]
               == UIPrintRenderingQualityBest, "rendering quality defaults to best");
        expect([[UIPrintInteractionController sharedPrintController] showsPaperOrientation], "orientation shown");

        UIDocumentMenuViewController *menu =
            [[UIDocumentMenuViewController alloc] initWithDocumentTypes:@[@"public.text"] inMode:UIDocumentPickerModeOpen];
        [menu addOptionWithTitle:@"New" image:nil order:UIDocumentMenuOrderFirst handler:^{}];
        expect(menu.view.subviews.count == 3, "option, browse and cancel buttons");
    }
    return failures != 0;
}
