#import <UIKit/UIKeyboardNotifications.h>
#import <Foundation/NSNotification.h>
#import <Foundation/NSSet.h>
#import <Foundation/NSString.h>
#include <dlfcn.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static NSString *Symbol(void *library, const char *name)
{
    void *address = dlsym(library, name);
    return address ? *(__unsafe_unretained NSString **)address : nil;
}

int main(void)
{
    @autoreleasepool {
        void *library = dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_LOCAL);
        if (!library) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        const char *names[] = {
            "UIKeyboardWillShowNotification", "UIKeyboardDidShowNotification",
            "UIKeyboardWillHideNotification", "UIKeyboardDidHideNotification",
            "UIKeyboardWillChangeFrameNotification", "UIKeyboardDidChangeFrameNotification",
        };
        NSMutableSet *seen = [NSMutableSet set];
        for (int i = 0; i < 6; i++) {
            NSString *value = Symbol(library, names[i]);
            CHECK(value != nil && [value length] > 0);
            // The values equal the symbol names (observed on macOS 26.7.3, Mac Catalyst).
            CHECK([value isEqualToString:[NSString stringWithUTF8String:names[i]]]);
            CHECK(![seen containsObject:value]);
            [seen addObject:value];
        }
        // Delivery through NSNotificationCenter keyed by the exported constant.
        __block int delivered = 0;
        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        id token = [center addObserverForName:Symbol(library, "UIKeyboardDidShowNotification")
                                       object:nil queue:nil
                                   usingBlock:^(NSNotification *n) { delivered++; }];
        [center postNotificationName:Symbol(library, "UIKeyboardWillShowNotification") object:nil];
        CHECK(delivered == 0);
        [center postNotificationName:Symbol(library, "UIKeyboardDidShowNotification") object:nil];
        CHECK(delivered == 1);
        [center removeObserver:token];
        // The user-info key strings equal their names; the private render notification is not exported.
        NSString *frameEnd = Symbol(library, "UIKeyboardFrameEndUserInfoKey");
        CHECK([frameEnd isEqualToString:@"UIKeyboardFrameEndUserInfoKey"]);
        CHECK(dlsym(library, "UIKeyboardRenderDidFinishNotification") == NULL);
        puts("PASS UIKit keyboard notification names");
    }
    return 0;
}
