/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The clock arithmetic behind movie playback, with an injected clock, so it
 * needs no Darwin system and no sleeping. */
#include <stdio.h>
#include "qt_timeline.h"

static unsigned checks, failures;
#define CHECK(x) do { ++checks; if (!(x)) { \
    ++failures; printf("FAIL %d %s\n", __LINE__, #x); \
} } while (0)

#define MS 1000000ull
#define NORMAL 0x00010000

int main(void)
{
    struct qt_timeline t;

    CHECK(qt_timeline_init(&t, 600, 300) == 0);
    CHECK(t.rate == 0 && t.preferred_rate == NORMAL);

    /* Stopped: no movement. */
    qt_timeline_advance(&t, 1000 * MS);
    CHECK(t.position == 0);
    CHECK(!qt_timeline_done(&t));

    /* Normal speed: 100 ms is 60 units at scale 600. */
    qt_timeline_set_rate(&t, NORMAL, 1000 * MS);
    qt_timeline_advance(&t, 1100 * MS);
    CHECK(t.position == 60);
    /* Fractions are kept: three 1 ms steps of 0.6 unit make 1 unit. */
    qt_timeline_advance(&t, 1101 * MS);
    qt_timeline_advance(&t, 1102 * MS);
    qt_timeline_advance(&t, 1103 * MS);
    CHECK(t.position == 61);

    /* Double speed, then clamped at the end. */
    qt_timeline_set_rate(&t, 2 * NORMAL, 1103 * MS);
    qt_timeline_advance(&t, 1203 * MS);
    CHECK(t.position == 181);
    CHECK(!qt_timeline_done(&t));
    qt_timeline_advance(&t, 5000 * MS);
    CHECK(t.position == 300);
    CHECK(qt_timeline_done(&t));
    qt_timeline_advance(&t, 9000 * MS);
    CHECK(t.position == 300);

    /* Half speed backwards from the end, clamped at the beginning. */
    qt_timeline_seek(&t, 300, 10000 * MS);
    qt_timeline_set_rate(&t, -NORMAL / 2, 10000 * MS);
    CHECK(!qt_timeline_done(&t));
    qt_timeline_advance(&t, 10100 * MS);
    CHECK(t.position == 270);
    qt_timeline_advance(&t, 20000 * MS);
    CHECK(t.position == 0);
    CHECK(qt_timeline_done(&t));

    /* Rate 0 at the beginning is not done; at the end it is. */
    qt_timeline_set_rate(&t, 0, 20000 * MS);
    CHECK(!qt_timeline_done(&t));
    qt_timeline_seek(&t, 999, 20000 * MS);
    CHECK(t.position == 300 && qt_timeline_done(&t));
    qt_timeline_seek(&t, -1, 20000 * MS);
    CHECK(t.position == 0);

    /* A clock that goes backwards changes nothing. */
    qt_timeline_set_rate(&t, NORMAL, 30000 * MS);
    qt_timeline_advance(&t, 29000 * MS);
    CHECK(t.position == 0);

    /* An empty movie is done at once. */
    CHECK(qt_timeline_init(&t, 600, 0) == 0);
    CHECK(qt_timeline_done(&t));

    printf("%u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
