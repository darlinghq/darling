// Copyright (C) 2026 Lubos Dolezel
//
// Who owns an object stored in an instance variable that has no accessor: through key-value
// coding (Foundation), through object_setIvar() (the runtime), and as a nib outlet connected to a
// file's owner without a setter (AppKit).
//
// - setValue:forKey: falls back to the instance variable (_key or key) when the class has no
//   accessor and +accessInstanceVariablesDirectly is YES, retaining the new value and releasing
//   the old one (Key-Value Coding Programming Guide, accessor search pattern).
// - object_setIvar() follows the declared ownership of the instance variable: it retains for a
//   strong one (a class compiled with ARC) and only assigns for an unretained one or one of a class
//   with manually managed instance variables (runtime reference).
// - A nib outlet without a setter is connected with that same ownership, and no setValue:forKey:
//   is sent to the owner.
//
// The expected values were observed with this program's checks on macOS 10.14.4 (x86_64; the
// key-value coding and runtime parts on i386 too) and 26.7.3.
//
// Build: nib_outlet_ownership.m without ARC and nib_outlet_ownership_arc.m with -fobjc-arc, linked
// together with Cocoa. usage: nib_outlet_ownership <tests/preferencepanes, the directory with Main.nib>
// (Main.nib's file's owner has the outlets _window, _initialKeyView, _firstKeyView and _lastKeyView.)
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

