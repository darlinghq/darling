// Copyright (C) 2026 Lubos Dolezel
//
// UIKit exports the content size category constants, the volumetric window scene role, UIPasteboard (over the AppKit
// pasteboards) and the private names that tools bind. The pasteboard test uses a pasteboard with a unique name.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, NSString *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", [what UTF8String]);
    if (!condition)
        failures++;
}

static NSString *Symbol(void *library, const char *name)
{
    void *address = dlsym(library, name);
    return address ? *(__unsafe_unretained NSString **)address : nil;
}

int main(void)
{
    @autoreleasepool {
        void *library = dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_LOCAL);
        if (!library) {
            fprintf(stderr, "dlopen: %s\n", dlerror());
            return 2;
        }
        static const char *const categories[][2] = {
            {"UIContentSizeCategoryExtraSmall", "UICTContentSizeCategoryXS"}, {"UIContentSizeCategorySmall", "UICTContentSizeCategoryS"},
            {"UIContentSizeCategoryMedium", "UICTContentSizeCategoryM"}, {"UIContentSizeCategoryLarge", "UICTContentSizeCategoryL"},
            {"UIContentSizeCategoryExtraLarge", "UICTContentSizeCategoryXL"}, {"UIContentSizeCategoryExtraExtraLarge", "UICTContentSizeCategoryXXL"},
            {"UIContentSizeCategoryExtraExtraExtraLarge", "UICTContentSizeCategoryXXXL"},
            {"UIContentSizeCategoryAccessibilityMedium", "UICTContentSizeCategoryAccessibilityM"},
            {"UIContentSizeCategoryAccessibilityLarge", "UICTContentSizeCategoryAccessibilityL"},
            {"UIContentSizeCategoryAccessibilityExtraLarge", "UICTContentSizeCategoryAccessibilityXL"},
            {"UIContentSizeCategoryAccessibilityExtraExtraLarge", "UICTContentSizeCategoryAccessibilityXXL"},
            {"UIContentSizeCategoryAccessibilityExtraExtraExtraLarge", "UICTContentSizeCategoryAccessibilityXXXL"}, {NULL, NULL}};
        for (int i = 0; categories[i][0]; i++)
            expect([Symbol(library, categories[i][0]) isEqualToString:[NSString stringWithUTF8String:categories[i][1]]],
                  [NSString stringWithUTF8String:categories[i][0]]);
        expect([Symbol(library, "UIWindowSceneSessionRoleVolumetricApplication") isEqualToString:@"UIWindowSceneSessionRoleVolumetricApplication"],
              @"UIWindowSceneSessionRoleVolumetricApplication");
        expect(dlsym(library, "UIApplicationInitialize") != NULL, @"UIApplicationInitialize is exported");
        expect(dlsym(library, "UIKeyboardInputModeGetIdentifierWithKeyboardLayouts") != NULL, @"UIKeyboardInputModeGetIdentifierWithKeyboardLayouts is exported");
        void (*initialize)(void) = dlsym(library, "UIApplicationInitialize");
        if (initialize)
            initialize();
        expect(objc_getClass("UIKeyboardInputModeController") && objc_getClass("UIKeyboardPreferencesController") && objc_getClass("UIStatusBarServer"),
              @"the private classes exist");

        Class pasteboardClass = objc_getClass("UIPasteboard");
        expect(pasteboardClass != Nil, @"UIPasteboard exists");
        id pasteboard = ((id (*)(id, SEL))objc_msgSend)(pasteboardClass, sel_registerName("pasteboardWithUniqueName"));
        expect(pasteboard != nil, @"a pasteboard with a unique name is created");
        id (*send)(id, SEL) = (id (*)(id, SEL))objc_msgSend;
        void (*send_set)(id, SEL, id) = (void (*)(id, SEL, id))objc_msgSend;
        expect([send(pasteboard, sel_registerName("name")) length] > 0, @"it has a name");
        send_set(pasteboard, sel_registerName("setString:"), @"hello");
        expect([send(pasteboard, sel_registerName("string")) isEqualToString:@"hello"], @"string round trip");
        expect(((BOOL (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("hasStrings")), @"hasStrings");
        expect(((NSInteger (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("numberOfItems")) == 1, @"one item");
        send_set(pasteboard, sel_registerName("setStrings:"), @[@"a", @"b"]);
        expect([send(pasteboard, sel_registerName("strings")) isEqualToArray:(@[@"a", @"b"])], @"strings round trip");
        NSURL *url = [NSURL URLWithString:@"https://example.org/x"];
        send_set(pasteboard, sel_registerName("setURL:"), url);
        expect([send(pasteboard, sel_registerName("URL")) isEqual:url] && ((BOOL (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("hasURLs")), @"URL round trip");
        // macOS 27.3 (Mac Catalyst) reads the URL item back as a string.
        expect([send(pasteboard, sel_registerName("strings")) isEqualToArray:(@[@"https://example.org/x"])],
               @"a URL replaces the strings and reads as one");
        send_set(pasteboard, sel_registerName("setItems:"), @[@{@"public.utf8-plain-text": @"x"}, @{@"public.utf8-plain-text": @"y"}]);
        expect(((NSInteger (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("numberOfItems")) == 2, @"two items");
        expect([[send(pasteboard, sel_registerName("items")) valueForKey:@"public.utf8-plain-text"] isEqualToArray:(@[@"x", @"y"])], @"items round trip");
        NSInteger before = ((NSInteger (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("changeCount"));
        send_set(pasteboard, sel_registerName("setString:"), @"z");
        expect(((NSInteger (*)(id, SEL))objc_msgSend)(pasteboard, sel_registerName("changeCount")) != before, @"writing changes the change count");
        expect(((id (*)(id, SEL, id, BOOL))objc_msgSend)(pasteboardClass, sel_registerName("pasteboardWithName:create:"), @"org.darlinghq.test.nonexistent", NO) == nil, @"a missing named pasteboard is not created without create:");
    }
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
