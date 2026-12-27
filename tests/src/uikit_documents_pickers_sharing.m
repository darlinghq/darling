// Copyright (C) 2026 Lubos Dolezel
//
// Activities, item providers and document interaction defaults.
#import <UIKit/UIKit.h>
#include <stdio.h>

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
        expect([UIActivity activityCategory] == UIActivityCategoryAction, "the default activity category");
        expect([UIActivityTypeCopyToPasteboard length] > 0, "activity type constants");
        UIActivityItemProvider *provider = [[UIActivityItemProvider alloc] initWithPlaceholderItem:@"p"];
        expect([provider.placeholderItem isEqual:@"p"] && [provider.item isEqual:@"p"], "item provider placeholder");
        UIActivityItemsConfiguration *configuration = [[UIActivityItemsConfiguration alloc] initWithObjects:@[@"a"]];
        expect(configuration.itemProvidersForActivityItemsConfiguration.count == 1, "one item provider");
        expect([[UIDocumentInteractionController interactionControllerWithURL:[NSURL fileURLWithPath:@"/tmp/a.txt"]].name
                   isEqualToString:@"a.txt"], "a document is named after its file");
    }
    return failures != 0;
}
