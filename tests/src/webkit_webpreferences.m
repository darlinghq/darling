// Copyright (C) 2026 Lubos Dolezel
//
// The shared WebPreferences object of the WebKit framework: +standardPreferences returns one object, whose
// font families and sizes, boolean settings and user style sheet location have values (the standard font is
// Times 16 and the fixed one Courier 13, as in Safari) and can be changed. Setting a nil font family or a
// size of zero or less restores the default.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#include <objc/message.h>
#include <pthread.h>
#include <stdio.h>

static void *threadInitWorker(void *arg) {
    Class cls = (Class)arg;
    // Intentionally run with no @autoreleasepool to verify named initWithIdentifier: does not require one.
    return ((id (*)(id, SEL, id))objc_msgSend)([cls alloc], sel_registerName("initWithIdentifier:"), @"org.darlinghq.test.threaded");
}

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

// objc_msgSend must be called through the exact prototype of the method: on arm64 a variadic cast would
// pass the argument on the stack, where the method does not look.
#define SEND(type, obj, sel) ((type (*)(id, SEL)) objc_msgSend)(obj, sel_registerName(sel))
#define SEND1(type, argtype, obj, sel, arg) ((type (*)(id, SEL, argtype)) objc_msgSend)(obj, sel_registerName(sel), arg)

