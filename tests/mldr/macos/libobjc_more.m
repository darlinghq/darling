// SPDX-License-Identifier: GPL-3.0-only
// Second differential program of libobjc_run.sh: the runtime entry points the main program leaves out. It is built for our libobjc and for the
// host's, and every line it prints must be equal. Each section is also the test that kills one mutation of libobjc or libSystem (see the sh).
#include "libobjc_run.h"
#include <Block.h>
#include <objc/NSObject.h>
#include <objc/message.h>
#include <objc/runtime.h>

static volatile int g_deallocs;
@interface MObj : NSObject
@end
@implementation MObj
- (void)dealloc { __atomic_add_fetch(&g_deallocs, 1, __ATOMIC_SEQ_CST); [super dealloc]; }
@end

// ---- imp_implementationWithBlock: thousands of trampolines (a page group holds about 2000), struct returns, removal
typedef struct { long a[6]; double d; } Big;
@interface TC : NSObject
@end
@implementation TC
@end
static void *tramp_thread(void *p)
{
	long base = (long)p, sum = 0;
	for (int i = 0; i < 400; i++) {
		long k = base + i;
		IMP m = imp_implementationWithBlock(^long(id s, long x) { (void)s; return x + k; });
		sum += ((long (*)(id, SEL, long))m)(nil, 0, 1) - k;
		if (i % 2) imp_removeBlock(m);
	}
	return (void *)sum;
}
static void tramp_run(void)
{
	enum { N = 3000 };
	static IMP imps[N];
	MObj *o = [MObj new];
	long sum = 0;
	int made = 0, distinct = 1;
	for (int i = 0; i < N; i++) {
		long k = i * 3;
		imps[i] = imp_implementationWithBlock(^long(id s, long x) { return (s ? 1 : 0) + x + k; });
		made += imps[i] != 0;
		if (i && imps[i] == imps[i - 1]) distinct = 0;
	}
	for (int i = 0; i < N; i++) sum += ((long (*)(id, SEL, long))imps[i])(o, 0, 7);
	out("tramp: made=%d distinct=%d sum=%ld\n", made, distinct, sum);
	// removal of every even one (the host crashes on a second removal or a lookup of a removed one, so neither is tested); the odd ones still work
	int removed = 0, alive = 0;
	for (int i = 0; i < N; i += 2) removed += imp_removeBlock(imps[i]);
	for (int i = 1; i < N; i += 2) alive += ((long (*)(id, SEL, long))imps[i])(o, 0, 0) == 1 + i * 3;
	out("tramp: removed=%d alive=%d\n", removed, alive);
	// a freed slot is reused
	IMP again = imp_implementationWithBlock(^long(id s, long x) { (void)s; return x * 2; });
	out("tramp: reuse %ld\n", ((long (*)(id, SEL, long))again)(nil, 0, 21));
	// blocks that capture objects: removal releases them
	int d0 = g_deallocs;
	MObj *cap = [MObj new];
	IMP cm = imp_implementationWithBlock(^int(id s) { (void)s; return cap ? 5 : 0; });
	[cap release];
	int live = g_deallocs - d0;
	imp_removeBlock(cm);
	out("tramp: captured live=%d after remove=%d\n", live, g_deallocs - d0);
	// a struct return through a method made from a block, and the block of a method
	Big want = { { 1, 2, 3, 4, 5, 6 }, 2.5 };
	IMP sm = imp_implementationWithBlock(^Big(id s, long x) { (void)s; Big b = want; b.a[0] += x; return b; });
	class_addMethod([TC class], sel_registerName("big:"), sm, "{Big=[6q]d}@:q");
	TC *t = [TC new];
	Big r = ((Big (*)(id, SEL, long))objc_msgSend)(t, sel_registerName("big:"), 10);
	out("tramp: struct a0=%ld a5=%ld d=%g\n", r.a[0], r.a[5], r.d);
	class_addMethod([TC class], sel_registerName("dbl:"), imp_implementationWithBlock(^double(id s, double x) { (void)s; return x * 2; }), "d@:d");
	out("tramp: double %g\n", ((double (*)(id, SEL, double))objc_msgSend)(t, sel_registerName("dbl:"), 1.25));
	out("tramp: getBlock=%d\n", imp_getBlock(sm) != nil);
	[t release];
	// two threads at once
	pthread_t a, b;
	void *ra, *rb;
	pthread_create(&a, 0, tramp_thread, (void *)1000);
	pthread_create(&b, 0, tramp_thread, (void *)5000);
	pthread_join(a, &ra);
	pthread_join(b, &rb);
	out("tramp: threads %ld %ld\n", (long)ra, (long)rb);
	[o release];
}

// ---- objc_disposeClassPair
static int dis_f(id s, SEL c) { (void)s; (void)c; return 1; }
static void dispose_run(void)
{
	int ok = 0, gone = 0;
	for (int i = 0; i < 100; i++) {
		int m = i % 4;
		char name[32];
		snprintf(name, sizeof name, "MDisp%d", i);
		Class k = objc_allocateClassPair([NSObject class], name, m == 2 ? 16 : 0);
		if (m == 1) class_addMethod(k, sel_registerName("a"), (IMP)dis_f, "i@:");
		objc_registerClassPair(k);
		if (m == 3) { id o = [k new]; [o release]; }
		objc_disposeClassPair(k);
		ok++;
		gone += objc_lookUpClass(name) == nil;
	}
	out("dispose: ok=%d gone=%d\n", ok, gone);
}

