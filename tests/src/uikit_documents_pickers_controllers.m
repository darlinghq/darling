// Copyright (C) 2026 Lubos Dolezel
//
// Defaults and availability of the picker and search controllers.
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

@interface Updater : NSObject <UISearchResultsUpdating>
@property (nonatomic) int updates;
@end
@implementation Updater
- (void)updateSearchResultsForSearchController:(UISearchController *)searchController { _updates++; }
@end

int main(void)
{
    @autoreleasepool {
        expect(![UIImagePickerController isSourceTypeAvailable:UIImagePickerControllerSourceTypeCamera], "no camera");
        expect([UIImagePickerController isSourceTypeAvailable:UIImagePickerControllerSourceTypePhotoLibrary], "photo library");
        expect([UIImagePickerController availableMediaTypesForSourceType:UIImagePickerControllerSourceTypeCamera] == nil,
               "no camera media types");
        UIImagePickerController *picker = [[UIImagePickerController alloc] init];
        BOOL raised = NO;
        @try {
            picker.sourceType = UIImagePickerControllerSourceTypeCamera;
        } @catch (NSException *exception) {
            raised = [exception.name isEqualToString:NSInvalidArgumentException];
        }
        expect(raised, "an unavailable source type raises");
        expect(![UIVideoEditorController canEditVideoAtPath:@"/tmp/a.mov"], "no video editing");
        expect(![UIReferenceLibraryViewController dictionaryHasDefinitionForTerm:@"word"], "no dictionaries");
        Updater *updater = [[Updater alloc] init];
        UISearchController *search = [[UISearchController alloc] initWithSearchResultsController:nil];
        search.searchResultsUpdater = updater;
        expect(search.searchBar != nil && !search.active, "a search controller starts inactive");
        expect(!search.obscuresBackgroundDuringPresentation && !search.hidesNavigationBarDuringPresentation,
               "the Catalyst search controller defaults");
        search.active = YES;
        expect(!search.searchBar.showsCancelButton && updater.updates == 1, "activating updates the results");
        search.active = NO;
        expect(updater.updates == 2, "deactivating updates the results");
        search.automaticallyShowsCancelButton = YES;
        search.active = YES;
        expect(search.searchBar.showsCancelButton, "the cancel button comes by itself when asked for");
        search.active = NO;
        expect(!search.searchBar.showsCancelButton, "the cancel button goes again");
        UINavigationItem *item = [[UINavigationItem alloc] initWithTitle:@"t"];
        item.searchController = search;
        expect(item.searchController == search && item.hidesSearchBarWhenScrolling, "navigation item search controller");

        UIColorPickerViewController *colors = [[UIColorPickerViewController alloc] init];
        expect(colors.supportsAlpha && colors.selectedColor != nil, "colour picker defaults");
    }
    return failures != 0;
}
