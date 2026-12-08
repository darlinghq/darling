// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSTextStorage -attributeRuns (a scripting property): the runs of equal attributes as text storages, in order, each a window
// onto its stretch of the storage; -setAttributeRuns: has no effect. Every expectation below was observed on macOS 26.7.3
// and Mac OS X 10.14.4 (x86_64).
#import <AppKit/AppKit.h>
#include <stdio.h>

// The property is declared by the AppKit header; this keeps the test building against an SDK that predates it.
@interface NSTextStorage (AttributeRunsDeclaration)
- (NSArray *)attributeRuns;
- (void)setAttributeRuns:(NSArray *)runs;
@end

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

// A text storage whose -attributesAtIndex:effectiveRange: reports every character as a run of its own, which the
// documentation allows (the range need not be the longest one).
@interface PieceStorage : NSTextStorage {
    NSMutableAttributedString *_backing;
}
@end
@implementation PieceStorage
- (instancetype)initWithAttributedString:(NSAttributedString *)string {
    self = [super init];
    _backing = [string mutableCopy];
    return self;
}
- (void)dealloc {
    [_backing release];
    [super dealloc];
}
- (NSString *)string { return [_backing string]; }
- (NSDictionary *)attributesAtIndex:(NSUInteger)location effectiveRange:(NSRangePointer)range {
    NSDictionary *attributes = [_backing attributesAtIndex:location effectiveRange:NULL];
    if (range != NULL)
        *range = NSMakeRange(location, 1);
    return attributes;
}
- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string {
    [_backing replaceCharactersInRange:range withString:string];
}
- (void)setAttributes:(NSDictionary *)attributes range:(NSRange)range {
    [_backing setAttributes:attributes range:range];
}
@end

