// SPDX-License-Identifier: GPL-3.0-only
// Host-differential and threaded test guest for private libc++.1.dylib (C2b T4).
#include <any>
#include <atomic>
#include <barrier>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <future>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <optional>
#include <random>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <variant>
#include <vector>

// A comparator that throws: on its 100th call in a sort, which the caller catches and which leaves the elements to sort again,
// and on its first call in a bsearch.
static int calls;
static int cmp_throw(const void *a, const void *b) {
	if (++calls == 100) throw 7;
	return *static_cast<const int *>(a) - *static_cast<const int *>(b);
}
static int cmp_throw_r(void *, const void *a, const void *b) { return cmp_throw(a, b); }

static int test_sort_throw() {
	int r[2][2] = {};
	for (int k = 0; k < 2; k++) {
		int v[64], sum = 0, sorted = 1;
		for (int i = 0; i < 64; i++) v[i] = (i * 37) % 64;
		auto sort = [&]() { if (k) qsort_r(v, 64, sizeof *v, nullptr, cmp_throw_r); else std::qsort(v, 64, sizeof *v, cmp_throw); };
		calls = 0;
		try { sort(); } catch (int e) { r[k][0] = (e == 7); }
		for (int i = 0; i < 64; i++) sum += v[i];
		calls = 1000;
		sort();
		for (int i = 0; i < 64; i++) sorted &= (v[i] == i);
		r[k][1] = (sum == 2016 && sorted);
	}
	int s[8] = {0, 1, 2, 3, 4, 5, 6, 7}, key = 5, found = 0;
	calls = 99;
	try { std::bsearch(&key, s, 8, sizeof *s, cmp_throw); } catch (int e) { found = (e == 7 && std::bsearch(&key, s, 8, sizeof *s, cmp_throw) == &s[5]); }
	std::printf("sort %d %d %d %d, bsearch %d\n", r[0][0], r[0][1], r[1][0], r[1][1], found);
	return (r[0][0] && r[0][1] && r[1][0] && r[1][1] && found) ? 1 : 0;
}

static int test_strings_and_vectors() {
	std::string s = "hi";
	s += " there, private libcxx 12345678901234567890";
	int iv = std::stoi(std::to_string(42));
	double dv = std::stod("3.25");
	int bad_arg = 0, oor = 0;
	try { (void)std::stoi("xyz"); } catch (const std::invalid_argument &) { bad_arg = 1; }
	try { (void)std::stoi("99999999999999999999"); } catch (const std::out_of_range &) { oor = 1; }
	std::vector<int> v;
	for (int i = 0; i < 64; i++) v.push_back(i);
	int sum = 0;
	for (int x : v) sum += x;
	std::printf("str %d %d %d %d vec %d\n", iv, dv == 3.25 ? 1 : 0, bad_arg, oor, sum);
	return (iv == 42 && dv == 3.25 && bad_arg && oor && sum == 2016 && s.size() > 30) ? 1 : 0;
}

static int test_errors_and_charconv() {
	int l = 0, r = 0, sy = 0;
	try { throw std::logic_error("l"); } catch (const std::logic_error &e) { l = (std::strcmp(e.what(), "l") == 0); }
	try { throw std::runtime_error("r"); } catch (const std::runtime_error &e) { r = (std::strcmp(e.what(), "r") == 0); }
	std::string msg = std::generic_category().message(ENOENT);
	try {
		throw std::system_error(std::make_error_code(std::errc::no_such_file_or_directory), "ctx");
	} catch (const std::system_error &e) {
		sy = (e.code().value() == ENOENT && msg == "No such file or directory" &&
		      std::strstr(e.what(), "No such file or directory") != nullptr);
	}
	char buf[64];
	auto tc1 = std::to_chars(buf, buf + sizeof buf, 123456);
	int parsed = 0;
	int ok1 = 0;
	if (tc1.ec == std::errc()) {
		auto fc1 = std::from_chars(buf, tc1.ptr, parsed);
		ok1 = (fc1.ec == std::errc() && fc1.ptr == tc1.ptr && parsed == 123456);
	}
	auto tc2 = std::to_chars(buf, buf + sizeof buf, 3.5);
	int ok2 = (tc2.ec == std::errc() && std::string_view(buf, static_cast<size_t>(tc2.ptr - buf)) == "3.5");
	int cc = (ok1 && ok2);
	std::printf("err %d %d %d cc %d\n", l, r, sy, cc);
	return (l && r && sy && cc) ? 1 : 0;
}

static int test_vocab_and_pmr() {
	auto sp = std::make_shared<int>(77);
	std::weak_ptr<int> wp = sp;
	int ptr_ok = (!wp.expired() && *wp.lock() == 77);
	sp.reset();
	ptr_ok = ptr_ok && wp.expired();

	std::variant<int, std::string> var = std::string("abc");
	int bva = 0, boa = 0, bac = 0;
	try { (void)std::get<int>(var); } catch (const std::bad_variant_access &) { bva = 1; }
	std::optional<int> opt;
	try { (void)opt.value(); } catch (const std::bad_optional_access &) { boa = 1; }
	std::any a = 9;
	try { (void)std::any_cast<double>(a); } catch (const std::bad_any_cast &) { bac = 1; }

	char arena[256];
	std::pmr::monotonic_buffer_resource mbr(arena, sizeof arena);
	std::pmr::vector<int> pv(&mbr);
	for (int i = 0; i < 16; i++) pv.push_back(i * 2);
	auto paddr = reinterpret_cast<std::uintptr_t>(pv.data());
	auto abase = reinterpret_cast<std::uintptr_t>(arena);
	int pmr_ok = (pv.size() == 16 && pv[15] == 30 && paddr >= abase &&
	              paddr + pv.size() * sizeof(int) <= abase + sizeof arena);
	std::printf("vocab %d %d %d %d pmr %d\n", ptr_ok, bva, boa, bac, pmr_ok);
	return (ptr_ok && bva && boa && bac && pmr_ok) ? 1 : 0;
}

