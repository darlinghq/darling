/* SPDX-License-Identifier: GPL-3.0-only */
/* No locales and no thread pointer: the current locale is the C locale and messages are never translated. */
#include_next <locale_impl.h>
#undef CURRENT_LOCALE
#define CURRENT_LOCALE ((locale_t)0)
#undef LCTRANS
#define LCTRANS(msg, lc, loc) ((void)(lc), (void)(loc), (msg))
#undef LCTRANS_CUR
#define LCTRANS_CUR(msg) (msg)
/* musl's locale_impl.h takes its own pthread_impl.h, so its CURRENT_UTF8 would read the thread pointer and crash. Always UTF-8 here. */
#undef CURRENT_UTF8
#define CURRENT_UTF8 1
