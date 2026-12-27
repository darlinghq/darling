// SPDX-License-Identifier: GPL-3.0-only
// The program of the libobjc suite (libobjc_run.sh), built with manual reference counting. It is built for our libobjc under our dyld and for
// the host's Apple libobjc, and the two outputs must be equal. The other builds (ARC, dylibs, dlopen only) are in libobjc_modes.m.
#include "libobjc_run.h"
#include <objc/NSObject.h>
#include <objc/message.h>
#include <objc/runtime.h>

// ---------------------------------------------------------------------------------------------------------------------------------
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *);
void arc_run(void);
void exceptions_run(id lock);
int early_marker(void);
int chain_touch_A(void);

@interface T_Obj : NSObject {
	int tag;
}
- (id)initWithTag:(int)t;
- (int)tag;
@end
@implementation T_Obj
- (id)initWithTag:(int)t { self = [super init]; tag = t; return self; }
- (int)tag { return tag; }
- (void)dealloc { out("dealloc T_Obj %d\n", tag); [super dealloc]; }
@end

// ---- categories ---------------------------------------------------------------------------------------------------------------
@interface T_Base : NSObject
- (const char *)who;
+ (const char *)kind;
@end
@implementation T_Base
- (const char *)who { return "base"; }
+ (const char *)kind { return "class-base"; }
@end
@interface T_Base (Extra)
- (const char *)extra;
@end
@implementation T_Base (Extra)
- (const char *)extra { return "extra"; }
@end
@interface T_Sub : T_Base
@end
@implementation T_Sub
- (const char *)who { return "sub"; }
@end

// ---- +load and constructors ---------------------------------------------------------------------------------------------------
static int g_load_a, g_load_b, g_load_cat, g_ctor;
@interface T_Load_A : NSObject
@end
@implementation T_Load_A
+ (void)load { g_load_a++; out("load T_Load_A ctor_ran=%d\n", g_ctor); }
@end
@interface T_Load_B : T_Load_A
@end
@implementation T_Load_B
+ (void)load { g_load_b++; out("load T_Load_B ctor_ran=%d\n", g_ctor); }
@end
@interface T_Load_A (Cat)
@end
@implementation T_Load_A (Cat)
+ (void)load { g_load_cat++; out("load T_Load_A(Cat) ctor_ran=%d\n", g_ctor); }
@end
__attribute__((constructor)) static void ctor(void) { g_ctor++; out("constructor\n"); }

// ---- +initialize ------------------------------------------------------------------------------------------------------------
static volatile int g_init_begin, g_init_done, g_init_count, g_init_super_count;
@interface T_InitBase : NSObject
+ (int)ping;
@end
@implementation T_InitBase
+ (void)initialize
{
	if (self == [T_InitBase class]) {
		g_init_super_count++;
		out("initialize T_InitBase\n");
	}
}
+ (int)ping { return 1; }
@end
@interface T_Init : T_InitBase
+ (int)pingSlow;
@end
@implementation T_Init
+ (void)initialize
{
	[super initialize];
	if (self == [T_Init class]) {
		g_init_count++;
		g_init_begin = 1;
		out("initialize T_Init begin\n");
		nap(300 * 1000 * 1000);
		g_init_done = 1;
		out("initialize T_Init end\n");
	}
}
+ (int)pingSlow { return g_init_done; }
@end

static volatile int g_b_entered_during, g_b_saw_done;
static void *init_thread_a(void *p) { (void)p; (void)[T_Init pingSlow]; return 0; }
static void *init_thread_b(void *p)
{
	(void)p;
	while (!g_init_begin) nap(1000 * 1000);
	g_b_entered_during = !g_init_done;
	g_b_saw_done = [T_Init pingSlow];
	return 0;
}

// ---- @synchronized ------------------------------------------------------------------------------------------------------------------
static id g_lock;
static volatile int g_counter;
static void *sync_thread(void *p)
{
	(void)p;
	for (int i = 0; i < 400; i++) {
		@synchronized(g_lock) {
			int t = g_counter;
			if ((i & 15) == 0) nap(1000);
			@synchronized(g_lock) { g_counter = t + 1; } // the same thread locks again
		}
	}
	return 0;
}

// ---- message sends ------------------------------------------------------------------------------------------------------------------
typedef struct { double x, y; } Pt2;
typedef struct { long a, b, c, d, e; } Big;
typedef struct { char a; short b; int c; } Mid;
@interface T_Num : NSObject
- (Pt2)pt:(double)s;
- (Big)big:(long)s;
- (Mid)mid;
- (double)half:(double)v;
- (float)third:(float)v;
- (int)sum:(int)n, ...;
- (int)base;
@end
@implementation T_Num
- (Pt2)pt:(double)s { Pt2 p = { s * 1.5, s * 2.5 }; return p; }
- (Big)big:(long)s { Big b = { s, s + 1, s + 2, s + 3, s + 4 }; return b; }
- (Mid)mid { Mid m = { 'q', -7, 100000 }; return m; }
- (double)half:(double)v { return v / 2; }
- (float)third:(float)v { return v / 4; }
- (int)sum:(int)n, ... {
	va_list ap;
	va_start(ap, n);
	int s = 0;
	for (int i = 0; i < n; i++) s += va_arg(ap, int);
	va_end(ap);
	return s;
}
- (int)base { return 10; }
@end
@interface T_NumSub : T_Num
@end
@implementation T_NumSub
- (int)base { return [super base] + 1; }
@end

