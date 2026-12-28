// SPDX-License-Identifier: GPL-3.0-only
// The other builds of the libobjc suite (libobjc_run.sh), picked by a macro; each one is built for our libobjc and for the host's.
//   ARC_PART   the automatic reference counting (ARC) part of the program: strong and weak variables, atomic properties, and the optimised
//              return of an autoreleased value
//   AS_DYLIB   a dylib the program dlopens: classes, +load and a category
//   AS_EARLY   a dylib the program links before libobjc, so dyld initialises it first: its constructor asks for a class
//   AS_CHAIN   two dylibs, one linked by the other and both with +load, for the order of +load along a chain of dependencies
//   DLONLY     a plain C program that does not link libobjc and loads it with dlopen
//   (none)     exceptions, which the program calls: @throw, @catch, @finally, a rethrow, and @synchronized released by a throw
#include "libobjc_run.h"
#if defined(DLONLY)
// libobjc is not linked here: dlopen brings it in, and only dlsym'd calls reach it. The runtime must start itself.
typedef void *id_t_;
int main(int argc, char **argv)
{
	(void)argc;
	void *h = dlopen(argv[1], RTLD_NOW);
	out("dlopen: %s\n", h ? "ok" : "failed");
	if (!h) return 1;
	void *(*getClass)(const char *) = (void *(*)(const char *))dlsym(h, "objc_getClass");
	void *(*regSel)(const char *) = (void *(*)(const char *))dlsym(h, "sel_registerName");
	void *(*msg)(void *, void *) = (void *(*)(void *, void *))dlsym(h, "objc_msgSend");
	void *(*allocPair)(void *, const char *, unsigned long) = (void *(*)(void *, const char *, unsigned long))dlsym(h, "objc_allocateClassPair");
	void (*regPair)(void *) = (void (*)(void *))dlsym(h, "objc_registerClassPair");
	int (*addMethod)(void *, void *, void *, const char *) = (int (*)(void *, void *, void *, const char *))dlsym(h, "class_addMethod");
	const char *(*clsName)(void *) = (const char *(*)(void *))dlsym(h, "class_getName");
	void *(*objClass)(void *) = (void *(*)(void *))dlsym(h, "object_getClass");
	if (!getClass || !regSel || !msg || !allocPair || !regPair || !addMethod || !clsName || !objClass) {
		out("dlsym: missing\n");
		return 1;
	}
	void *nso = getClass("NSObject");
	out("NSObject: %s\n", nso ? clsName(nso) : "none");
	void *obj = msg(msg(nso, regSel("alloc")), regSel("init"));
	out("object: %s\n", obj ? clsName(objClass(obj)) : "none");
	void *cls = allocPair(nso, "T_Made", 0);
	out("pair: %s\n", cls ? "ok" : "none");
	regPair(cls);
	void *made = msg(msg(cls, regSel("alloc")), regSel("init"));
	out("made: %s\n", made ? clsName(objClass(made)) : "none");
	msg(made, regSel("release"));
	msg(obj, regSel("release"));
	(void)addMethod;
	out("DONE\n");
	return 0;
}
#else

#include <objc/NSObject.h>
#include <objc/message.h>
#include <objc/runtime.h>

#if defined(AS_DYLIB)
// ---------------------------------------------------------------------------------------------------------------------------------
@interface NSObject (T_DylCat)
- (int)dylHello;
@end
@implementation NSObject (T_DylCat)
- (int)dylHello { return 99; }
@end

__attribute__((objc_root_class)) @interface T_Dyl { Class isa; }
+ (int)answer;
@end
@implementation T_Dyl
+ (void)load { out("load T_Dyl\n"); }
+ (int)answer { return 1234; }
@end

__attribute__((visibility("default"))) int dyl_run(void) { return [T_Dyl answer]; }

#elif defined(AS_EARLY)
// ---------------------------------------------------------------------------------------------------------------------------------
// This image does not link libobjc, so its constructor does not depend on libobjc's: the runtime must already be started when it runs, by
// libSystem's _objc_init call or by libobjc's own self-start (either alone is enough; with both removed objc_getClass finds nothing).
__attribute__((constructor)) static void early_ctor(void)
{
	void *(*getClass)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "objc_getClass");
	out("early ctor: NSObject=%s\n", getClass && getClass("NSObject") ? "yes" : "no");
}
int early_marker(void) { return 1; }

