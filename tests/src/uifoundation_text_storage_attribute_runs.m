// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSTextStorage -attributeRuns (a scripting property): the runs of equal attributes as text storages, in order, and
// -setAttributeRuns: replacing the contents with the runs' text and attributes.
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
// documentation allows (the range need not be the longest one); -attributeRuns must still give the longest runs.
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
            }

            // Runs the storage reports in pieces are still the longest runs.
            PieceStorage *pieces = [[PieceStorage alloc] initWithAttributedString:source];
            NSArray *pieceRuns = [pieces attributeRuns];
            CHECK([pieceRuns count] == 3, "a storage reporting one character per range gave %lu runs, expected 3", (unsigned long)[pieceRuns count]);
            CHECK([pieceRuns count] > 2 && [[pieceRuns[2] string] isEqual:@" world!"], "its last run is '%s'",
                  [pieceRuns count] > 2 ? [[pieceRuns[2] string] UTF8String] : "(none)");
            [pieces release];

            // Setting the runs replaces the contents with theirs.
            NSArray *runs2 = [storage attributeRuns];
            NSTextStorage *target = [[NSTextStorage alloc] initWithString:@"old text"];
            [target setAttributeRuns:@[runs2[1], runs2[0], [[[NSAttributedString alloc] initWithString:@"."] autorelease]]];
            CHECK([[target string] isEqual:@"boldHello ."], "after setAttributeRuns: the text is '%s'", [[target string] UTF8String]);
            CHECK([[target attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL] isEqual:bold], "the first run lost its font");
            CHECK([[target attribute:NSFontAttributeName atIndex:4 effectiveRange:NULL] isEqual:plain], "the second run lost its font");
            CHECK([[target attributeRuns] count] == 3, "the target has %lu runs", (unsigned long)[[target attributeRuns] count]);

            [target setAttributeRuns:@[]];
            CHECK([target length] == 0, "setting no runs left %lu characters", (unsigned long)[target length]);
            CHECK([[target attributeRuns] count] == 0, "an empty storage has %lu runs", (unsigned long)[[target attributeRuns] count]);

            BOOL raised = NO;
            @try {
                [target setAttributeRuns:@[@"not an attributed string"]];
            } @catch (NSException *e) {
                raised = [[e name] isEqual:NSInvalidArgumentException];
            }
            CHECK(raised, "a run that is not an attributed string did not raise NSInvalidArgumentException");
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
