/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the classic_*.c files; not an interface. */
#ifndef CLASSIC_INTERNAL_H
#define CLASSIC_INTERNAL_H

#include "classic_image.h"

enum classic_status classic_fail(struct classic_error *err, enum classic_status status, const char *fmt, ...)
	__attribute__((format(printf, 3, 4)));

/* Maps length bytes (rounded up to whole pages) into r through the host, checking what it returns: page aligned,
   at or above CLASSIC_LOWMEM_SIZE, ending at or below limit (img->address_limit). */
enum classic_status classic_map(const struct classic_host *host, uint64_t limit, uint32_t length, struct classic_region *r,
	struct classic_error *err);

/* Writes the documented initial values of the low-memory globals the builder owns (generated address list). */
enum classic_status classic_lowmem_init(struct classic_image *img, const struct classic_options *opt,
	struct classic_error *err);

#endif
