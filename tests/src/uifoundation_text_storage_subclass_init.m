// Copyright (C) 2026 Lubos Dolezel
//
// An NSTextStorage subclass that overrides the initializers and the four primitive methods: whichever initializer a
// caller uses, the subclass's override of that initializer runs once, and no other initializer of the subclass runs.
// The subclass keeps the text in a storage of its own, put there by its initializers after the call to super (the
// primitives are counted too: an edit reaches each once). The text storage class itself, and a subclass of its concrete
// class, keep the string and attributes through every initializer, and a subclass of the concrete class sees one
// initializer call as well.
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { kInit, kInitWithString, kInitWithStringAttributes, kInitWithAttributedString, kReplace, kSetAttributes, kCounters };
static int counts[kCounters];
static const char *const counterNames[kCounters] = {
    "init", "initWithString:", "initWithString:attributes:", "initWithAttributedString:", "replaceCharacters", "setAttributes",
};

@interface CountingStorage : NSTextStorage {
    NSMutableAttributedString *_backing;
}
@end

@implementation CountingStorage

- (NSMutableAttributedString *)backing {
    if (_backing == nil)
        _backing = [NSMutableAttributedString new];
    return _backing;
}

- (instancetype)init {
    counts[kInit]++;
    return [super init];
}

- (instancetype)initWithString:(NSString *)string {
    counts[kInitWithString]++;
    self = [super initWithString:string];
    [[self backing] replaceCharactersInRange:NSMakeRange(0, 0) withString:string];
    return self;
}

- (instancetype)initWithString:(NSString *)string attributes:(NSDictionary *)attributes {
    counts[kInitWithStringAttributes]++;
    self = [super initWithString:string attributes:attributes];
    [[self backing] appendAttributedString:[[[NSAttributedString alloc] initWithString:string attributes:attributes] autorelease]];
    return self;
}

- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString {
    counts[kInitWithAttributedString]++;
    self = [super initWithAttributedString:attributedString];
    [[self backing] appendAttributedString:attributedString];
    return self;
}

- (void)dealloc {
    [_backing release];
    [super dealloc];
}

- (NSString *)string {
    return [[self backing] string];
}

- (NSDictionary *)attributesAtIndex:(NSUInteger)location effectiveRange:(NSRangePointer)range {
    return [[self backing] attributesAtIndex:location effectiveRange:range];
}

- (void)replaceCharactersInRange:(NSRange)range withString:(NSString *)string {
    counts[kReplace]++;
    [self beginEditing];
    [[self backing] replaceCharactersInRange:range withString:string];
    [self edited:NSTextStorageEditedCharacters range:range changeInLength:(NSInteger)[string length] - (NSInteger)range.length];
    [self endEditing];
}

- (void)setAttributes:(NSDictionary *)attributes range:(NSRange)range {
    counts[kSetAttributes]++;
    [self beginEditing];
    [[self backing] setAttributes:attributes range:range];
    [self edited:NSTextStorageEditedAttributes range:range changeInLength:0];
    [self endEditing];
}

@end

static void expectOnly(const char *what, int entry) {
    int total = 0;
    for (int i = kInit; i <= kInitWithAttributedString; i++)
        total += counts[i];
    CHECK(counts[entry] == 1, "%s: %s ran %d times", what, counterNames[entry], counts[entry]);
    CHECK(total == 1, "%s: %d subclass initializers ran (init %d, string %d, string+attributes %d, attributed string %d)", what, total,
          counts[kInit], counts[kInitWithString], counts[kInitWithStringAttributes], counts[kInitWithAttributedString]);
}

