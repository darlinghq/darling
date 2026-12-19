// Copyright (C) 2026 Lubos Dolezel
//
// std::__1::__from_chars_floating_point<float> and <double>: the out-of-line part of std::from_chars for floating-point
// types, which programs built with the libc++ 20 headers import from libc++.1.dylib. The test calls them through dlsym
// with the layout of the result struct (value, number of characters consumed, errc) and checks the documented
// from_chars results ([charconv.from.chars]): parsed value, end position, and errc::invalid_argument for an input
// without a number, errc::result_out_of_range for an overflow with the end position past the number.
#include <dlfcn.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { fmt_scientific = 1, fmt_fixed = 2, fmt_hex = 4, fmt_general = 3 };
enum { ec_ok = 0, ec_invalid_argument = 22, ec_out_of_range = 34 };

template <class T> struct result { T value; ptrdiff_t n; int ec; };

typedef result<double> (*from_chars_double)(const char *, const char *, int);
typedef result<float> (*from_chars_float)(const char *, const char *, int);

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static result<double> parse(from_chars_double fn, const char *s, int fmt = fmt_general) { return fn(s, s + strlen(s), fmt); }
static result<float> parsef(from_chars_float fn, const char *s, int fmt = fmt_general) { return fn(s, s + strlen(s), fmt); }

int main(void)
{
	from_chars_double fd = (from_chars_double)dlsym(RTLD_DEFAULT, "_ZNSt3__127__from_chars_floating_pointIdEENS_19__from_chars_resultIT_EEPKcS5_NS_12chars_formatE");
	from_chars_float ff = (from_chars_float)dlsym(RTLD_DEFAULT, "_ZNSt3__127__from_chars_floating_pointIfEENS_19__from_chars_resultIT_EEPKcS5_NS_12chars_formatE");
	CHECK(fd != NULL);
	CHECK(ff != NULL);
	if (!fd || !ff) {
		printf("FAILED\n");
		return 1;
	}

	result<double> r = parse(fd, "1.5");
	CHECK(r.ec == ec_ok && r.value == 1.5 && r.n == 3);
	r = parse(fd, "-0.25e2");
	CHECK(r.ec == ec_ok && r.value == -25.0 && r.n == 7);
	r = parse(fd, "12abc");
	CHECK(r.ec == ec_ok && r.value == 12.0 && r.n == 2);
	r = parse(fd, ".5");
	CHECK(r.ec == ec_ok && r.value == 0.5 && r.n == 2);
	r = parse(fd, "1e+5x");
	CHECK(r.ec == ec_ok && r.value == 1e5 && r.n == 4);
	r = parse(fd, "1e");
	CHECK(r.ec == ec_ok && r.value == 1.0 && r.n == 1);
	r = parse(fd, "0.1");
	CHECK(r.ec == ec_ok && r.value == 0.1);
	r = parse(fd, "4.9e-324");
	CHECK(r.ec == ec_ok && r.value == 4.9406564584124654e-324);
	r = parse(fd, "1.7976931348623157e308");
	CHECK(r.ec == ec_ok && r.value == 1.7976931348623157e308);

	r = parse(fd, "inf");
	CHECK(r.ec == ec_ok && isinf(r.value) && r.value > 0 && r.n == 3);
	r = parse(fd, "-INFINITY");
	CHECK(r.ec == ec_ok && isinf(r.value) && r.value < 0 && r.n == 9);
	r = parse(fd, "nan(abc)");
	CHECK(r.ec == ec_ok && isnan(r.value) && r.n == 8);

	r = parse(fd, "1.8p3", fmt_hex);
	CHECK(r.ec == ec_ok && r.value == 12.0 && r.n == 5);
	r = parse(fd, "0x1.8p3", fmt_hex);  // the hex format takes no 0x prefix: only the leading 0 is a number
	CHECK(r.ec == ec_ok && r.value == 0.0 && r.n == 1);
	r = parse(fd, "1.5", fmt_hex);
	CHECK(r.ec == ec_ok && r.value == 1.3125 && r.n == 3);
	r = parse(fd, "2e3", fmt_fixed);
	CHECK(r.ec == ec_ok && r.value == 2.0 && r.n == 1);
	r = parse(fd, "2", fmt_scientific);
	CHECK(r.ec == ec_invalid_argument && r.n == 0);

	r = parse(fd, "");
	CHECK(r.ec == ec_invalid_argument && r.n == 0);
	r = parse(fd, "-");
	CHECK(r.ec == ec_invalid_argument && r.n == 0);
	r = parse(fd, " 3");
	CHECK(r.ec == ec_invalid_argument && r.n == 0);
	r = parse(fd, "x1");
	CHECK(r.ec == ec_invalid_argument && r.n == 0);

	r = parse(fd, "1e400");
	CHECK(r.ec == ec_out_of_range && r.n == 5);
	r = parse(fd, "-1e400");
	CHECK(r.ec == ec_out_of_range && r.n == 6);

	result<float> g = parsef(ff, "2.5");
	CHECK(g.ec == ec_ok && g.value == 2.5f && g.n == 3);
	g = parsef(ff, "0.1");
	CHECK(g.ec == ec_ok && g.value == 0.1f);
	g = parsef(ff, "3.4028235e38");
	CHECK(g.ec == ec_ok && g.value == 3.4028235e38f);
	g = parsef(ff, "1e39");
	CHECK(g.ec == ec_out_of_range && g.n == 4);
	g = parsef(ff, "-inf");
	CHECK(g.ec == ec_ok && isinf(g.value) && g.value < 0);
	g = parsef(ff, "");
	CHECK(g.ec == ec_invalid_argument && g.n == 0);

	if (failures) {
		printf("FAILED %d\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