// ---- method resolution (message forwarding needs Foundation's handler, so it is not tried) -----------------------------------------------
@interface T_Res : NSObject
- (int)resolved;
@end
static int resolved_impl(id self, SEL _cmd) { (void)self; (void)_cmd; return 66; }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wincomplete-implementation"
@implementation T_Res
+ (BOOL)resolveInstanceMethod:(SEL)s
{
	if (s == @selector(resolved)) {
		class_addMethod(self, s, (IMP)resolved_impl, "i@:");
		return YES;
	}
	return [super resolveInstanceMethod:s];
}
@end
#pragma clang diagnostic pop

// ---- main ---------------------------------------------------------------------------------------------------------------------------------
static char g_key1, g_key2;

static volatile int g_idle_stop;
static void *idle_thread(void *p)
{
	(void)p;
	while (!g_idle_stop) nap(1000 * 1000);
	return 0;
}

static void *pop_thread(void *tok)
{
	objc_autoreleasePoolPop(tok);
	return 0;
}

int main(int argc, char **argv)
{
	// "badpop": a pool pushed here and popped by another thread is a fatal error, and it is found by comparing thread identities
	if (argc > 1 && !strcmp(argv[1], "badpop")) {
		void *tok = objc_autoreleasePoolPush();
		pthread_t t;
		pthread_create(&t, 0, pop_thread, tok);
		pthread_join(t, 0);
		out("badpop: survived\n");
		return 0;
	}
	// "cache": many classes with many methods, each called, so method caches grow and their old buckets become garbage that has to be freed
	if (argc > 1 && !strcmp(argv[1], "cache")) {
		long sum = 0;
		pthread_t idle; // a second thread: the scan for readers looks at every other thread and must skip only its own
		pthread_create(&idle, 0, idle_thread, 0);
		for (int c = 0; c < 400; c++) {
			char name[32];
			snprintf(name, sizeof name, "T_Cache%d", c);
			Class k = objc_allocateClassPair([NSObject class], name, 0);
			SEL sels[48];
			for (int m = 0; m < 48; m++) {
				char sn[32];
				snprintf(sn, sizeof sn, "cacheMethod%d", m);
				sels[m] = sel_registerName(sn);
				class_addMethod(k, sels[m], (IMP)resolved_impl, "i@:");
			}
			objc_registerClassPair(k);
			id o = [[k alloc] init];
			for (int m = 0; m < 48; m++) sum += ((int (*)(id, SEL))objc_msgSend)(o, sels[m]);
			[o release];
		}
		g_idle_stop = 1;
		pthread_join(idle, 0);
		out("cache: sum=%ld\n", sum);
		return 0;
	}
	out("main: early=%d chain=%d\n", early_marker(), chain_touch_A());
	out("main: constructors=%d loads=%d,%d,%d\n", g_ctor, g_load_a, g_load_b, g_load_cat);

	// alloc, init, retain, release, dealloc
	T_Obj *o = [[T_Obj alloc] initWithTag:1];
	out("rc: %lu\n", (unsigned long)[o retainCount]);
	[o retain];
	out("rc: %lu\n", (unsigned long)[o retainCount]);
	[o release];
	out("rc: %lu\n", (unsigned long)[o retainCount]);
	out("tag=%d class=%s super=%s\n", [o tag], class_getName(object_getClass(o)), class_getName(class_getSuperclass(object_getClass(o))));
	[o release];
	out("rc: released\n");

	// autorelease pool order: last in, first out
	@autoreleasepool {
		for (int i = 1; i <= 3; i++) [[[T_Obj alloc] initWithTag:10 + i] autorelease];
		@autoreleasepool {
			[[[T_Obj alloc] initWithTag:20] autorelease];
			out("pool: inner\n");
		}
		out("pool: outer\n");
	}
	out("pool: done\n");

	// categories
	T_Sub *s = [T_Sub new];
	out("cat: %s %s %s %s\n", [s who], [s extra], [T_Sub kind], class_respondsToSelector([T_Sub class], @selector(extra)) ? "responds" : "no");
	[s release];

	// +initialize once, and a second thread waits for it
	pthread_t ta, tb;
	pthread_create(&tb, 0, init_thread_b, 0);
	pthread_create(&ta, 0, init_thread_a, 0);
	pthread_join(ta, 0);
	pthread_join(tb, 0);
	out("initialize: count=%d super=%d b_entered_during_init=%d b_saw_done=%d\n", g_init_count, g_init_super_count, g_b_entered_during, g_b_saw_done);
	(void)[T_Init ping];
	out("initialize: count_after=%d\n", g_init_count);

	// @synchronized from two threads
	g_lock = [NSObject new];
	pthread_t t1, t2;
	pthread_create(&t1, 0, sync_thread, 0);
	pthread_create(&t2, 0, sync_thread, 0);
	pthread_join(t1, 0);
	pthread_join(t2, 0);
	out("sync: counter=%d\n", g_counter);

	// weak references
	{
		T_Obj *w = [[T_Obj alloc] initWithTag:30];
		__weak T_Obj *wr = w;
		@autoreleasepool { out("weak: before=%d\n", wr != nil); }
		[w release];
		out("weak: after=%d\n", wr == nil);
	}

	// associated objects
	{
		T_Obj *host = [[T_Obj alloc] initWithTag:40];
		T_Obj *v1 = [[T_Obj alloc] initWithTag:41];
		objc_setAssociatedObject(host, &g_key1, v1, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[v1 release];
		out("assoc: get=%d\n", [(T_Obj *)objc_getAssociatedObject(host, &g_key1) tag]);
		T_Obj *v2 = [[T_Obj alloc] initWithTag:42];
		objc_setAssociatedObject(host, &g_key1, v2, OBJC_ASSOCIATION_RETAIN);
		[v2 release];
		out("assoc: replaced=%d\n", [(T_Obj *)objc_getAssociatedObject(host, &g_key1) tag]);
		objc_setAssociatedObject(host, &g_key2, host, OBJC_ASSOCIATION_ASSIGN);
		out("assoc: assign=%d none=%d\n", objc_getAssociatedObject(host, &g_key2) == host, objc_getAssociatedObject(host, &g_key1 + 4) == nil);
		[host release];
		out("assoc: done\n");
	}

	// struct returns, floating point, variadics, super, nil
	{
		T_Num *n = [T_NumSub new];
		Pt2 p = [n pt:2];
		Big b = [n big:100];
		Mid m = [n mid];
		out("send: pt=%g,%g big=%ld,%ld,%ld,%ld,%ld mid=%c,%d,%d\n", p.x, p.y, b.a, b.b, b.c, b.d, b.e, m.a, m.b, m.c);
		out("send: half=%g third=%g sum=%d base=%d\n", [n half:5.0], (double)[n third:2.0f], [n sum:4, 1, 2, 3, 4], [n base]);
		Big (*bigf)(id, SEL, long) = (Big(*)(id, SEL, long))objc_msgSend;
		Big b2 = bigf(n, @selector(big:), -5);
		out("send: direct big=%ld..%ld\n", b2.a, b2.e);
		T_Num *nil_n = nil;
		Pt2 z = [nil_n pt:3];
		out("send: nil pt=%g,%g half=%g sum=%d\n", z.x, z.y, [nil_n half:1.0], [nil_n sum:1, 1]);
		[n release];
	}

	// method resolution
	{
		T_Res *f = [T_Res new];
		out("res: before=%d\n", class_respondsToSelector([T_Res class], @selector(resolved)));
		out("res: resolved=%d after=%d\n", [f resolved], class_respondsToSelector([T_Res class], @selector(resolved)));
		[f release];
	}

	// runtime queries and classes made at run time
	{
		out("rt: NSObject=%s nope=%s\n", objc_getClass("NSObject") ? "yes" : "no", objc_lookUpClass("T_Nope") ? "yes" : "no");
		Class c = objc_allocateClassPair([NSObject class], "T_Made", 0);
		class_addMethod(c, sel_registerName("answer"), (IMP)resolved_impl, "i@:");
		objc_registerClassPair(c);
		id made = [[c alloc] init];
		out("rt: made=%s answer=%d size=%zu\n", class_getName(object_getClass(made)), ((int (*)(id, SEL))objc_msgSend)(made, sel_registerName("answer")),
			class_getInstanceSize(c));
		[made release];
		out("rt: sel=%d name=%s\n", sel_registerName("tick") == sel_registerName("tick"), sel_getName(@selector(initWithTag:)));
	}

	// exceptions
	exceptions_run(g_lock);

	// the ARC part
	arc_run();

	// a dylib with classes, loaded by dlopen: its +load runs inside dlopen, its category attaches to NSObject
	if (argc > 1) {
		T_Obj *probe = [[T_Obj alloc] initWithTag:50];
		out("dylib: before respond=%d\n", [probe respondsToSelector:sel_registerName("dylHello")]);
		void *h = dlopen(argv[1], RTLD_NOW);
		out("dylib: dlopen=%s\n", h ? "ok" : "failed");
		if (h) {
			int (*run)(void) = (int (*)(void))dlsym(h, "dyl_run");
			out("dylib: run=%d class=%s\n", run ? run() : -1, objc_getClass("T_Dyl") ? "found" : "missing");
			out("dylib: after respond=%d hello=%d\n", [probe respondsToSelector:sel_registerName("dylHello")],
				((int (*)(id, SEL))objc_msgSend)(probe, sel_registerName("dylHello")));
		}
		[probe release];
	}
	out("loads at end: %d,%d,%d\n", g_load_a, g_load_b, g_load_cat);
	out("DONE\n");
	return 0;
}
