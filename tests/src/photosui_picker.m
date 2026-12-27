// SPDX-License-Identifier: GPL-3.0-only
// The photo picker of the macOS PhotosUI framework. The checks of main pass on macOS 26; testBrowser is about the list
// of files that Darling shows in place of a photo library.
#import <AppKit/AppKit.h>
#import <Photos/Photos.h>
#import <PhotosUI/PhotosUI.h>
#include <spawn.h>
#include <sys/wait.h>

extern char **environ;

static int failures;
#define CHECK(condition) do { \
    BOOL passed = (condition); \
    printf("%s: %s\n", passed ? "ok" : "FAIL", #condition); \
    failures += !passed; \
} while (0)

#ifdef DARLING
@interface Receiver : NSObject <PHPickerViewControllerDelegate>
@property NSArray<PHPickerResult *> *results;
@property int calls;
@end

@implementation Receiver
- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results
{
    self.results = results;
    self.calls++;
}
@end

static id findView(NSView *view, BOOL (^matches)(NSView *))
{
    if (matches(view))
        return view;
    for (NSView *subview in view.subviews) {
        id found = findView(subview, matches);
        if (found)
            return found;
    }
    return nil;
}

static NSButton *button(NSViewController *picker, NSString *title)
{
    return findView(picker.view, ^BOOL(NSView *view) {
        return [view isKindOfClass:NSButton.class] && [((NSButton *)view).title isEqual:title];
    });
}

static NSTableView *table(NSViewController *picker)
{
    return findView(picker.view, ^BOOL(NSView *view) { return [view isKindOfClass:NSTableView.class]; });
}

static BOOL waitFor(BOOL (^condition)(void))
{
    NSDate *end = [NSDate dateWithTimeIntervalSinceNow:10];
    while (!condition() && end.timeIntervalSinceNow > 0)
        [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    return condition();
}

static PHPickerViewController *makePicker(PHPickerConfiguration *configuration, Receiver *receiver)
{
    PHPickerViewController *picker = [[PHPickerViewController alloc] initWithConfiguration:configuration];
    picker.delegate = receiver;
    (void)picker.view;
    return picker;
}

static NSString *status(NSViewController *picker)
{
    NSTextField *field = findView(picker.view, ^BOOL(NSView *view) {
        return [view isKindOfClass:NSTextField.class] && view.superview == picker.view;
    });
    return field.stringValue;
}

// A picker that has listed its files.
static PHPickerViewController *readyPicker(PHPickerConfiguration *configuration, Receiver *receiver)
{
    PHPickerViewController *picker = makePicker(configuration, receiver);
    CHECK(waitFor(^BOOL{ return ![status(picker) isEqual:@"Loading…"]; }));
    return picker;
}

static void selectRows(NSTableView *list, NSUInteger first, NSUInteger count)
{
    [list selectRowIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(first, count)] byExtendingSelection:NO];
}

// What a click that proposes these rows would select.
static NSUInteger allowed(NSTableView *list, NSUInteger count)
{
    NSIndexSet *proposed = [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(0, count)];
    return [list.delegate tableView:list selectionIndexesForProposedSelection:proposed].count;
}

static void testResults(void)
{
    Receiver *receiver = [Receiver new];
    PHPickerConfiguration *configuration = [PHPickerConfiguration new];
    configuration.selectionLimit = 2;
    PHPickerViewController *picker = readyPicker(configuration, receiver);
    NSTableView *list = table(picker);
    CHECK(list.numberOfRows == 3 && !button(picker, @"Add").enabled);

    // Newest first: first.png, second.png, clip.mov. The results are in the order of the selection.
    selectRows(list, 1, 1);
    [list selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:YES];
    CHECK(button(picker, @"Add").enabled);
    [picker viewWillAppear]; // as when its window is restored
    CHECK([status(picker) isEqual:@"Loading…"] == NO && list.selectedRowIndexes.count == 2);
    [button(picker, @"Add") performClick:nil];
    CHECK(receiver.calls == 1 && receiver.results.count == 2);
    PHPickerResult *result = receiver.results.firstObject;
    CHECK(result.assetIdentifier == nil && [result.itemProvider.suggestedName isEqual:@"second"]);
    CHECK([result.itemProvider hasItemConformingToTypeIdentifier:@"public.image"]);
    CHECK([result.itemProvider.registeredTypeIdentifiers isEqual:@[@"public.png"]]);
    __block NSString *text = nil, *extension = nil;
    [result.itemProvider loadFileRepresentationForTypeIdentifier:@"public.image" completionHandler:^(NSURL *url, NSError *error) {
        NSString *read = [NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:NULL] ?: @"";
        dispatch_async(dispatch_get_main_queue(), ^{ extension = url.pathExtension; text = read; });
    }];
    CHECK(waitFor(^BOOL{ return text != nil; }) && [text isEqual:@"second.png"] && [extension isEqual:@"png"]);

    // The picker finishes once, until it is shown again.
    [button(picker, @"Cancel") performClick:nil];
    CHECK(receiver.calls == 1);
    [picker viewWillAppear];
    CHECK(waitFor(^BOOL{ return ![status(picker) isEqual:@"Loading…"]; }) && list.selectedRow == -1);
    [button(picker, @"Cancel") performClick:nil];
    CHECK(receiver.calls == 2 && receiver.results != nil && receiver.results.count == 0);

    // Preselected assets cannot be deselected here, so they are in both results.
    configuration = [[PHPickerConfiguration alloc] initWithPhotoLibrary:[PHPhotoLibrary new]];
    configuration.preselectedAssetIdentifiers = @[@"kept"];
    picker = readyPicker(configuration, receiver);
    CHECK(allowed(table(picker), 1) == 0); // the limit is 1
    configuration.selectionLimit = 2;
    picker = readyPicker(configuration, receiver);
    CHECK(allowed(table(picker), 1) == 1);
    selectRows(table(picker), 0, 1);
    [button(picker, @"Add") performClick:nil];
    CHECK(receiver.results.count == 2 && [receiver.results.firstObject.assetIdentifier isEqual:@"kept"]);
    picker = readyPicker(configuration, receiver);
    [button(picker, @"Cancel") performClick:nil];
    CHECK(receiver.results.count == 1 && [receiver.results.firstObject.assetIdentifier isEqual:@"kept"]);
}

