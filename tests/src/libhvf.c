// Copyright (C) 2026 Darling Developers
//
// Guest test: /usr/lib/libhvf.dylib loads and reports that HVF part rendering is unavailable,
// which is what makes FreeType's hvf driver fall back. The test is linked against the library, so
// a prefix without it fails at load time, and a stub that reports success fails an assertion.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

size_t HVF_part_renderer_storage_size(void);
int HVF_open_part_renderer(const void *hvgl, size_t hvgl_size, const void *hvpm, size_t hvpm_size,
	void *storage, size_t storage_size);
void HVF_close_part_renderer(void *renderer);
void HVF_clear_part_cache(void *renderer);
int HVF_set_render_part(void *renderer, uint32_t part);
uint32_t HVF_render_part_axis_count(void *renderer);
int HVF_set_axis_value(void *renderer, uint32_t axis, double value);
int HVF_render_current_part(void *renderer, void *callback, void *user_data);

static int failures;

#define CHECK(cond) do { \
	if (cond) printf("PASS %s\n", #cond); \
	else { printf("FAIL %s\n", #cond); failures++; } \
} while (0)

int main(void)
{
	char storage[64] = {0};
	char table[16] = {0};

	CHECK(HVF_part_renderer_storage_size() == 0);
	CHECK(HVF_open_part_renderer(table, sizeof(table), NULL, 0, storage, sizeof(storage)) != 0);
	CHECK(HVF_set_render_part(storage, 0) != 0);
	CHECK(HVF_render_part_axis_count(storage) == 0);
	CHECK(HVF_set_axis_value(storage, 0, 0.5) != 0);
	CHECK(HVF_render_current_part(storage, NULL, NULL) != 0);
	HVF_clear_part_cache(storage);
	HVF_close_part_renderer(storage);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
