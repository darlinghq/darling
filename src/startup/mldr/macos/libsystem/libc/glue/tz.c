// SPDX-License-Identifier: GPL-3.0-only
// There is no time zone database: every broken-down time is UTC, and a null tm_zone falls back to __utc.
#ifdef __aarch64__ // only the arm64 libSystem has strftime
#include <time.h>

const char __utc[] = "UTC";

const char *__tm_to_tzname(const struct tm *tm) { return tm->__tm_zone ? tm->__tm_zone : __utc; }
#endif
