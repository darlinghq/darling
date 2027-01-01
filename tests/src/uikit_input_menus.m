/*
 * Menu elements, key commands and UIAction on controls.  The identifier and
 * input string values were read from a Mac Catalyst process on macOS 27.3;
 * passes there too.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); failures++; } } while (0)

@interface Responder : UIResponder
@end
@implementation Responder
- (void)save:(id)sender {}
@end

int main(void)
{
    int failures = 0;
    @autoreleasepool {
        CHECK([UIMenuFile isEqualToString:@"com.apple.menu.file"]);
        CHECK([UIMenuStandardEdit isEqualToString:@"com.apple.menu.standard-edit"]);
        CHECK([UIMenuNewScene isEqualToString:@"com.apple.menu.new-item"]);
        CHECK([UIMenuRoot isEqualToString:@"com.apple.menu.root"]);
        CHECK([UIKeyInputF1 isEqualToString:@"UIKeyInputF1"]);
        CHECK([UIKeyInputPageDown isEqualToString:@"UIKeyInputPageDown"]);

        __block int performed = 0;
        __block id sender = nil;
        UIAction *action = [UIAction actionWithTitle:@"Go" image:nil identifier:@"go"
                                             handler:^(UIAction *a) { performed++; sender = a.sender; }];
        CHECK([action.title isEqualToString:@"Go"] && [action.identifier isEqualToString:@"go"]);
        CHECK(action.attributes == 0 && action.state == UIMenuElementStateOff);

        UIMenu *menu = [UIMenu menuWithTitle:@"M" image:nil identifier:@"m"
                                     options:UIMenuOptionsDisplayInline children:@[ action ]];
        CHECK(menu.children.count == 1 && menu.options == UIMenuOptionsDisplayInline);
        UIMenu *empty = [menu menuByReplacingChildren:@[]];
        CHECK(empty.children.count == 0 && [empty.identifier isEqualToString:@"m"] && menu.children.count == 1);

        UIKeyCommand *key = [UIKeyCommand keyCommandWithInput:@"s" modifierFlags:UIKeyModifierCommand
                                                       action:@selector(save:)];
        CHECK([key.input isEqualToString:@"s"] && key.modifierFlags == UIKeyModifierCommand);
        CHECK(key.action == @selector(save:) && key.title.length == 0);
        CHECK(!key.wantsPriorityOverSystemBehavior);

        Responder *responder = [Responder new];
        CHECK(responder.keyCommands == nil);
        CHECK([responder targetForAction:@selector(save:) withSender:key] == responder);

        UIControl *control = [[UIControl alloc] initWithFrame:CGRectZero];
        [control addAction:action forControlEvents:UIControlEventTouchUpInside];
        [control sendAction:action];
        CHECK(performed == 1 && sender == control);
        [control removeActionForIdentifier:@"go" forControlEvents:UIControlEventTouchUpInside];
        CHECK(control.allControlEvents == 0);
    }
    printf("%s\n", failures ? "FAILED" : "PASS");
    return failures != 0;
}
