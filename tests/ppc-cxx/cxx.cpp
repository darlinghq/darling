/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The C++ library of the ppc slice (libc++ and libc++abi): exceptions thrown by the library and by the program,
 * type information, std::call_once and thread_local storage from several threads, streams and containers. Built by
 * build.sh in this directory; run it in the guest: `darling shell <output>` prints a line for each check and "PASS".
 */

#include <atomic>
#include <cstdio>
#include <exception>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <typeinfo>
#include <vector>

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		std::printf("%s: ", passed_ ? "ok" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

struct Base {
	virtual ~Base() {}
};
struct Derived : Base {
	int value = 7;
};
struct Unrelated : Base {};

struct ProgramError {
	int code;
};

static int destroyed;
struct Guard {
	~Guard() { destroyed++; }
};

static void throwsThroughFrames(int depth)
{
	Guard g;
	if (depth == 0)
		throw ProgramError{ 42 };
	throwsThroughFrames(depth - 1);
}

static int seenDuringUnwind = -1;
struct Observer {
	~Observer() { seenDuringUnwind = std::uncaught_exceptions(); }
};

static std::once_flag once;
static std::atomic<int> onceCalls;
static thread_local int perThread = 100;

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);

	// An exception the library throws (std::vector::at), caught as its base class
	std::vector<int> v{ 1, 2, 3 };
	std::string what;
	try {
		v.at(5);
	} catch (const std::exception& e) {
		what = e.what();
	} catch (...) {
		what = "caught as something else";
	}
	CHECK(!what.empty() && what != "caught as something else", "std::out_of_range from vector::at: %s", what.c_str());

	// The program's own exception, through frames that have destructors
	int code = 0;
	try {
		throwsThroughFrames(3);
	} catch (const ProgramError& e) {
		code = e.code;
	}
	CHECK(code == 42 && destroyed == 4, "a thrown struct through 4 frames (code %d, %d destructors)", code, destroyed);

	// Rethrown, kept as an exception_ptr
	std::exception_ptr kept;
	try {
		try {
			throw std::runtime_error("inner");
		} catch (...) {
			kept = std::current_exception();
			throw;
		}
	} catch (const std::runtime_error&) {
	}
	std::string rethrown;
	try {
		std::rethrow_exception(kept);
	} catch (const std::runtime_error& e) {
		rethrown = e.what();
	}
	CHECK(rethrown == "inner", "std::rethrow_exception: %s", rethrown.c_str());

	try {
		Observer o;
		throw 1;
	} catch (int) {
	}
	CHECK(seenDuringUnwind == 1, "std::uncaught_exceptions during unwinding: %d", seenDuringUnwind);

	// Type information
	Base* b = new Derived;
	Derived* d = dynamic_cast<Derived*>(b);
	CHECK(d != nullptr && d->value == 7 && dynamic_cast<Unrelated*>(b) == nullptr, "dynamic_cast");
	CHECK(typeid(*b) == typeid(Derived), "typeid of a derived object: %s", typeid(*b).name());
	delete b;
	bool badCast = false;
	try {
		Unrelated& u = dynamic_cast<Unrelated&>(*static_cast<Base*>(d = new Derived));
		(void)u;
	} catch (const std::bad_cast&) {
		badCast = true;
	}
	delete d;
	CHECK(badCast, "std::bad_cast from a dynamic_cast of a reference");

	// std::call_once and thread_local storage from four threads
	std::vector<std::thread> threads;
	std::atomic<int> sum{ 0 };
	std::mutex lock;
	std::map<int, int> seen;
	for (int i = 0; i < 4; i++) {
		threads.emplace_back([i, &sum, &lock, &seen] {
			std::call_once(once, [] { onceCalls++; });
			perThread += i;
			sum += perThread;
			std::lock_guard<std::mutex> hold(lock);
			seen[i] = perThread;
		});
	}
	for (auto& t : threads)
		t.join();
	CHECK(onceCalls == 1, "std::call_once from 4 threads: %d calls", onceCalls.load());
	CHECK(sum == 406 && seen.size() == 4 && seen[3] == 103 && perThread == 100,
	      "thread_local: each thread has its own (sum %d, main %d)", sum.load(), perThread);

	// Streams
	std::ostringstream out;
	out << 42 << ' ' << 3.5 << ' ' << std::hex << 255;
	CHECK(out.str() == "42 3.5 ff", "std::ostringstream: %s", out.str().c_str());
	std::istringstream in("17 2.25 word");
	int n = 0;
	double x = 0;
	std::string word;
	in >> n >> x >> word;
	CHECK(n == 17 && x == 2.25 && word == "word", "std::istringstream: %d %g %s", n, x, word.c_str());

	std::string longer(100, 'a');
	longer += "b";
	CHECK(longer.size() == 101 && longer.back() == 'b' && longer.find('b') == 100, "std::string on the heap");

	if (failures == 0)
		std::printf("PASS\n");
	else
		std::printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