int main(void) {
    @autoreleasepool {
        NSFont *plain = [NSFont fontWithName:@"Helvetica" size:12], *bold = [NSFont fontWithName:@"Helvetica-Bold" size:12];
        NSMutableAttributedString *source = [[[NSMutableAttributedString alloc] initWithString:@"Hello " attributes:@{NSFontAttributeName: plain}] autorelease];
        [source appendAttributedString:[[[NSAttributedString alloc] initWithString:@"bold" attributes:@{NSFontAttributeName: bold}] autorelease]];
        // " world" and "!" have equal attributes: one run.
        [source appendAttributedString:[[[NSAttributedString alloc] initWithString:@" world" attributes:@{NSFontAttributeName: plain}] autorelease]];
        [source appendAttributedString:[[[NSAttributedString alloc] initWithString:@"!" attributes:@{NSFontAttributeName: plain}] autorelease]];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString:source];

        if (![storage respondsToSelector:@selector(attributeRuns)]) {
            failures++;
            printf("FAIL NSTextStorage does not answer -attributeRuns\n");
        } else {
            NSArray *runs = [storage attributeRuns];
            CHECK([runs count] == 3, "%lu attribute runs, expected 3", (unsigned long)[runs count]);
            if ([runs count] == 3) {
                NSArray *expected = @[@"Hello ", @"bold", @" world!"];
                NSArray *fonts = @[plain, bold, plain];
                for (NSUInteger i = 0; i < 3; i++) {
                    NSTextStorage *run = runs[i];
                    CHECK([run isKindOfClass:[NSTextStorage class]], "run %lu is a %s", (unsigned long)i, class_getName([run class]));
                    CHECK([[run string] isEqual:expected[i]], "run %lu is '%s'", (unsigned long)i, [[run string] UTF8String]);
                    NSRange effective;
                    NSFont *font = [run attribute:NSFontAttributeName atIndex:0 effectiveRange:&effective];
                    CHECK([font isEqual:fonts[i]] && effective.length == [run length], "run %lu has font %s over %s", (unsigned long)i,
                          [[font description] UTF8String], [NSStringFromRange(effective) UTF8String]);
                }

                // A run is a window onto the storage: changing it changes the storage (observed on macOS 26.7.3 and 10.14.4).
                NSTextStorage *first = runs[0];
                [first replaceCharactersInRange:NSMakeRange(0, 1) withString:@"J"];
                CHECK([[storage string] isEqual:@"Jello bold world!"], "editing a run did not change the storage: '%s'", [[storage string] UTF8String]);
                CHECK([[first string] isEqual:@"Jello "], "the edited run reads '%s'", [[first string] UTF8String]);
                [first replaceCharactersInRange:NSMakeRange(0, 6) withString:@"Hi "];
                CHECK([[storage string] isEqual:@"Hi bold world!"] && [first length] == 3, "a run that shrank: storage '%s', run length %lu",
                      [[storage string] UTF8String], (unsigned long)[first length]);
                // A run does not follow edits made through another one; a fresh read gives the new runs.
                NSArray *after = [storage attributeRuns];
                CHECK([after count] == 3 && [[after[1] string] isEqual:@"bold"], "the runs after the edit: %lu", (unsigned long)[after count]);

                [after[1] addAttribute:NSForegroundColorAttributeName value:[NSColor redColor] range:NSMakeRange(0, 2)];
                CHECK([storage attribute:NSForegroundColorAttributeName atIndex:3 effectiveRange:NULL] != nil, "an attribute added to a run did not reach the storage");
                CHECK([storage attribute:NSForegroundColorAttributeName atIndex:6 effectiveRange:NULL] == nil, "an attribute added to a run went past its range");

                BOOL raised = NO;
                @try {
                    [after[1] replaceCharactersInRange:NSMakeRange(2, 10) withString:@"x"];
                } @catch (NSException *e) {
                    raised = [[e name] isEqual:NSRangeException];
                }
                CHECK(raised, "an edit beyond the run did not raise NSRangeException");
            }

            // A run ends where -attributesAtIndex:effectiveRange: says the attributes stop (observed on macOS 26.7.3 and
            // 10.14.4): a storage that reports one character per range gives one run per character.
            PieceStorage *pieces = [[PieceStorage alloc] initWithAttributedString:source];
            NSArray *pieceRuns = [pieces attributeRuns];
            CHECK([pieceRuns count] == [source length], "a storage reporting one character per range gave %lu runs, expected %lu",
                  (unsigned long)[pieceRuns count], (unsigned long)[source length]);
            CHECK([pieceRuns count] > 0 && [[[pieceRuns lastObject] string] isEqual:@"!"], "its last run is '%s'",
                  [pieceRuns count] > 0 ? [[[pieceRuns lastObject] string] UTF8String] : "(none)");
            [pieces release];

            // An empty storage has no runs; a storage without attributes has one.
            NSTextStorage *empty = [[NSTextStorage alloc] initWithString:@""];
            CHECK([[empty attributeRuns] count] == 0, "an empty storage has %lu runs", (unsigned long)[[empty attributeRuns] count]);
            [empty release];
            NSTextStorage *bare = [[NSTextStorage alloc] initWithString:@"abc"];
            CHECK([[bare attributeRuns] count] == 1 && [[[bare attributeRuns][0] string] isEqual:@"abc"], "a storage without attributes: %lu runs",
                  (unsigned long)[[bare attributeRuns] count]);
            [bare release];

            // QUIRK pin: setting the runs has no effect, whatever is given (observed on macOS 26.7.3 and 10.14.4).
            NSTextStorage *target = [[NSTextStorage alloc] initWithString:@"old text"];
            NSArray *given[] = {
                [storage attributeRuns],
                @[[[[NSAttributedString alloc] initWithString:@"XY"] autorelease]],
                @[@"a plain string"],
                @[],
            };
            for (NSUInteger i = 0; i < sizeof given / sizeof given[0]; i++) {
                [target setAttributeRuns:given[i]];
                CHECK([[target string] isEqual:@"old text"], "after setAttributeRuns: (case %lu) the text is '%s'", (unsigned long)i, [[target string] UTF8String]);
            }
            [target release];
        }
        [storage release];
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