static int gFailures;
#define CHECK(cond, ...) do { \
	if (cond) printf("PASS: %s\n", #cond); \
	else { gFailures++; printf("FAIL: %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static NSMutableArray *gLog;

// Manually managed instance variables and no accessors; logs the key-value coding it receives
@interface PlainOutletOwner : NSObject
{
	NSWindow *_window;
	NSView *_initialKeyView, *_firstKeyView, *_lastKeyView;
}
@end
@implementation PlainOutletOwner
- (void)setValue:(id)value forKey:(NSString *)key
{
	[gLog addObject:key];
	[super setValue:value forKey:key];
}
@end

static long RC(id o) { return (long)CFGetRetainCount((CFTypeRef)o); }

static id IvarValue(id obj, const char *name)
{
	return object_getIvar(obj, class_getInstanceVariable(object_getClass(obj), name));
}

static void TestKeyValueCoding(NSString *key)
{
	PlainOutletOwner *owner = [PlainOutletOwner new];
	NSView *a = [[NSView alloc] initWithFrame:NSZeroRect], *b = [[NSView alloc] initWithFrame:NSZeroRect];
	long a0 = RC(a), b0 = RC(b);
	@autoreleasepool { [owner setValue:a forKey:key]; }
	CHECK(IvarValue(owner, "_firstKeyView") == a, "setValue:forKey:%s stores into _firstKeyView", [key UTF8String]);
	CHECK(RC(a) == a0 + 1, "setValue:forKey:%s retains the value: %ld, was %ld", [key UTF8String], RC(a), a0);
	@autoreleasepool { [owner setValue:a forKey:key]; }
	CHECK(RC(a) == a0 + 1, "setValue:forKey:%s with the same value keeps one reference: %ld", [key UTF8String], RC(a));
	@autoreleasepool { [owner setValue:b forKey:key]; }
	CHECK(RC(a) == a0 && RC(b) == b0 + 1, "setValue:forKey:%s releases the old value: old %ld (was %ld), new %ld (was %ld)", [key UTF8String], RC(a), a0, RC(b), b0);
	@autoreleasepool { [owner setValue:nil forKey:key]; }
	CHECK(RC(b) == b0 && IvarValue(owner, "_firstKeyView") == nil, "setValue:nil forKey:%s releases the value: %ld", [key UTF8String], RC(b));
	[a release];
	[b release];
	[owner release];
}

static void TestSetIvar(Class cls, BOOL retains, const char *what)
{
	id owner = [cls new];
	NSView *v = [[NSView alloc] initWithFrame:NSZeroRect];
	Ivar ivar = class_getInstanceVariable(cls, "_firstKeyView");
	long before = RC(v);
	object_setIvar(owner, ivar, v);
	CHECK(RC(v) == before + (retains ? 1 : 0), "object_setIvar on %s %s: %ld, was %ld", what, retains ? "retains" : "does not retain", RC(v), before);
	object_setIvar(owner, ivar, nil);
	CHECK(RC(v) == before, "storing nil with object_setIvar on %s: %ld", what, RC(v));
	[v release];
	[owner release];
}

struct Counts { long window, initialKey, firstKey, lastKey; };

// Loads Main.nib with `owner` as its file's owner. The owner and the nib objects are leaked: only
// the references the connections took are of interest.
static BOOL LoadWithOwner(NSString *dir, id owner, struct Counts *out)
{
	NSArray *objects = nil;
	@autoreleasepool {
		NSData *data = [NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:@"Main.nib"]];
		NSNib *nib = [[[NSNib alloc] initWithNibData:data bundle:nil] autorelease];
		if (![nib instantiateWithOwner:owner topLevelObjects:&objects])
			return NO;
		[objects retain];
	}
	id w = IvarValue(owner, "_window"), k1 = IvarValue(owner, "_initialKeyView"), k2 = IvarValue(owner, "_firstKeyView"), k3 = IvarValue(owner, "_lastKeyView");
	if (!w || !k1 || !k2 || !k3)
		return NO;
	*out = (struct Counts){ RC(w), RC(k1), RC(k2), RC(k3) };
	[w orderOut:nil];
	return YES;
}

static void CheckCounts(const char *what, struct Counts got, struct Counts plain, long extra)
{
	CHECK(got.window == plain.window + extra && got.initialKey == plain.initialKey + extra &&
		got.firstKey == plain.firstKey + extra && got.lastKey == plain.lastKey + extra,
		"%s owner: outlets %ld %ld %ld %ld, %ld more than a manually managed owner's %ld %ld %ld %ld expected", what,
		got.window, got.initialKey, got.firstKey, got.lastKey, extra, plain.window, plain.initialKey, plain.firstKey, plain.lastKey);
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc < 2) { fprintf(stderr, "usage: nib_outlet_ownership <directory with Main.nib>\n"); return 2; }
		setvbuf(stdout, NULL, _IONBF, 0);
		gLog = [NSMutableArray new];
		NSString *dir = [NSString stringWithUTF8String:argv[1]];
		Class strong = NSClassFromString(@"StrongOutletOwner"), unretained = NSClassFromString(@"UnretainedOutletOwner");
		CHECK(strong && unretained, "the ARC owner classes are linked in (nib_outlet_ownership_arc.m)");

		CHECK([PlainOutletOwner accessInstanceVariablesDirectly], "accessInstanceVariablesDirectly is YES by default");
		TestKeyValueCoding(@"firstKeyView");
		TestKeyValueCoding(@"_firstKeyView");

		TestSetIvar([PlainOutletOwner class], NO, "a manually managed instance variable");
		if (strong && unretained) {
			TestSetIvar(strong, YES, "a strong instance variable");
			TestSetIvar(unretained, NO, "an unretained instance variable");
		}

		[NSApplication sharedApplication];
		struct Counts plain, got;
		[gLog removeAllObjects];
		BOOL loaded = LoadWithOwner(dir, [PlainOutletOwner new], &plain);
		CHECK(loaded, "Main.nib loads and connects the four outlets of a manually managed owner");
		CHECK([gLog count] == 0, "the nib sends no setValue:forKey: to an owner without setters: %s", [[gLog componentsJoinedByString:@" "] UTF8String]);
		if (loaded && strong && unretained) {
			CHECK(LoadWithOwner(dir, [strong new], &got), "Main.nib loads with a strong owner");
			CheckCounts("strong", got, plain, 1);
			CHECK(LoadWithOwner(dir, [unretained new], &got), "Main.nib loads with an unretained owner");
			CheckCounts("unretained", got, plain, 0);
		}
	}
	printf(gFailures ? "FAILED: %d\n" : "ALL PASSED\n", gFailures);
	return gFailures != 0;
}
