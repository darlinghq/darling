/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Stub of /usr/lib/libhvf.dylib. HVF renders 'hvgl' glyph parts (macOS 15.4 and later) and is not
 * implemented. FreeType's hvf driver links this library non-weakly and treats a zero storage size
 * or a non-zero open result as "unavailable", so this stub only has to load and report that.
 *
 * Signatures come from FreeType's callers (src/hvf/hvfobjs.c, src/hvf/hvfload.c, commit 08398e3).
 * FreeType does not define the argument types (they come from a header it does not ship), so the
 * parameter types here are inferred. Every argument is ignored, so a mismatch cannot change behavior.
 */

#include <stddef.h>
#include <stdint.h>

#define HVF_EXPORT __attribute__((visibility("default")))

/* Zero makes FreeType fail hvf_init_renderer() before it allocates anything. */
HVF_EXPORT size_t HVF_part_renderer_storage_size(void)
{
	return 0;
}

HVF_EXPORT int HVF_open_part_renderer(const void *hvgl, size_t hvgl_size, const void *hvpm,
	size_t hvpm_size, void *storage, size_t storage_size)
{
	(void)hvgl; (void)hvgl_size; (void)hvpm; (void)hvpm_size; (void)storage; (void)storage_size;
	return -1;
}

HVF_EXPORT void HVF_close_part_renderer(void *renderer)
{
	(void)renderer;
}

HVF_EXPORT void HVF_clear_part_cache(void *renderer)
{
	(void)renderer;
}

HVF_EXPORT int HVF_set_render_part(void *renderer, uint32_t part)
{
	(void)renderer; (void)part;
	return -1;
}

HVF_EXPORT uint32_t HVF_render_part_axis_count(void *renderer)
{
	(void)renderer;
	return 0;
}

HVF_EXPORT int HVF_set_axis_value(void *renderer, uint32_t axis, double value)
{
	(void)renderer; (void)axis; (void)value;
	return -1;
}

HVF_EXPORT int HVF_render_current_part(void *renderer, void *callback, void *user_data)
{
	(void)renderer; (void)callback; (void)user_data;
	return -1;
}