#elif defined(AS_CHAIN)
// ---------------------------------------------------------------------------------------------------------------------------------
#define CAT2(a, b) a##b
#define CAT(a, b) CAT2(a, b)
#define STR2(a) #a
#define STR(a) STR2(a)
@interface CAT(Chain_, CHAIN_ID) : NSObject
@end
@implementation CAT(Chain_, CHAIN_ID)
+ (void)load { out("load Chain_%s\n", STR(CHAIN_ID)); }
@end
#ifdef CHAIN_DEP
@interface CAT(Chain_, CHAIN_DEP) : NSObject
@end
#endif
int CAT(chain_touch_, CHAIN_ID)(void)
{
#ifdef CHAIN_DEP
	return [CAT(Chain_, CHAIN_DEP) class] != Nil;
#else
	return 1;
#endif
}

#elif defined(ARC_PART)
// ---------------------------------------------------------------------------------------------------------------------------------
static int g_live;
@interface T_Cnt : NSObject
@end
@implementation T_Cnt
- (id)init { self = [super init]; g_live++; return self; }
- (void)dealloc { g_live--; }
@end

@interface T_Holder : NSObject
@property (nonatomic, strong) id plain;
@property (atomic, strong) id guarded;
@end
@implementation T_Holder
- (void)dealloc { out("dealloc T_Holder\n"); }
@end

static T_Cnt *make(void) __attribute__((noinline));
static T_Cnt *make(void) { return [[T_Cnt alloc] init]; }


void arc_run(void)
{
	@autoreleasepool {
		for (int i = 0; i < 1000; i++) {
			T_Cnt *x = make();
			(void)x;
		}
		// With the optimised return no object waits in the pool: the caller took ownership without an autorelease and a retain.
		out("arc.live_after_loop=%d\n", g_live);
	}
	out("arc.live_after_pool=%d\n", g_live);
	@autoreleasepool {
		T_Holder *h = [T_Holder new];
		h.plain = [T_Cnt new];
		h.guarded = [T_Cnt new];
		out("arc.props=%d\n", g_live);
		__weak id w = h.plain;
		h.plain = nil;
		out("arc.weak_after_release=%d live=%d\n", w == nil, g_live);
	}
	out("arc.live_end=%d\n", g_live);
}

#else
// ---------------------------------------------------------------------------------------------------------------------------------
#include <objc/NSObject.h>
#include <objc/runtime.h>
@interface T_Other : NSObject
@end
@implementation T_Other
@end
// ---- exceptions -----------------------------------------------------------------------------------------------------------------------------
@interface T_Exc : NSObject {
@public
	int code;
}
@end
@implementation T_Exc
- (void)dealloc { out("dealloc T_Exc %d\n", code); [super dealloc]; }
@end
static void thrower(int code) __attribute__((noinline));
static void thrower(int code)
{
	T_Exc *e = [T_Exc new];
	e->code = code;
	@throw e;
}
void exceptions_run(id lock)
{
	@try {
		out("exc: try\n");
		thrower(1);
		out("exc: not reached\n");
	} @catch (T_Exc *e) {
		out("exc: caught %d\n", e->code);
		[e release];
	} @finally {
		out("exc: finally\n");
	}
	@try {
		@try {
			thrower(2);
		} @catch (id e) {
			out("exc: inner caught %d, rethrow\n", ((T_Exc *)e)->code);
			@throw;
		} @finally {
			out("exc: inner finally\n");
		}
	} @catch (T_Exc *e) {
		out("exc: outer caught %d\n", e->code);
		[e release];
	}
	@try {
		@synchronized(lock) { thrower(3); }
	} @catch (T_Exc *e) {
		out("exc: synchronized released, caught %d\n", e->code);
		[e release];
	}
	@try {
		thrower(4);
	} @catch (T_Other *e) {
		out("exc: wrong handler\n");
	} @catch (T_Exc *e) {
		out("exc: second handler %d\n", e->code);
		[e release];
	}
}

#endif
#endif
