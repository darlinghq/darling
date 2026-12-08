/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * C++ exceptions and run-time type information in a ppc program and a library of its own (libeh.dylib, ehlib.cpp),
 * built by build.sh in this directory twice: against libc++ (ppc_eh, with /usr/lib/libc++.1.dylib) and the way of
 * Mac OS X 10.4 and 10.5 (ppc_eh_105, with libstdc++ 4.2.1's headers, /usr/lib/libstdc++.6.dylib and the unwinder
 * bound to /usr/lib/libgcc_s.1.dylib). It checks:
 *   - a std::runtime_error caught by reference through frames with destructors, and a catch-all that rethrows;
 *   - an exception thrown in the library, and one thrown by the program through the library's frames;
 *   - std::out_of_range thrown by the C++ library, caught in the library;
 *   - typeid and dynamic_cast of a class of the library, and an exception of that class caught by its base;
 *   - std::bad_alloc from operator new[];
 *   - an exception thrown and caught on a second thread;
 *   - an uncaught exception reaching the terminate handler, and the default one aborting (in child processes).
 * With EH_WITH_STDCXX_IMAGE (ppc_eh), the process also has a library built against libstdc++ (libehstd.dylib,
 * ehstd.cpp), which throws and catches exceptions of its own.
 * `darling shell <output>/ppc_eh` (or ppc_eh_105) prints a line for each check and "PASS".
 */

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ehlib.h"

#ifdef EH_WITH_STDCXX_IMAGE
extern "C" int ehstd_selftest(void);
#endif

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		std::printf("%s: ", passed_ ? "ok" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int destroyed;
struct Guard {
	~Guard() { destroyed++; }
};

static void fail(int depth)
{
	Guard g;
	if (depth == 0)
		throw std::runtime_error("thrown four frames down");
	fail(depth - 1);
}

static int rethrows;
static void passOn()
{
	Guard g;
	try {
		throw std::logic_error("passed on");
	} catch (...) {
		rethrows++;
		throw;
	}
}

static void throwFromProgram(void)
{
	Guard g;
	throw std::invalid_argument("from the program");
}

static char* volatile allocated;

// throws and catches on a thread of its own
static void* threadMain(void*)
{
	int caught = 0;
	try {
		fail(2);
	} catch (const std::exception&) {
		caught = 1;
	}
	return (void*) (long) caught;
}

static void terminated(void)
{
	std::_Exit(42);
}

int main()
{
	std::setvbuf(stdout, NULL, _IONBF, 0);

	std::string what;
	try {
		fail(3);
	} catch (const std::runtime_error& e) {
		what = e.what();
	}
	CHECK(what == "thrown four frames down" && destroyed == 4,
	      "std::runtime_error by reference through 4 frames: \"%s\", %d destructors", what.c_str(), destroyed);

	destroyed = 0;
	what.clear();
	try {
		passOn();
	} catch (const std::logic_error& e) {
		what = e.what();
	}
	CHECK(what == "passed on" && rethrows == 1 && destroyed == 1, "a catch-all rethrow: \"%s\", %d rethrows",
	      what.c_str(), rethrows);

	int code = 0;
	ehlib_destroyed = 0;
	try {
		ehlib_throw(3, 17);
	} catch (const EhError& e) {
		code = e.code;
	}
	CHECK(code == 17 && ehlib_destroyed == 4, "thrown in the library, caught in the program (code %d, %d destructors)",
	      code, ehlib_destroyed);

	destroyed = 0;
	ehlib_destroyed = 0;
	what.clear();
	try {
		ehlib_call_through(2, throwFromProgram);
	} catch (const std::invalid_argument& e) {
		what = e.what();
	}
	CHECK(what == "from the program" && destroyed == 1 && ehlib_destroyed == 3,
	      "thrown by the program through the library's frames: \"%s\", %d + %d destructors", what.c_str(), destroyed,
	      ehlib_destroyed);

	CHECK(ehlib_catch_out_of_range(), "std::out_of_range from the C++ library, caught in the library");

	EhBase* object = ehlib_make_derived(5);
	EhDerived* derived = dynamic_cast<EhDerived*>(object);
	CHECK(derived != NULL && derived->value == 5 && typeid(*object) == typeid(EhDerived) &&
	      typeid(*object) == ehlib_derived_type() && dynamic_cast<EhOther*>(object) == NULL,
	      "typeid and dynamic_cast of the library's class (%s)", typeid(*object).name());
	delete object;

	int value = 0;
	try {
		ehlib_throw_derived(9);
	} catch (const EhBase& e) {
		const EhDerived* d = dynamic_cast<const EhDerived*>(&e);
		value = d != NULL ? d->value : -1;
	}
	CHECK(value == 9, "the library's derived class thrown, caught by its base in the program (%d)", value);

	bool badAlloc = false;
	volatile size_t huge = 0xf0000000u;
	try {
		// kept, so that the compiler does not leave out the allocation
		allocated = new char[huge];
	} catch (const std::bad_alloc&) {
		badAlloc = true;
	}
	CHECK(badAlloc && allocated == NULL, "std::bad_alloc from operator new[]");

	destroyed = 0;
	pthread_t thread;
	void* threadResult = NULL;
	CHECK(pthread_create(&thread, NULL, threadMain, NULL) == 0 && pthread_join(thread, &threadResult) == 0 &&
	      threadResult == (void*) 1L && destroyed == 3, "thrown and caught on a second thread (%d destructors)", destroyed);

#ifdef EH_WITH_STDCXX_IMAGE
	CHECK(ehstd_selftest() == 3, "a libstdc++ image in the process throws and catches its own exceptions");
	what.clear();
	try {
		fail(0);
	} catch (const std::exception& e) {
		what = e.what();
	}
	CHECK(what == "thrown four frames down", "and the program still catches its own after that");
#endif

	pid_t child = fork();
	if (child == 0) {
		std::set_terminate(terminated);
		throw std::runtime_error("nobody catches this");
	}
	int status = 0;
	waitpid(child, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 42, "an uncaught exception calls the terminate handler (status %#x)",
	      status);

	child = fork();
	if (child == 0)
		throw std::runtime_error("nobody catches this either");
	waitpid(child, &status, 0);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT,
	      "an uncaught exception without a terminate handler aborts (status %#x)", status);

	if (failures == 0)
		std::printf("PASS\n");
	else
		std::printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
