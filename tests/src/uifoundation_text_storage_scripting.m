// Copyright (C) 2026 Lubos Dolezel
//
// The scripting properties characters, words and paragraphs of NSTextStorage. The expected pieces are those of macOS 26.7.3.
// The properties are read through key-value coding, as a script does.

#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

static void expect(NSString *text, NSString *key, NSArray *expected) {
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text] autorelease];
    NSMutableArray *found = [NSMutableArray array];

    for (NSTextStorage *piece in [storage valueForKey: key])
        [found addObject: [NSString stringWithString: [piece string]]];
    if (![found isEqual: expected]) {
        printf("FAIL: %s of \"%s\": %s\n", [key UTF8String], [text UTF8String], [[found description] UTF8String]);
        failures++;
    }
}

static void check(BOOL condition, const char *what) {
    if (!condition) {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
#define S(utf8) [NSString stringWithUTF8String: utf8]
#define LIST(...) [NSArray arrayWithObjects: __VA_ARGS__, nil]

    for (NSString *key in LIST(@"characters", @"words", @"paragraphs"))
        expect(@"", key, [NSArray array]);

    expect(@"ab c", @"characters", LIST(@"a", @"b", @" ", @"c"));
    NSTextStorage *combined = [[[NSTextStorage alloc] initWithString: S("e\xcc\x81\xf0\x9f\x98\x80")] autorelease];
    check([[combined valueForKey: @"characters"] count] == 4, "one character for each UTF-16 unit");

    expect(@"Hello, world!  It's 3.14 -- ok?", @"words", LIST(@"Hello", @"world", @"It's", @"3.14", @"ok"));
    expect(@"foo-bar a_b 1,000 e.g. U.S.A a,b #tag C++ 50%", @"words",
           LIST(@"foo", @"bar", @"a", @"b", @"1,000", @"e", @"g", @"U", @"S", @"A", @"a", @"b", @"tag", @"C", @"50"));
    expect(S("don\xe2\x80\x99t 'tis dogs' 1.2.3 a.1 1'000"), @"words",
           LIST(S("don\xe2\x80\x99t"), @"tis", @"dogs", @"1.2.3", @"a", @"1", @"1", @"000"));
    // Han, hiragana and Latin letters are words of their own; an emoji is one word.
    expect(S("\xe4\xb8\xad\xe6\x96\x87\xe5\xad\x97 \xe3\x81\x8b\xe3\x81\xaa\xe6\xbc\xa2\xe5\xad\x97""abc"), @"words",
           LIST(S("\xe4\xb8\xad\xe6\x96\x87\xe5\xad\x97"), S("\xe3\x81\x8b\xe3\x81\xaa"), S("\xe6\xbc\xa2\xe5\xad\x97"), @"abc"));
    expect(S("a\xf0\x9f\x98\x80\xf0\x9f\x98\x80 \xf0\x9f\x87\xa8\xf0\x9f\x87\xbf \xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd \xc2\xa9\xc2\xb0\xe2\x9c\x93"),
           @"words", LIST(@"a", S("\xf0\x9f\x98\x80"), S("\xf0\x9f\x98\x80"), S("\xf0\x9f\x87\xa8\xf0\x9f\x87\xbf"),
                          S("\xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd")));

    expect(S("one\ntwo\r\nthree\rfour\xe2\x80\xa9""five\xe2\x80\xa8""six\n\n"), @"paragraphs",
           LIST(@"one\n", @"two\r\n", @"three\r", S("four\xe2\x80\xa9"), S("five\xe2\x80\xa8""six\n"), @"\n"));
    expect(@"  lead", @"paragraphs", LIST(@"  lead"));

    // The pieces read and edit through to their storage.
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: @"one two\nthree"] autorelease];
    NSTextStorage *word = [[storage valueForKey: @"words"] objectAtIndex: 1];
    [word replaceCharactersInRange: NSMakeRange(0, [word length]) withString: @"TWOTWO"];
    check([[storage string] isEqual: @"one TWOTWO\nthree"], "editing a word edits the storage");
    check([[word string] isEqual: @"TWOTWO"], "the word follows its edit");

    NSFont *font = [NSFont fontWithName: @"Courier" size: 20];
    [[[storage valueForKey: @"characters"] objectAtIndex: 0] setValue: font forKey: @"font"];
    check([[storage attribute: NSFontAttributeName atIndex: 0 effectiveRange: NULL] isEqual: font], "font of a character");
    check(![[storage attribute: NSFontAttributeName atIndex: 1 effectiveRange: NULL] isEqual: font], "only of that one");

    // Setting the properties has no effect.
    for (NSString *key in LIST(@"characters", @"words", @"paragraphs")) {
        [storage setValue: [NSArray array] forKey: key];
        [storage setValue: LIST([[[NSTextStorage alloc] initWithString: @"x"] autorelease]) forKey: key];
    }
    check([[storage string] isEqual: @"one TWOTWO\nthree"], "setting changes nothing");

    printf("%s: uifoundation_text_storage_scripting\n", failures ? "FAIL" : "PASS");
    [pool drain];
    return failures ? 1 : 0;
}
