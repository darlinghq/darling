/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

static unsigned checks, failures;

#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { \
        if (failures < 10) \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); \
        ++failures; \
    } \
} while (0)

#if defined(QT_TIME_MATH_NATIVE) || !__LP64__
#include "quicktime_time_records_vectors.h"

#define QT_RECORD_COUNT (sizeof(qt_record_vectors) / sizeof(qt_record_vectors[0]))
#define QT_DIFFERENCE_COUNT (sizeof(qt_record_differences) / sizeof(qt_record_differences[0]))

static void check_corpus_result(size_t index, int64_t actual, int32_t scale,
                                int base_is_null, size_t *next_difference,
                                int legacy)
{
    const struct qt_record_vector *v = &qt_record_vectors[index];
    int64_t expected = v->apple;
    int32_t expected_scale = v->apple_scale;
    if (legacy && *next_difference < QT_DIFFERENCE_COUNT &&
        qt_record_differences[*next_difference].index == index) {
        const struct qt_record_difference *d =
            &qt_record_differences[*next_difference];
        expected = d->value;
        expected_scale = d->scale;
        ++*next_difference;
        CHECK(expected != v->apple || expected_scale != v->apple_scale);
    }

    int ok = actual == expected && scale == expected_scale && base_is_null;
    if (!ok && failures < 10)
        fprintf(stderr, "TimeRecord corpus vector %zu (%s) changed\n",
                index, v->id);
    CHECK(ok);
}

static void check_corpus_complete(size_t next_difference, int legacy)
{
    CHECK(QT_RECORD_COUNT == 3771);
    CHECK(QT_DIFFERENCE_COUNT == 616);
    CHECK(next_difference == (legacy ? QT_DIFFERENCE_COUNT : 0));
    printf("QT_TIMERECORD_CORPUS mode=%s vectors=%zu known_differences=%zu\n",
           legacy ? "legacy" : "compatibility",
           (size_t)QT_RECORD_COUNT, next_difference);
}
#endif

#ifdef QT_TIME_MATH_NATIVE
#include "qt_time_math.h"
#include "qt29_policy.h"

static uint64_t seed = UINT64_C(0xb7e151628aed2a6b);

static uint64_t rng(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
}

static int64_t signed64(uint64_t v)
{
    return v <= INT64_MAX ? (int64_t)v
        : INT64_MIN + (int64_t)(v - (UINT64_C(1) << 63));
}

static void check_math(int64_t a, int32_t to, int64_t b,
                       int32_t from, int sub)
{
    int64_t out = 12345;
    int rc = qt_time_calculate(a, to, b, from, sub, &out);

    /* Independent wide-integer oracle, used only by the native test. */
    if (to > 0 && from > 0) {
        __int128 product = (__int128)b * to;
        __int128 z = product / from;
        if (to > from && product % from) ++z;
        if (b < 0 && z == 0) z = -1;
        z = (__int128)a + (sub ? -z : z);

        if (z >= INT64_MIN && z <= INT64_MAX)
            CHECK(rc == 0 && out == (int64_t)z);
        else
            CHECK(rc == -1 && out == 12345);
    } else {
        CHECK(rc == -1 && out == 12345);
    }
}

/* QUIRK: recorded public ConvertTimeScale observations,
 * macOS 10.14.6 (18G9323); same evidence as qt_time_math.h.
 * Test the implemented partial rule and adjacent controls. */
static void test_quirk_timescale_rounding(void)
{
    int64_t out;
    CHECK(qt_time_convert(INT64_C(1), 7, 1000000, &out)
          && out == INT64_C(142858));
    CHECK(qt_time_convert((-INT64_C(1)), 3, 1000000, &out)
          && out == (-INT64_C(333332)));
    CHECK(qt_time_convert((-INT64_C(1)), 1000000, 1, &out)
          && out == (-INT64_C(1)));
    CHECK(qt_time_convert(INT64_C(1), 1, 1000000, &out)
          && out == INT64_C(1000000));
    CHECK(qt_time_convert((-INT64_C(2)), 1000001, 1000000, &out)
          && out == (-INT64_C(1)));
}

static void test_quirk_timescale_int64_min(void)
{
    int64_t out = 12345;
    CHECK(qt_time_convert(INT64_MIN, 3, 1, &out) && out == -1);
    CHECK(qt_time_convert(INT64_MIN, 1, 3, &out) && out == -1);
    CHECK(qt_time_convert(INT64_MIN, 600, 600, &out)
          && out == INT64_MIN);
    out = 12345;
    CHECK(!qt_time_convert(INT64_MIN, 600, 0, &out) && out == 12345);
}

