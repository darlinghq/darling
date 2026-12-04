// UIFoundation's NSAttributeDictionary must answer the methods that frameworks outside UIFoundation send it
// (+emptyAttributeDictionary, +newWithDictionary:, -newWithKey:object:) and behave as an
// NSDictionary, including the primitive initializer. The +emptyAttributeDictionary/+newWithDictionary: QUIRK cases
// were observed black-box on macOS 26.7.3 and 10.14.4; -newWithKey:object: was observed on the same systems (it has no class method).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

int main(void)
{
    @autoreleasepool {
        void *h = dlopen("/System/Library/PrivateFrameworks/UIFoundation.framework/Versions/A/UIFoundation", RTLD_NOW);
        expect(h != NULL, "UIFoundation loads");
        Class c = NSClassFromString(@"NSAttributeDictionary");
        expect(c != Nil, "NSAttributeDictionary exists");
        if (c == Nil) return 1;
        expect([c respondsToSelector:@selector(emptyAttributeDictionary)], "+emptyAttributeDictionary is implemented");
        expect([c respondsToSelector:@selector(newWithDictionary:)], "+newWithDictionary: is implemented");
        if (failures) return 1;

        NSDictionary *empty = [c performSelector:@selector(emptyAttributeDictionary)];
        expect([empty isKindOfClass:[NSDictionary class]], "the empty instance is an NSDictionary");
        expect([empty count] == 0, "the empty instance is empty");
        expect([c performSelector:@selector(emptyAttributeDictionary)] == empty, "the empty instance is shared");

        NSDictionary *source = @{ @"NSFont": @"f", @"NSColor": @"c" };
        NSDictionary *made = [c performSelector:@selector(newWithDictionary:) withObject:source];
        expect([made isKindOfClass:[NSDictionary class]], "newWithDictionary: returns an NSDictionary");
        expect([made count] == 2, "newWithDictionary: keeps both entries");
        expect([[made objectForKey:@"NSFont"] isEqual:@"f"], "newWithDictionary: keeps the values");
        expect([made isEqualToDictionary:source], "newWithDictionary: equals its source");
        NSUInteger seen = 0;
        for (id key in made) { (void)key; seen++; }
        expect(seen == 2, "fast enumeration visits every key");
        id same = [made copy];
        expect(same == made, "copy returns the same immutable instance");
        [same release];
        [made release];
        NSMutableDictionary *mutableSource = [NSMutableDictionary dictionaryWithDictionary:source];
        NSDictionary *isolated = [c performSelector:@selector(newWithDictionary:) withObject:mutableSource];
        [mutableSource setObject:@"x" forKey:@"later"];
        expect([isolated count] == 2, "mutating the source after newWithDictionary: does not change the result");
        [isolated release];
        NSDictionary *none = [c performSelector:@selector(newWithDictionary:) withObject:nil];
        expect([none count] == 0, "newWithDictionary:nil gives an empty dictionary");
        // QUIRK: nil, an empty dictionary and an empty mutable dictionary all answer the shared empty instance.
        expect(none == empty, "QUIRK: newWithDictionary:nil is the shared empty instance");
        [none release];
        NSDictionary *noneLiteral = [c performSelector:@selector(newWithDictionary:) withObject:@{}];
        expect(noneLiteral == empty, "QUIRK: newWithDictionary:@{} is the shared empty instance");
        [noneLiteral release];
        NSDictionary *noneMutable = [c performSelector:@selector(newWithDictionary:) withObject:[NSMutableDictionary dictionary]];
        expect(noneMutable == empty, "QUIRK: an empty mutable dictionary gives the shared empty instance");
        [noneMutable release];
        NSDictionary *forCopy = [c performSelector:@selector(newWithDictionary:) withObject:source];
        NSMutableDictionary *mc = [forCopy mutableCopy];
        [mc setObject:@"x" forKey:@"later"];
        expect([mc count] == 3, "mutableCopy of the instance is a mutable dictionary");
        [mc release];
        [forCopy release];

        // The NSDictionary primitive -initWithObjects:forKeys:count: must exist: these three paths funnel into it.
        NSDictionary *viaInit = [[c alloc] initWithDictionary:source];
        expect([viaInit isEqualToDictionary:source], "-initWithDictionary: copies the entries");
        [viaInit release];
        NSDictionary *viaFactory = [c dictionaryWithObject:@"v" forKey:@"k"];
        expect([viaFactory count] == 1 && [[viaFactory objectForKey:@"k"] isEqual:@"v"], "+dictionaryWithObject:forKey: works");
        NSDictionary *attrs = [c performSelector:@selector(newWithDictionary:) withObject:source];
        NSData *archived = [NSKeyedArchiver archivedDataWithRootObject:attrs];
        NSDictionary *decoded = [NSKeyedUnarchiver unarchiveObjectWithData:archived];
        expect([decoded isEqualToDictionary:source], "a keyed archive round trip keeps the entries");
        [attrs release];

        // QUIRK: -newWithKey:object: exists as an instance method only (macOS 26.7.3 and 10.14.4, black-box observation).
        expect(![c respondsToSelector:@selector(newWithKey:object:)], "there is no +newWithKey:object:");
        expect([empty respondsToSelector:@selector(newWithKey:object:)], "-newWithKey:object: is implemented");
        NSDictionary *single = [empty performSelector:@selector(newWithKey:object:) withObject:@"NSFont" withObject:@"f1"];
        expect([single isKindOfClass:c] && [single count] == 1 && [[single objectForKey:@"NSFont"] isEqual:@"f1"],
               "-newWithKey:object: on emptyAttributeDictionary creates a single-entry dictionary");
        expect([empty count] == 0, "-newWithKey:object: leaves the shared empty instance empty");
        NSDictionary *added = [single performSelector:@selector(newWithKey:object:) withObject:@"NSColor" withObject:@"c1"];
        expect([added count] == 2 && [[added objectForKey:@"NSFont"] isEqual:@"f1"] && [[added objectForKey:@"NSColor"] isEqual:@"c1"],
               "-newWithKey:object: adds a key without mutating the receiver");
        expect([single count] == 1, "-newWithKey:object: leaves receiver unchanged");
        NSDictionary *updated = [added performSelector:@selector(newWithKey:object:) withObject:@"NSFont" withObject:@"f2"];
        expect([updated count] == 2 && [[updated objectForKey:@"NSFont"] isEqual:@"f2"],
               "-newWithKey:object: replaces an existing key");
        expect([[added objectForKey:@"NSFont"] isEqual:@"f1"], "-newWithKey:object: leaves the receiver's values unchanged");
        // Not observed on the system class (it leaves a nil object undefined): this implementation removes the key.
        NSDictionary *removedAbsent = [updated performSelector:@selector(newWithKey:object:) withObject:@"MissingKey" withObject:nil];
        expect([removedAbsent count] == 2 && [removedAbsent isEqualToDictionary:updated],
               "-newWithKey:object:nil for an absent key keeps existing entries");
        [removedAbsent release];
        NSDictionary *removed = [updated performSelector:@selector(newWithKey:object:) withObject:@"NSColor" withObject:nil];
        expect([removed count] == 1 && [removed objectForKey:@"NSColor"] == nil && [[removed objectForKey:@"NSFont"] isEqual:@"f2"],
               "-newWithKey:object:nil removes the key");
        NSDictionary *emptied = [removed performSelector:@selector(newWithKey:object:) withObject:@"NSFont" withObject:nil];
        expect(emptied == empty, "-newWithKey:object:nil removing the last key returns the shared empty instance");
        NSUInteger rcBefore = [single retainCount];
        NSDictionary *nilKeyInst = [single performSelector:@selector(newWithKey:object:) withObject:nil withObject:@"x"];
        expect(nilKeyInst == single && [single retainCount] == rcBefore + 1,
               "-newWithKey:nil object: returns +1 retained self");
        [nilKeyInst release];

        // A non-NSCopying key raises NSInvalidArgumentException, without leaking the result under MRC.
        NSObject *nonCopying = [[NSObject alloc] init];
        BOOL threwInst = NO;
        @try {
            id bad = [single performSelector:@selector(newWithKey:object:) withObject:nonCopying withObject:@"v"];
            [bad release];
        } @catch (NSException *e) {
            threwInst = [[e name] isEqualToString:NSInvalidArgumentException];
        }
        expect(threwInst, "-newWithKey:object: with non-NSCopying key raises NSInvalidArgumentException");
        [nonCopying release];

        [emptied release];
        [removed release];
        [updated release];
        [added release];
        [single release];
    }
    if (failures) return 1;
    printf("PASS\n");
    return 0;
}