static void testLimit(void)
{
    PHPickerConfiguration *configuration = [PHPickerConfiguration new];
    CHECK(!table(readyPicker(configuration, nil)).allowsMultipleSelection);
    configuration.selectionLimit = 0;
    PHPickerViewController *picker = readyPicker(configuration, nil);
    NSTableView *list = table(picker);
    CHECK(list.allowsMultipleSelection && allowed(list, 3) == 3);
    selectRows(list, 0, 3);

    // A lower limit keeps the selection, which can only shrink, and can be used once it is small enough.
    PHPickerUpdateConfiguration *update = [PHPickerUpdateConfiguration new];
    update.selectionLimit = 1;
    [picker updatePickerUsingConfiguration:update];
    CHECK(list.selectedRowIndexes.count == 3 && !button(picker, @"Add").enabled);
    CHECK(allowed(list, 2) == 2);
    selectRows(list, 0, 1);
    CHECK(button(picker, @"Add").enabled && allowed(list, 2) == 1);
}

static void testFilter(void)
{
    PHPickerConfiguration *configuration = [PHPickerConfiguration new];
    configuration.filter = PHPickerFilter.videosFilter;
    CHECK(table(readyPicker(configuration, nil)).numberOfRows == 1);
    configuration.filter = [PHPickerFilter notFilterOfSubfilter:PHPickerFilter.videosFilter];
    CHECK(table(readyPicker(configuration, nil)).numberOfRows == 2);
    configuration.filter = [PHPickerFilter allFilterMatchingSubfilters:@[PHPickerFilter.imagesFilter, configuration.filter]];
    CHECK(table(readyPicker(configuration, nil)).numberOfRows == 2);
    configuration.filter = PHPickerFilter.panoramasFilter;
    PHPickerViewController *picker = readyPicker(configuration, nil);
    CHECK(table(picker).numberOfRows == 0 && [status(picker) isEqual:@"No photos or videos"]);
}

static void testContinuous(void)
{
    // Continuous selection reports each change and has no buttons to finish.
    Receiver *receiver = [Receiver new];
    PHPickerConfiguration *configuration = [PHPickerConfiguration new];
    configuration.selection = PHPickerConfigurationSelectionContinuous;
    PHPickerViewController *picker = readyPicker(configuration, receiver);
    CHECK(button(picker, @"Add") == nil && button(picker, @"Cancel") == nil && receiver.calls == 0);
    selectRows(table(picker), 0, 1);
    CHECK(receiver.calls == 1 && receiver.results.count == 1);
    [picker viewWillAppear];
    CHECK(receiver.calls == 1 && table(picker).selectedRow == 0);
    [table(picker) deselectAll:nil];
    CHECK(receiver.calls == 2 && receiver.results.count == 0);

    CGFloat height = table(picker).rowHeight;
    [picker zoomIn];
    CHECK(table(picker).rowHeight > height);
    [picker zoomOut];
    CHECK(table(picker).rowHeight == height);
    [picker scrollToInitialPosition];
}

// The view can stay in a window without the picker, and a picker can go away while it lists its files.
static void testLifetime(void)
{
    NSView *view;
    __weak PHPickerViewController *released;
    @autoreleasepool {
        PHPickerViewController *picker = readyPicker([PHPickerConfiguration new], nil);
        view = picker.view;
        released = picker;
        makePicker([PHPickerConfiguration new], nil);
    }
    CHECK(waitFor(^BOOL{ return released == nil; }));
    NSTableView *list = findView(view, ^BOOL(NSView *candidate) { return [candidate isKindOfClass:NSTableView.class]; });
    CHECK(list.dataSource == nil && list.delegate == nil && list.target == nil);
}