static void test_recorded_timescale_corpus(void)
{
    size_t next_difference = 0;
    for (size_t i = 0; i < QT_RECORD_COUNT; ++i) {
        const struct qt_record_vector *v = &qt_record_vectors[i];
        int64_t result = v->input;
        int32_t scale = v->from;
        int64_t converted;
        if (qt_time_convert(v->input, v->from, v->to, &converted)) {
            result = converted;
            scale = v->to;
        }
        check_corpus_result(i, result, scale, 1, &next_difference, 1);
    }
    check_corpus_complete(next_difference, 1);
}

static void test_compat_timescale_corpus(void)
{
    size_t next_difference = 0;
    for (size_t i = 0; i < QT_RECORD_COUNT; ++i) {
        const struct qt_record_vector *v = &qt_record_vectors[i];
        int64_t result = v->input;
        int32_t scale = v->from;
        int64_t converted;
        if (qt29_convert(v->input, v->from, v->to, &converted)) {
            result = converted;
            scale = v->to;
        }
        check_corpus_result(i, result, scale, 1, &next_difference, 0);
    }
    check_corpus_complete(next_difference, 0);
}

int main(void)
{
    test_quirk_timescale_rounding();
    test_quirk_timescale_int64_min();
    test_recorded_timescale_corpus();
    test_compat_timescale_corpus();
    /* The old unmeasured overflow assumption is still a legacy helper
     * contract, not an asserted Apple public-API observation. */
    int64_t legacy_overflow = INT64_MAX;
    CHECK(!qt_time_convert(INT64_MAX, 1, 2, &legacy_overflow)
          && legacy_overflow == INT64_MAX);
    const int64_t v[] = {
        INT64_MIN, INT64_MIN+1, -4294967296LL, -1,
        0, 1, 4294967296LL, INT64_MAX-1, INT64_MAX
    };
    const int32_t s[] = {-1,0,1,2,3,600,48000,INT32_MAX};

    for (unsigned a=0; a<sizeof(v)/sizeof(*v); ++a)
    for (unsigned b=0; b<sizeof(v)/sizeof(*v); ++b)
    for (unsigned i=0; i<sizeof(s)/sizeof(*s); ++i)
    for (unsigned j=0; j<sizeof(s)/sizeof(*s); ++j)
    for (int op=0; op<2; ++op)
        check_math(v[a],s[i],v[b],s[j],op);

    for (unsigned i=0; i<100000; ++i) {
        int64_t a = signed64(rng());
        int64_t b = signed64(rng());
        int32_t to = (int32_t)(rng() & INT32_MAX);
        int32_t from = (int32_t)(rng() & INT32_MAX);
        check_math(a,to,b,from,i&1);
    }

    printf("QT_TIME_MATH checks=%u failures=%u\n",checks,failures);
    return failures != 0;
}

#elif !__LP64__
#include <QuickTime/QuickTime.h>

static TimeRecord record(int64_t value, TimeScale scale)
{
    TimeRecord result = {0};
    uint64_t bits = (uint64_t)value;
    uint32_t hi = (uint32_t)(bits >> 32);

    result.value.hi = hi <= INT32_MAX ? (int32_t)hi
        : (int32_t)((int64_t)hi - INT64_C(4294967296));
    result.value.lo = (uint32_t)bits;
    result.scale = scale;
    return result;
}

static int64_t value(TimeRecord r)
{
    return (int64_t)r.value.hi * INT64_C(4294967296)
           + (int64_t)r.value.lo;
}

/* QUIRK: public API witnesses for the same recorded observations. */
static void test_quirk_timescale_rounding(void)
{
    TimeRecord a;
    a = record(INT64_C(1), 7);
    ConvertTimeScale(&a, 1000000);
    CHECK(value(a) == INT64_C(142858) && a.scale == 1000000 && !a.base);
    a = record((-INT64_C(1)), 3);
    ConvertTimeScale(&a, 1000000);
    CHECK(value(a) == (-INT64_C(333332)) && a.scale == 1000000 && !a.base);
    a = record((-INT64_C(1)), 1000000);
    ConvertTimeScale(&a, 1);
    CHECK(value(a) == (-INT64_C(1)) && a.scale == 1 && !a.base);
    a = record(INT64_C(1), 1);
    ConvertTimeScale(&a, 1000000);
    CHECK(value(a) == INT64_C(1000000) && a.scale == 1000000 && !a.base);
    a = record((-INT64_C(2)), 1000001);
    ConvertTimeScale(&a, 1000000);
    CHECK(value(a) == (-INT64_C(1)) && a.scale == 1000000 && !a.base);
}