static int test_threads() {
	std::exception_ptr eptr;
	std::thread et([&]() {
		try { throw std::runtime_error("cross-thread"); } catch (...) { eptr = std::current_exception(); }
	});
	et.join();
	int eptr_ok = 0;
	if (eptr) {
		try { std::rethrow_exception(eptr); } catch (const std::runtime_error &e) {
			eptr_ok = (std::strcmp(e.what(), "cross-thread") == 0);
		}
	}

	std::mutex mtx;
	std::recursive_mutex rmtx;
	std::shared_mutex smtx;
	std::once_flag oflag;
	int counter = 0, once_count = 0, shared_val = 0;
	std::vector<std::thread> threads;
	for (int t = 0; t < 8; t++) {
		threads.emplace_back([&, t]() {
			std::call_once(oflag, [&]() { once_count++; });
			for (int i = 0; i < 200; i++) {
				{ std::lock_guard<std::mutex> g(mtx); counter++; }
				{ std::lock_guard<std::recursive_mutex> g1(rmtx); std::lock_guard<std::recursive_mutex> g2(rmtx); }
				if ((i + t) % 8 == 0) {
					std::unique_lock<std::shared_mutex> wl(smtx);
					shared_val++;
				} else {
					std::shared_lock<std::shared_mutex> rl(smtx);
					(void)shared_val;
				}
			}
		});
	}
	for (auto &th : threads) th.join();
	int locks_ok = (counter == 1600 && once_count == 1 && shared_val == 200);

	std::mutex cvm;
	std::condition_variable cv;
	bool ready = false;
	std::thread cvt([&]() {
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
		{ std::lock_guard<std::mutex> g(cvm); ready = true; }
		cv.notify_one();
	});
	std::unique_lock<std::mutex> cvl(cvm);
	cv.wait(cvl, [&]() { return ready; });
	bool dummy = false;
	auto cv_to = cv.wait_for(cvl, std::chrono::milliseconds(15), [&]() { return dummy; });
	cvl.unlock();
	cvt.join();
	int cv_ok = (ready && !cv_to);

	std::promise<int> prom;
	auto fut = prom.get_future();
	std::thread ft([&]() { prom.set_value(314); });
	int fut_ok = (fut.get() == 314);
	ft.join();

	std::atomic<int> flag{0};
	std::thread wt([&]() {
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
		flag.store(1, std::memory_order_release);
		flag.notify_all();
	});
	flag.wait(0, std::memory_order_acquire);
	wt.join();
	int aw_ok = (flag.load() == 1);

	enum { BTHR = 4, BPHASES = 50 };
	static std::atomic<int> slot[BPHASES][BTHR];
	for (int p = 0; p < BPHASES; p++)
		for (int t = 0; t < BTHR; t++)
			slot[p][t].store(0, std::memory_order_relaxed);
	std::barrier bar(BTHR);
	std::atomic<int> bar_ok{1};
	std::vector<std::thread> bthreads;
	for (int t = 0; t < BTHR; t++) {
		bthreads.emplace_back([&, t]() {
			for (int p = 0; p < BPHASES; p++) {
				if ((p + t) % 5 == 0) std::this_thread::yield();
				slot[p][t].store(1, std::memory_order_release);
				bar.arrive_and_wait();
				for (int j = 0; j < BTHR; j++) {
					if (slot[p][j].load(std::memory_order_acquire) != 1)
						bar_ok.store(0, std::memory_order_relaxed);
				}
			}
		});
	}
	for (auto &th : bthreads) th.join();

	auto t0 = std::chrono::steady_clock::now();
	std::this_thread::sleep_for(std::chrono::milliseconds(20));
	auto t1 = std::chrono::steady_clock::now();
	auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
	int clk_ok = (ms >= 15);

	std::random_device rd;
	unsigned int r0 = rd();
	int rng_ok = 0;
	for (int i = 0; i < 15; i++)
		if (rd() != r0) rng_ok = 1;

	std::printf("thr %d %d %d %d %d %d %d %d\n", eptr_ok, locks_ok, cv_ok, fut_ok, aw_ok, bar_ok.load(), clk_ok, rng_ok);
	return (eptr_ok && locks_ok && cv_ok && fut_ok && aw_ok && bar_ok.load() && clk_ok && rng_ok) ? 1 : 0;
}

int main() {
	int a = test_strings_and_vectors();
	int b = test_errors_and_charconv();
	int c = test_vocab_and_pmr();
	int d = test_threads();
	int e = test_sort_throw();
	return (a && b && c && d && e) ? 0 : 1;
}