static void testBrowser(void)
{
    NSFileManager *files = NSFileManager.defaultManager;
    NSURL *pictures = [files URLsForDirectory:NSPicturesDirectory inDomains:NSUserDomainMask].firstObject;
    BOOL temporary = [pictures.path hasPrefix:@(getenv("CFFIXED_USER_HOME"))];
    CHECK(temporary);
    if (!temporary)
        return;
    NSURL *folder = [pictures URLByAppendingPathComponent:@"folder"];
    CHECK([files createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:NULL]);
    NSArray *names = @[@"first.png", @"second.png", @"clip.mov", @"note.txt"];
    for (NSUInteger i = 0; i < names.count; i++) {
        NSURL *url = [folder URLByAppendingPathComponent:names[i]];
        [[names[i] dataUsingEncoding:NSUTF8StringEncoding] writeToURL:url atomically:YES];
        NSDate *date = [NSDate dateWithTimeIntervalSinceNow:-60.0 * i];
        [files setAttributes:@{NSFileModificationDate: date} ofItemAtPath:url.path error:NULL];
    }
    testResults();
    testLimit();
    testFilter();
    testContinuous();
    testLifetime();
}
#endif

static void misuse(const char *what)
{
    PHPickerConfiguration *configuration = [PHPickerConfiguration new];
    if (strcmp(what, "empty") == 0)
        [PHPickerFilter anyFilterMatchingSubfilters:@[]];
    if (strcmp(what, "negative") == 0)
        configuration.selectionLimit = -1;
    if (strcmp(what, "preselected") == 0)
        configuration.preselectedAssetIdentifiers = @[@"asset"];
    (void)[[PHPickerViewController alloc] initWithConfiguration:configuration];
}

// Runs this program again; YES if a signal ended it.
static BOOL dies(const char *program, char *what)
{
    char *arguments[] = {(char *)program, what, NULL};
    pid_t child;
    int state;
    return posix_spawn(&child, program, NULL, NULL, arguments, environ) == 0 && waitpid(child, &state, 0) == child
        && WIFSIGNALED(state);
}

int main(int argc, char **argv)
{
#ifdef DARLING
    // The picker lists the Pictures folder of the user: not the real one.
    char home[] = "/tmp/photosui_picker.XXXXXX";
    if (argc == 1) {
        if (!mkdtemp(home))
            return 1;
        setenv("CFFIXED_USER_HOME", home, 1);
    }
#endif
    @autoreleasepool {
        if (argc > 1) {
            [NSApplication sharedApplication];
            misuse(argv[1]);
            return 0;
        }
        CHECK(!dies(argv[0], "nothing") && dies(argv[0], "empty") && dies(argv[0], "negative") && dies(argv[0], "preselected"));
        PHPickerConfiguration *configuration = [[PHPickerConfiguration alloc] init];
        CHECK(configuration.selectionLimit == 1 && configuration.filter == nil);
        CHECK(configuration.selection == PHPickerConfigurationSelectionDefault && configuration.mode == PHPickerModeDefault);
        CHECK(configuration.preferredAssetRepresentationMode == PHPickerConfigurationAssetRepresentationModeAutomatic);
        CHECK(configuration.preselectedAssetIdentifiers.count == 0);
        CHECK(PHPickerCapabilitiesSelectionActions == 8 && PHPickerCapabilitiesSensitivityAnalysisIntervention == 16);

        configuration.filter = [PHPickerFilter anyFilterMatchingSubfilters:@[PHPickerFilter.imagesFilter]];
        PHPickerConfiguration *copy = [configuration copy];
        CHECK(copy != configuration && [copy isEqual:configuration] && [copy.filter isEqual:configuration.filter]);
        copy.selectionLimit = 3;
        CHECK(![copy isEqual:configuration] && configuration.selectionLimit == 1);
        CHECK(![PHPickerFilter.imagesFilter isEqual:PHPickerFilter.videosFilter]);

        PHPickerUpdateConfiguration *update = [PHPickerUpdateConfiguration new];
        CHECK(update.selectionLimit == 1 && update.edgesWithoutContentMargins == NSDirectionalRectEdgeAll);

        [NSApplication sharedApplication];
        PHPickerViewController *picker = [[PHPickerViewController alloc] initWithConfiguration:configuration];
        CHECK([picker isKindOfClass:NSViewController.class] && picker.delegate == nil);
        CHECK(picker.configuration != configuration && [picker.configuration isEqual:configuration]);
        CHECK(NSEqualSizes(picker.preferredContentSize, NSMakeSize(780, 620)));
        configuration.selectionLimit = 9;
        update.selectionLimit = 4;
        [picker updatePickerUsingConfiguration:update];
        CHECK(picker.configuration.selectionLimit == 1);
#ifdef DARLING
        testBrowser();
        [NSFileManager.defaultManager removeItemAtPath:@(home) error:NULL];
#endif
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
