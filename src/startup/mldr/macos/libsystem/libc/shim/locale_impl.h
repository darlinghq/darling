/* SPDX-License-Identifier: GPL-3.0-only */
/* No locales and no thread pointer: the current locale is the C locale and messages are never translated. */
#include_next <locale_impl.h>
#undef CURRENT_LOCALE
#define CURRENT_LOCALE ((locale_t)0)
#undef LCTRANS
#define LCTRANS(msg, lc, loc) ((void)(lc), (void)(loc), (msg))
#undef LCTRANS_CUR
#define LCTRANS_CUR(msg) (msg)
