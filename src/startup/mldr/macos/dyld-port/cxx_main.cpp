// SPDX-License-Identifier: GPL-3.0-only
// Single-thread C++ exception, RTTI, static ctor/dtor, guard, bad_alloc and terminate guest (T5a/T5b).
#include <dlfcn.h>
#include <new>
#include <stdio.h>
#include <string.h>
#include <typeinfo>
#include "cxx_shared.h"

struct StaticTrace {
	const char *name;
	explicit StaticTrace(const char *n) : name(n) { printf("ctor %s\n", name); }
	~StaticTrace() { printf("dtor %s\n", name); }
};
static StaticTrace g_stat_a("A");
static StaticTrace g_stat_b("B");

static int local_inits;
struct LocalObj {
	int v;
	explicit LocalObj(int x) : v(x) { local_inits++; }
};
static __attribute__((noinline)) LocalObj &get_local() {
	static LocalObj obj(7);
	return obj;
}

static int nh_calls;
static void on_oom() {
	nh_calls++;
	std::set_new_handler(nullptr);
}

struct Guard {
	const char *name;
	bool nested;
	explicit Guard(const char *n, bool nest = false) : name(n), nested(nest) {}
	~Guard() {
		printf("dtor %s\n", name);
		if (nested) {
			try {
				throw 77;
			} catch (int inner) {
				printf("nested caught %d\n", inner);
			}
		}
	}
};

static void __attribute__((noinline)) f5(int v) {
	Guard g("f5");
	throw v;
}
static void __attribute__((noinline)) f4(int v) {
	Guard g("f4", true);
	f5(v);
}
static void __attribute__((noinline)) f3(int v) {
	Guard g("f3");
	f4(v);
}
static void __attribute__((noinline)) f2(int v) {
	Guard g("f2");
	try {
		f3(v);
	} catch (...) {
		printf("f2 rethrow\n");
		throw;
	}
}
static void __attribute__((noinline)) f1(int v) {
	Guard g("f1");
	f2(v);
}

int main(int argc, char **argv) {
	if (argc < 2) return 2;
	if (!strcmp(argv[1], "terminate")) throw CrossErr(999);

	int got = 0;
	try {
		f1(123);
	} catch (int x) {
		got = x;
	}
	printf("frames caught %d\n", got);

	int any = 0;
	try {
		throw "opaque";
	} catch (...) {
		any = 1;
	}
	printf("catch_all %d\n", any);

	void *h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!h) {
		printf("dlopen failed: %s\n", dlerror());
		return 3;
	}
	auto throw_fn = reinterpret_cast<void (*)(int)>(dlsym(h, "cxx_lib_throw"));
	auto get_drv = reinterpret_cast<CrossBase *(*)(void)>(dlsym(h, "cxx_lib_get_derived"));
	auto get_sib = reinterpret_cast<CrossBase *(*)(void)>(dlsym(h, "cxx_lib_get_sibling"));
	auto lib_ti = reinterpret_cast<const void *(*)(void)>(dlsym(h, "cxx_lib_typeinfo"));
	if (!throw_fn || !get_drv || !get_sib || !lib_ti) {
		printf("dlsym failed: %s\n", dlerror());
		return 4;
	}
	int distinct_ti = (lib_ti() != &typeid(CrossErr));

	int cross = 0;
	try {
		throw_fn(456);
	} catch (const CrossErr &e) {
		cross = e.value();
	}
	printf("cross_catch %d\n", cross);

	CrossBase *b1 = get_drv();
	CrossBase *b2 = get_sib();
	CrossDerived *d1 = dynamic_cast<CrossDerived *>(b1);
	CrossDerived *d2 = dynamic_cast<CrossDerived *>(b2);
	int eq_drv = (typeid(*b1) == typeid(CrossDerived));
	int eq_sib = (typeid(*b2) == typeid(CrossDerived));
	printf("rtti drv %d/%d sib %d/%d eq %d/%d\n",
	       d1 != nullptr, d1 ? d1->val : -1,
	       d2 != nullptr, b2->kind(),
	       eq_drv, eq_sib);

	int l1 = get_local().v;
	int l2 = get_local().v;
	printf("local init %d val %d\n", local_inits, (l1 == 7 && l2 == 7) ? 7 : -1);

	int oom_caught = 0;
	std::new_handler prev_nh = std::set_new_handler(on_oom);
	try {
		volatile size_t huge = (~static_cast<size_t>(0)) / 2;
		void *p = ::operator new(huge);
		::operator delete(p);
	} catch (const std::bad_alloc &) {
		oom_caught = 1;
	}
	std::set_new_handler(prev_nh);
	printf("bad_alloc %d nh %d\n", oom_caught, nh_calls);

	// Keep libcxx_lib mapped across exit: host dyld also SIGSEGVs in exit() after dlclose following a cross-image throw.
	(void)h;
	return (got == 123 && any == 1 && distinct_ti && cross == 456 && d1 && d1->val == 99 && !d2 && eq_drv && !eq_sib && local_inits == 1 && l1 == 7 && l2 == 7 && oom_caught == 1 && nh_calls == 1) ? 0 : 1;
}