static void tryBlock(const char *what, void (^block)(void)) {
    @try {
        block();
    } @catch (NSException *e) {
        failures++;
        printf("FAIL %s raised %s: %s\n", what, [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

// A subclass of the concrete class, made at run time, whose initializers count themselves and call super: the
// concrete class is a member of the class cluster and the one a plain NSTextStorage allocation gives.
static int concreteCounts[4];
static Class makeConcreteSubclass(void) {
    Class concrete = NSClassFromString(@"NSTextStorage_concrete");
    if (concrete == Nil)
        return Nil;
    Class sub = objc_allocateClassPair(concrete, "CountingConcreteStorage", 0);
    SEL selectors[4] = {@selector(init), @selector(initWithString:), @selector(initWithString:attributes:), @selector(initWithAttributedString:)};
    for (int i = 0; i < 4; i++) {
        SEL selector = selectors[i];
        IMP original = class_getMethodImplementation(concrete, selector);
        IMP counting;
        switch (i) {
        case 0:
            counting = imp_implementationWithBlock(^id(id self) { concreteCounts[0]++; return ((id(*)(id, SEL))original)(self, selector); });
            break;
        case 1:
        case 3:
            counting = imp_implementationWithBlock(^id(id self, id a) { concreteCounts[i]++; return ((id(*)(id, SEL, id))original)(self, selector, a); });
            break;
        default:
            counting = imp_implementationWithBlock(^id(id self, id a, id b) { concreteCounts[2]++; return ((id(*)(id, SEL, id, id))original)(self, selector, a, b); });
            break;
        }
        class_addMethod(sub, selector, counting, method_getTypeEncoding(class_getInstanceMethod(concrete, selector)));
    }
    objc_registerClassPair(sub);
    return sub;
}

int main(void) {
    @autoreleasepool {
        NSDictionary *bold = @{NSFontAttributeName: [NSFont boldSystemFontOfSize:13]};
        NSAttributedString *source = [[[NSAttributedString alloc] initWithString:@"world" attributes:bold] autorelease];

        tryBlock("init", ^{
            memset(counts, 0, sizeof counts);
            CountingStorage *s = [[CountingStorage alloc] init];
            expectOnly("init", kInit);
            CHECK([s layoutManagers] != nil, "init: the layout manager list was not set up");
            CHECK([[s string] length] == 0, "init: the string is %lu long", (unsigned long)[[s string] length]);
            memset(counts, 0, sizeof counts);
            [s replaceCharactersInRange:NSMakeRange(0, 0) withString:@"abc"];
            CHECK(counts[kReplace] == 1, "replaceCharactersInRange:withString: reached the primitive %d times", counts[kReplace]);
            [s addAttributes:bold range:NSMakeRange(1, 1)];
            CHECK(counts[kSetAttributes] >= 1, "addAttributes:range: never reached setAttributes:range:");
            CHECK([[s string] isEqual:@"abc"], "the string is '%s'", [[s string] UTF8String]);
            CHECK([s attribute:NSFontAttributeName atIndex:1 effectiveRange:NULL] != nil, "the bold attribute is missing");
            [s release];
        });

        tryBlock("initWithString:", ^{
            memset(counts, 0, sizeof counts);
            CountingStorage *s = [[CountingStorage alloc] initWithString:@"hello"];
            expectOnly("initWithString:", kInitWithString);
            CHECK([s layoutManagers] != nil, "initWithString:: the layout manager list was not set up");
            CHECK([[s string] isEqual:@"hello"], "initWithString: gave '%s'", [[s string] UTF8String]);
            [s release];
        });

        tryBlock("initWithString:attributes:", ^{
            memset(counts, 0, sizeof counts);
            CountingStorage *s = [[CountingStorage alloc] initWithString:@"hello" attributes:bold];
            expectOnly("initWithString:attributes:", kInitWithStringAttributes);
            CHECK([s layoutManagers] != nil, "initWithString:attributes:: the layout manager list was not set up");
            CHECK([[s string] isEqual:@"hello"], "initWithString:attributes: gave '%s'", [[s string] UTF8String]);
            CHECK([s attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL] != nil, "initWithString:attributes: lost the attributes");
            [s release];
        });

        tryBlock("initWithAttributedString:", ^{
            memset(counts, 0, sizeof counts);
            CountingStorage *s = [[CountingStorage alloc] initWithAttributedString:source];
            expectOnly("initWithAttributedString:", kInitWithAttributedString);
            CHECK([s layoutManagers] != nil, "initWithAttributedString:: the layout manager list was not set up");
            CHECK([[s string] isEqual:@"world"], "initWithAttributedString: gave '%s'", [[s string] UTF8String]);
            CHECK([s attribute:NSFontAttributeName atIndex:4 effectiveRange:NULL] != nil, "initWithAttributedString: lost the attributes");
            [s release];
        });

        // The text storage class itself.
        tryBlock("NSTextStorage", ^{
            NSTextStorage *plain = [[NSTextStorage alloc] init];
            CHECK([plain length] == 0, "init: length %lu", (unsigned long)[plain length]);
            [plain release];
            plain = [[NSTextStorage alloc] initWithString:@"abc"];
            CHECK([[plain string] isEqual:@"abc"], "initWithString: '%s'", [[plain string] UTF8String]);
            [plain release];
            plain = [[NSTextStorage alloc] initWithString:@"abc" attributes:bold];
            CHECK([[plain string] isEqual:@"abc"] && [plain attribute:NSFontAttributeName atIndex:2 effectiveRange:NULL] != nil,
                  "initWithString:attributes: dropped the string or the attributes");
            [plain release];
            plain = [[NSTextStorage alloc] initWithAttributedString:source];
            NSRange effective;
            CHECK([[plain string] isEqual:@"world"] && [plain attribute:NSFontAttributeName atIndex:0 effectiveRange:&effective] != nil &&
                  effective.length == 5, "initWithAttributedString: dropped the string or the attributes");
            [plain release];
        });

        // A subclass of the concrete class.
        tryBlock("concrete subclass", ^{
            Class sub = makeConcreteSubclass();
            if (sub == Nil) {
                failures++;
                printf("FAIL there is no concrete text storage class to subclass\n");
                return;
            }
            const char *names[4] = {"init", "initWithString:", "initWithString:attributes:", "initWithAttributedString:"};
            for (int entry = 0; entry < 4; entry++) {
                memset(concreteCounts, 0, sizeof concreteCounts);
                NSTextStorage *s;
                switch (entry) {
                case 0: s = [[sub alloc] init]; break;
                case 1: s = [[sub alloc] initWithString:@"hello"]; break;
                case 2: s = [[sub alloc] initWithString:@"hello" attributes:bold]; break;
                default: s = [[sub alloc] initWithAttributedString:source]; break;
                }
                int total = concreteCounts[0] + concreteCounts[1] + concreteCounts[2] + concreteCounts[3];
                CHECK(concreteCounts[entry] == 1 && total == 1, "concrete subclass, %s: %d of its initializers ran (%d, %d, %d, %d)", names[entry], total,
                      concreteCounts[0], concreteCounts[1], concreteCounts[2], concreteCounts[3]);
                CHECK([[s string] length] == (entry == 0 ? 0 : 5), "concrete subclass, %s: the string is '%s'", names[entry], [[s string] UTF8String]);
                [s release];
            }
        });
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