static void test_quirk_timescale_int64_min(void)
{
    TimeRecord a = record(INT64_MIN, 3);
    ConvertTimeScale(&a, 1);
    CHECK(value(a) == -1 && a.scale == 1 && !a.base);
    a = record(INT64_MIN, 1);
    ConvertTimeScale(&a, 3);
    CHECK(value(a) == -1 && a.scale == 3 && !a.base);
    a = record(INT64_MIN, 600);
    ConvertTimeScale(&a, 600);
    CHECK(value(a) == INT64_MIN && a.scale == 600 && !a.base);
    ConvertTimeScale(&a, 0);
    CHECK(value(a) == INT64_MIN && a.scale == 600 && !a.base);
}

static void test_recorded_timescale_corpus(void)
{
    size_t next_difference = 0;
    for (size_t i = 0; i < QT_RECORD_COUNT; ++i) {
        const struct qt_record_vector *v = &qt_record_vectors[i];
        TimeRecord a = record(v->input, v->from);
        ConvertTimeScale(&a, v->to);
        check_corpus_result(i, value(a), a.scale, !a.base, &next_difference, 0);
    }
    check_corpus_complete(next_difference, 0);
}

int main(void)
{
    TimeRecord a, b;
    test_quirk_timescale_rounding();
    test_quirk_timescale_int64_min();
    test_recorded_timescale_corpus();

    CHECK(sizeof(TimeRecord)==16);
    CHECK(offsetof(TimeRecord,scale)==8);
    CHECK(offsetof(TimeRecord,base)==12);

    a = record(1200,600);
    ConvertTimeScale(&a,48000);
    CHECK(value(a)==96000 && a.scale==48000 && !a.base);

    a = record(-3,2);
    ConvertTimeScale(&a,3);
    /* QUIRK: scale increase adds one after signed truncation. */
    CHECK(value(a)==-3 && a.scale==3);

    a = record(-1,3);
    ConvertTimeScale(&a,2);
    CHECK(value(a)==-1 && a.scale==2);

    a = record(1,2);
    ConvertTimeScale(&a,3);
    CHECK(value(a)==2 && a.scale==3);

    a = record(INT64_MIN,1);
    ConvertTimeScale(&a,1);
    CHECK(value(a)==INT64_MIN);

    /* Recorded Apple overflow witness, direct-fresh:27:1. The old
     * (INT64_MAX, 1, 2) assumption is tested as a legacy helper contract
     * above. Its Apple result is now covered by the additional witness. */
    a = record(INT64_MAX,1);
    ConvertTimeScale(&a,3);
    CHECK(value(a)==INT64_C(9223372032559808514) && a.scale==3);

    a = record(INT64_MAX,1);
    ConvertTimeScale(&a,2);
    CHECK(value(a)==INT64_C(9223372032559808512) && a.scale==2 && !a.base);

    a = record(-INT64_MAX,2);
    b = record(INT64_MAX,1);
    AddTime(&a,&b);
    CHECK(value(a)==INT64_MAX && a.scale==2);
    CHECK(value(b)==INT64_MAX && b.scale==1);

    a = record(INT64_MAX,2);
    SubtractTime(&a,&b);
    CHECK(value(a)==-INT64_MAX);

    a = record(1200,600);
    b = record(48000,48000);
    AddTime(&a,&b);
    CHECK(value(a)==1800);
    SubtractTime(&a,&b);
    CHECK(value(a)==1200);

    a = record(15,600);
    AddTime(&a,&a);
    CHECK(value(a)==30);
    SubtractTime(&a,&a);
    CHECK(value(a)==0 && a.scale==600 && !a.base);

    a = record(INT64_MAX,1);
    b = record(1,1);
    AddTime(&a,&b);
    CHECK(value(a)==INT64_MAX);

    a = record(INT64_MIN,1);
    SubtractTime(&a,&b);
    CHECK(value(a)==INT64_MIN);

    a = record(123,600);
    ConvertTimeScale(&a,0);
    CHECK(value(a)==123 && a.scale==600);

    b = record(1,0);
    AddTime(&a,&b);
    CHECK(value(a)==123 && a.scale==600);

    AddTime(NULL,&b);
    SubtractTime(&a,NULL);
    ConvertTimeScale(NULL,1);
    CHECK(value(a)==123);

    printf("QT_TIME_RECORDS checks=%u failures=%u\n",checks,failures);
    return failures != 0;
}

#else
int main(void)
{
    puts("QT_TIME_RECORDS: i386 API only");
    return 0;
}
#endif