int main(void) {
    @autoreleasepool {
        // the framework is loaded by name, as an application linking it would have it
        NSBundle *bundle = [NSBundle bundleWithPath: @"/System/Library/Frameworks/WebKit.framework"];
        CHECK([bundle load]);
        Class cls = NSClassFromString(@"WebPreferences");
        CHECK(cls != Nil);
        id prefs = SEND(id, cls, "standardPreferences");
        CHECK(prefs != nil);
        CHECK(SEND(id, cls, "standardPreferences") == prefs);

        NSString *standard = SEND(id, prefs, "standardFontFamily");
        NSString *fixed = SEND(id, prefs, "fixedFontFamily");
        CHECK([standard isEqualToString: @"Times"]);
        CHECK([fixed isEqualToString: @"Courier"]);
        CHECK(SEND(int, prefs, "defaultFontSize") == 16);
        CHECK(SEND(int, prefs, "defaultFixedFontSize") == 13);
        // the families are usable to make a font
        CHECK([NSFont fontWithName: standard size: 16] != nil);
        CHECK([NSFont fontWithName: fixed size: 13] != nil);

        CHECK(SEND(BOOL, prefs, "isJavaScriptEnabled") == YES);
        CHECK(SEND(BOOL, prefs, "javaScriptCanOpenWindowsAutomatically") == NO);
        CHECK(SEND(BOOL, prefs, "loadsImagesAutomatically") == YES);
        CHECK(SEND(BOOL, prefs, "userStyleSheetEnabled") == NO);
        CHECK(SEND(id, prefs, "userStyleSheetLocation") == nil);

        SEND1(void, id, prefs, "setStandardFontFamily:", @"Helvetica");
        SEND1(void, int, prefs, "setDefaultFontSize:", 20);
        SEND1(void, BOOL, prefs, "setJavaScriptEnabled:", NO);
        NSURL *url = [NSURL URLWithString: @"file:///tmp/style.css"];
        SEND1(void, id, prefs, "setUserStyleSheetLocation:", url);
        CHECK([SEND(id, prefs, "standardFontFamily") isEqualToString: @"Helvetica"]);
        CHECK(SEND(int, prefs, "defaultFontSize") == 20);
        CHECK(SEND(BOOL, prefs, "isJavaScriptEnabled") == NO);
        CHECK([SEND(id, prefs, "userStyleSheetLocation") isEqual: url]);

        SEND1(void, id, prefs, "setStandardFontFamily:", nil);
        SEND1(void, int, prefs, "setDefaultFontSize:", 0);
        SEND1(void, BOOL, prefs, "setJavaScriptEnabled:", YES);
        CHECK([SEND(id, prefs, "standardFontFamily") isEqualToString: @"Times"]);
        CHECK(SEND(int, prefs, "defaultFontSize") == 16);
        SEND1(void, id, prefs, "setUserStyleSheetLocation:", nil);
        CHECK(SEND(id, prefs, "userStyleSheetLocation") == nil);

        // Named WebPreferences instances via initWithIdentifier:
        id namedA1 = SEND1(id, id, [cls alloc], "initWithIdentifier:", @"org.darlinghq.test.prefsA");
        CHECK(namedA1 != nil);
        CHECK(namedA1 != prefs);
        CHECK([SEND(id, namedA1, "identifier") isEqualToString: @"org.darlinghq.test.prefsA"]);
        CHECK([SEND(id, namedA1, "standardFontFamily") isEqualToString: @"Times"]);
        CHECK(SEND(int, namedA1, "defaultFontSize") == 16);
        CHECK(SEND(BOOL, namedA1, "autosaves") == NO);
        SEND1(void, BOOL, namedA1, "setAutosaves:", YES);
        CHECK(SEND(BOOL, namedA1, "autosaves") == YES);

        SEND1(void, int, namedA1, "setDefaultFontSize:", 22);
        id namedA2 = SEND1(id, id, [cls alloc], "initWithIdentifier:", @"org.darlinghq.test.prefsA");
        CHECK(namedA2 == namedA1);
        CHECK(SEND(int, namedA2, "defaultFontSize") == 22);

        id namedB = SEND1(id, id, [cls alloc], "initWithIdentifier:", @"org.darlinghq.test.prefsB");
        CHECK(namedB != nil && namedB != namedA1);
        CHECK(SEND(int, namedB, "defaultFontSize") == 16);

        id anon1 = SEND1(id, id, [cls alloc], "initWithIdentifier:", nil);
        id anon2 = SEND1(id, id, [cls alloc], "initWithIdentifier:", @"");
        CHECK(anon1 != nil && anon2 != nil && anon1 != anon2);
        CHECK(SEND(id, anon1, "identifier") == nil);
        CHECK(SEND(id, anon2, "identifier") == nil);

        NSMutableString *mutIdent = [NSMutableString stringWithString: @"org.darlinghq.test.mutable"];
        id mutPrefs = SEND1(id, id, [cls alloc], "initWithIdentifier:", mutIdent);
        [mutIdent appendString: @".changed"];
        CHECK([SEND(id, mutPrefs, "identifier") isEqualToString: @"org.darlinghq.test.mutable"]);
        [mutPrefs release];

        pthread_t t1, t2;
        void *r1 = NULL, *r2 = NULL;
        pthread_create(&t1, NULL, threadInitWorker, cls);
        pthread_create(&t2, NULL, threadInitWorker, cls);
        pthread_join(t1, &r1);
        pthread_join(t2, &r2);
        CHECK(r1 != NULL && r1 == r2);
        [(id)r1 release];
        [(id)r2 release];

        [namedA1 release];
        [namedA2 release];
        [anon1 release];
        [anon2 release];

        // Legacy WebView preferences & delegate accessors
        Class webViewCls = NSClassFromString(@"WebView");
        CHECK(webViewCls != Nil);
        id wv = [[webViewCls alloc] initWithFrame: NSMakeRect(0, 0, 100, 100)];
        CHECK(wv != nil);
        CHECK(SEND(BOOL, wv, "drawsBackground") == YES);
        SEND1(void, BOOL, wv, "setDrawsBackground:", NO);
        CHECK(SEND(BOOL, wv, "drawsBackground") == NO);
        CHECK(SEND(BOOL, wv, "shouldCloseWithWindow") == NO);
        SEND1(void, BOOL, wv, "setShouldCloseWithWindow:", YES);
        CHECK(SEND(BOOL, wv, "shouldCloseWithWindow") == YES);

        id delObj = [[NSObject alloc] init];
        CFIndex rcBefore = CFGetRetainCount((CFTypeRef)delObj);
        SEND1(void, id, wv, "setFrameLoadDelegate:", delObj);
        SEND1(void, id, wv, "setPolicyDelegate:", delObj);
        SEND1(void, id, wv, "setUIDelegate:", delObj);
        CHECK(SEND(id, wv, "frameLoadDelegate") == delObj);
        CHECK(SEND(id, wv, "policyDelegate") == delObj);
        CHECK(SEND(id, wv, "UIDelegate") == delObj);
        CHECK(CFGetRetainCount((CFTypeRef)delObj) == rcBefore);

        CHECK(SEND(id, wv, "preferencesIdentifier") == nil);
        CHECK(SEND(id, wv, "preferences") == prefs);
        NSMutableString *mutWvIdent = [NSMutableString stringWithString: @"IDEQuickHelpPrefsTest"];
        SEND1(void, id, wv, "setPreferencesIdentifier:", mutWvIdent);
        [mutWvIdent appendString: @".mutated"];
        CHECK([SEND(id, wv, "preferencesIdentifier") isEqualToString: @"IDEQuickHelpPrefsTest"]);
        id qhPrefs = SEND(id, wv, "preferences");
        CHECK(qhPrefs != nil && qhPrefs != prefs);
        id qhLookup = SEND1(id, id, [cls alloc], "initWithIdentifier:", @"IDEQuickHelpPrefsTest");
        CHECK(qhLookup == qhPrefs);
        [qhLookup release];
        SEND1(void, id, wv, "setPreferencesIdentifier:", @"IDEQuickHelpPrefsTest");
        CHECK(SEND(id, wv, "preferences") == qhPrefs);

        SEND1(void, id, wv, "setPreferencesIdentifier:", @"");
        CHECK(SEND(id, wv, "preferences") == prefs);
        CHECK(SEND(id, wv, "preferencesIdentifier") == nil);

        SEND1(void, id, wv, "setPreferencesIdentifier:", nil);
        CHECK(SEND(id, wv, "preferences") == prefs);
        CHECK(SEND(id, wv, "preferencesIdentifier") == nil);

        SEND1(void, id, wv, "setPreferences:", namedB);
        CHECK(SEND(id, wv, "preferences") == namedB);
        CHECK([SEND(id, wv, "preferencesIdentifier") isEqualToString: @"org.darlinghq.test.prefsB"]);
        [namedB release];

        SEND1(void, id, wv, "setPreferences:", nil);
        CHECK(SEND(id, wv, "preferences") == prefs);
        CHECK(SEND(id, wv, "preferencesIdentifier") == nil);

        id wvFull = ((id (*)(id, SEL, NSRect, id, id))objc_msgSend)(
            [webViewCls alloc], sel_registerName("initWithFrame:frameName:groupName:"),
            NSMakeRect(0, 0, 50, 50), @"main", @"group");
        CHECK(wvFull != nil && SEND(BOOL, wvFull, "drawsBackground") == YES);
        [wvFull release];

        NSView *dummyView = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 20, 20)];
        NSData *viewData = [NSKeyedArchiver archivedDataWithRootObject: dummyView];
        [dummyView release];
        NSKeyedUnarchiver *unarch = [[NSKeyedUnarchiver alloc] initForReadingWithData: viewData];
        [unarch setClass: webViewCls forClassName: @"NSView"];
        id decodedWv = [unarch decodeObjectForKey: NSKeyedArchiveRootObjectKey];
        [unarch finishDecoding];
        [unarch release];
        CHECK([decodedWv isKindOfClass: webViewCls]);
        CHECK(SEND(BOOL, decodedWv, "drawsBackground") == YES);

        [wv release];
        [delObj release];
    }
    if (failures)
        return 1;
    printf("PASS webkit_webpreferences\n");
    return 0;
}
