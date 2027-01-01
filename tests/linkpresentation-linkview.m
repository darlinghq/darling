// LPLinkView (LinkPresentation, documented in Apple's reference): a view of a
// link's metadata, made from metadata or from a URL, that answers -sizeToFit
// and never fetches. Where the image comes from and what is shown are Darling's
// own choices; the test pins them.
#import <AppKit/AppKit.h>
#import <LinkPresentation/LinkPresentation.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

// Names one type and answers on another thread, when the test says so.
@interface FakeProvider : NSItemProvider {
@public
    NSString *type;
    NSString *asked;
    void (^handler)(id<NSSecureCoding>, NSError *);
}
@end

@implementation FakeProvider
- (void)dealloc { [type release]; [asked release]; [handler release]; [super dealloc]; }
- (NSArray *)registeredTypeIdentifiers { return [NSArray arrayWithObject: type]; }
- (void)loadItemForTypeIdentifier:(NSString *)identifier options:(NSDictionary *)options completionHandler:(void (^)(id<NSSecureCoding>, NSError *))completion
{
    [asked release];
    asked = [identifier copy];
    [handler release];
    handler = [completion copy];
}
// calls the handler and drops it off the main thread, then lets the main queue run
- (void)answer:(id<NSSecureCoding>)item
{
    dispatch_group_t group = dispatch_group_create();
    dispatch_group_async(group, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        if (handler)
            handler(item, nil);
        [handler release];
        handler = nil;
    });
    dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
    dispatch_release(group);
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.2]];
}
@end

static FakeProvider *providerOf(NSString *type)
{
    FakeProvider *provider = [[[FakeProvider alloc] init] autorelease];
    provider->type = [type copy];
    return provider;
}

static LPLinkMetadata *metadataWith(NSItemProvider *image, NSItemProvider *icon)
{
    LPLinkMetadata *metadata = [[[LPLinkMetadata alloc] init] autorelease];
    metadata.imageProvider = image;
    metadata.iconProvider = icon;
    return metadata;
}

static BOOL subviewsInside(NSView *view)
{
    for (NSView *subview in view.subviews)
        if (!subview.hidden && (NSMinX(subview.frame) < 0 || NSMinY(subview.frame) < 0
            || NSMaxX(subview.frame) > NSWidth(view.bounds) || NSMaxY(subview.frame) > NSHeight(view.bounds)))
            return NO;
    return YES;
}

static BOOL shows(NSView *view, NSString *text)
{
    for (NSView *subview in view.subviews)
        if ([subview isKindOfClass: [NSTextField class]] && !subview.hidden && [[(NSTextField *) subview stringValue] isEqualToString: text])
            return YES;
    return NO;
}

static CGFloat imageHeight(NSView *view)
{
    for (NSView *subview in view.subviews)
        if ([subview isKindOfClass: [NSImageView class]])
            return NSHeight(subview.frame);
    return -1;
}

static NSImage *shownImage(NSView *view)
{
    for (NSView *subview in view.subviews)
        if ([subview isKindOfClass: [NSImageView class]])
            return [(NSImageView *) subview image];
    return nil;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSURL *url = [NSURL URLWithString: @"https://www.darlinghq.org/download"];

        LPLinkView *placeholder = [[[LPLinkView alloc] initWithURL: url] autorelease];
        CHECK([placeholder.metadata.URL isEqual: url] && placeholder.metadata.title == nil);
        CHECK(shows(placeholder, @"www.darlinghq.org") && shownImage(placeholder) == nil);

        FakeProvider *provider = providerOf(@"public.image");
        LPLinkMetadata *metadata = metadataWith(provider, nil);
        metadata.URL = [NSURL URLWithString: @"mailto:someone@example.org"];
        metadata.title = @"Darling";
        LPLinkView *view = [[[LPLinkView alloc] initWithMetadata: metadata] autorelease];
        metadata.title = @"changed later";
        CHECK([view.metadata.title isEqualToString: @"Darling"] && shows(view, @"Darling"));
        CHECK(shows(view, @"mailto:someone@example.org"));

        [view sizeToFit];
        CGFloat textOnly = NSHeight(view.frame);
        CHECK(NSWidth(view.frame) > 0 && textOnly > 0 && view.intrinsicContentSize.height == textOnly);
        [provider answer: [[[NSImage alloc] initWithSize: NSMakeSize(100, 50)] autorelease]];
        // the frame has room for the text only, until it is sized again
        CHECK(shownImage(view) != nil && subviewsInside(view) && imageHeight(view) == 0);
        [view sizeToFit];
        CHECK(imageHeight(view) == 50);
        CHECK(NSHeight(view.frame) >= textOnly + 50 && subviewsInside(view));

        // a 1x1 PNG, as data and as a file
        NSData *png = [[[NSData alloc] initWithBase64EncodedString: @"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==" options: 0] autorelease];
        provider = providerOf(@"public.png");
        view.metadata = metadataWith(provider, nil);
        CHECK([provider->asked isEqualToString: @"public.png"]);
        [provider answer: png];
        CHECK(shownImage(view) != nil);

        NSURL *file = [NSURL fileURLWithPath: [NSTemporaryDirectory() stringByAppendingPathComponent: @"linkpresentation-linkview.png"]];
        CHECK([png writeToURL: file atomically: YES]);
        provider = providerOf(@"public.file-url");
        view.metadata = metadataWith(provider, nil);
        CHECK([provider->asked isEqualToString: @"public.file-url"]);
        [provider answer: file];
        CHECK(shownImage(view) != nil);
        [[NSFileManager defaultManager] removeItemAtURL: file error: NULL];

        // the icon follows an image that fails, and a remote URL is not shown
        provider = providerOf(@"public.image");
        FakeProvider *icon = providerOf(@"public.png");
        view.metadata = metadataWith(provider, icon);
        CHECK(icon->asked == nil);
        [provider answer: [NSURL URLWithString: @"https://example.org/image.png"]];
        CHECK(shownImage(view) == nil && icon->asked != nil);
        [icon answer: png];
        CHECK(shownImage(view) != nil);

        // an answer for metadata that was replaced is not shown
        provider = providerOf(@"public.png");
        view.metadata = metadataWith(provider, nil);
        view.metadata = metadataWith(nil, nil);
        [provider answer: png];
        CHECK(shownImage(view) == nil);

        LPLinkMetadata *longTitle = [[[LPLinkMetadata alloc] init] autorelease];
        longTitle.title = [@"" stringByPaddingToLength: 10000 withString: @"word " startingAtIndex: 0];
        view.metadata = longTitle;
        [view sizeToFit];
        CHECK(NSHeight(view.frame) < 100);

        // an answer that comes after the view is gone
        provider = providerOf(@"public.png");
        @autoreleasepool {
            [[[LPLinkView alloc] initWithMetadata: metadataWith(provider, nil)] release];
        }
        [provider answer: png];

        LPLinkMetadata *none = nil;
        view.metadata = none;
        CHECK(view.metadata == nil && !shows(view, @"Darling"));
        [view sizeToFit];
    }
    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