// ---- Block copy and release reach objc_retain/objc_release (the Block runtime's callbacks are registered by libobjc)
static void block_run(void)
{
	int d0 = g_deallocs;
	MObj *o = [MObj new];
	void (^b)(void) = ^{ (void)o; };
	void (^h)(void) = Block_copy(b);
	[o release];
	int before = g_deallocs - d0;
	Block_release(h);
	out("block: captured object lives=%d dies=%d\n", before == 0, g_deallocs - d0);
}

// ---- method_exchangeImplementations and object_setClass
@interface EA : NSObject
- (int)a;
- (int)b;
@end
@implementation EA
- (int)a { return 1; }
- (int)b { return 2; }
@end
@interface EB : EA
- (int)a;
@end
@implementation EB
- (int)a { return 10; }
@end
static void class_run(void)
{
	EA *o = [EA new];
	out("exchange: %d %d", [o a], [o b]);
	method_exchangeImplementations(class_getInstanceMethod([EA class], @selector(a)), class_getInstanceMethod([EA class], @selector(b)));
	out(" -> %d %d\n", [o a], [o b]);
	method_exchangeImplementations(class_getInstanceMethod([EA class], @selector(a)), class_getInstanceMethod([EA class], @selector(b)));
	Class old = object_setClass(o, [EB class]);
	out("setClass: old=%s now=%s a=%d b=%d\n", class_getName(old), class_getName(object_getClass(o)), [o a], [o b]);
	object_setClass(o, [EA class]);
	out("setClass: back a=%d\n", [o a]);
	[o release];
}

// ---- a thread that never made a pool still drains what it autoreleased when it exits
static void *drain_thread(void *p)
{
	(void)p;
	for (int i = 0; i < 5; i++) [[MObj new] autorelease];
	return 0;
}
static void drain_run(void)
{
	int d0 = g_deallocs;
	pthread_t t;
	pthread_create(&t, 0, drain_thread, 0);
	pthread_join(t, 0);
	for (int i = 0; i < 100 && g_deallocs - d0 < 5; i++) nap(20000000);
	out("exit drain: %d\n", g_deallocs - d0);
}

// ---- COPY association, and a copy property setter
@interface CP : NSObject {
@public
	int n;
}
@property (copy) id prop;
@end
@implementation CP
@synthesize prop = _prop;
- (id)copyWithZone:(void *)z { (void)z; CP *c = [CP new]; c->n = n + 1; return c; }
@end
static char k_copy, k_retain;
static void assoc_run(void)
{
	id host = [NSObject new];
	CP *c = [CP new];
	c->n = 1;
	objc_setAssociatedObject(host, &k_copy, c, OBJC_ASSOCIATION_COPY);
	CP *got = objc_getAssociatedObject(host, &k_copy);
	out("assoc: copy same=%d n=%d\n", got == c, got->n);
	objc_setAssociatedObject(host, &k_retain, c, OBJC_ASSOCIATION_RETAIN);
	out("assoc: retain same=%d\n", objc_getAssociatedObject(host, &k_retain) == c);
	CP *q = [CP new];
	q.prop = c;
	out("property: copy same=%d n=%d\n", q.prop == c, ((CP *)q.prop)->n);
	[q release];
	[c release];
	objc_removeAssociatedObjects(host);
	[host release];
}

// ---- objc_setForwardHandler
@interface FW : NSObject
@end
@implementation FW
@end
static id fwd_handler(id self, SEL s, long x, double d)
{
	out("forward: %s %s x=%ld d=%g\n", class_getName(object_getClass(self)), sel_getName(s), x, d);
	return self;
}
static void forward_run(void)
{
	extern void objc_setForwardHandler(void *, void *);
	FW *f = [FW new];
	objc_setForwardHandler((void *)fwd_handler, (void *)fwd_handler);
	id r = ((id (*)(id, SEL, long, double))objc_msgSend)(f, sel_registerName("zork:d:"), 42, 1.25);
	out("forward: returned self=%d\n", r == f);
	[f release];
}

// ---- an exception thrown in a callback that libSystem's C code calls (qsort, bsearch, pthread_once) unwinds through its frames
static int throwing_cmp(const void *a, const void *b)
{
	(void)a; (void)b;
	@throw [MObj new];
}
static void throwing_once(void) { @throw [MObj new]; }
static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static void unwind_run(void)
{
	int v[4] = { 3, 1, 2, 0 }, key = 2;
	@try { qsort(v, 4, sizeof v[0], throwing_cmp); out("unwind: qsort returned\n"); }
	@catch (MObj *e) { out("unwind: qsort caught\n"); [e release]; }
	@try { bsearch(&key, v, 4, sizeof v[0], throwing_cmp); out("unwind: bsearch returned\n"); }
	@catch (MObj *e) { out("unwind: bsearch caught\n"); [e release]; }
	@try { pthread_once(&g_once, throwing_once); out("unwind: once returned\n"); }
	@catch (MObj *e) { out("unwind: once caught\n"); [e release]; }
}

int main(void)
{
	unwind_run();
	tramp_run();
	dispose_run();
	block_run();
	class_run();
	drain_run();
	assoc_run();
	forward_run();
	out("DONE\n");
	return 0;
}
