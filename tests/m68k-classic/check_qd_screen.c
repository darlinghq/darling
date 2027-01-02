/* SPDX-License-Identifier: GPL-3.0-only */
/* The main screen as classic_qd_carbon.c gets it from Darling's QuickDraw (screen_view, use_screen, device_pixmap): the GDevice and the PixMap are
   Darling's records as the host lays them out (QD.h packed to 2: pointers of the host's size and the host's byte order), the seam gives the classic
   ones (classic_grafport.h: a 50-byte big-endian PixMap, a big-endian Rect, guest addresses). Each case runs in a process of its own. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_mem.h"
#include "classic_qd_carbon.h"
#include "classic_test.h"
#include "toolbox_mocks.h"

/* the offsets in Darling's records for pointers of P bytes (QD.h): PixMap after the base address and rowBytes, GDevice gdPMap and gdRect */
enum { P = sizeof(void *), NATIVE_PIXMAP = P + 38 + 2 * P, NATIVE_GD_PMAP = 10 + 3 * P, NATIVE_GD_RECT = 14 + 5 * P };
static uint8_t pixmap_record[NATIVE_PIXMAP], gd_record[128], gd_other[128], *pixmap_pointer = pixmap_record, *gd_pointer = gd_record, *other_pointer = gd_other;
static void *seen_handle, *screen_base;
static int current_is_main;  /* GetGDevice says the main device */

static void put_short(uint8_t *at, int16_t v) { memcpy(at, &v, sizeof v); }
static void put_long(uint8_t *at, int32_t v) { memcpy(at, &v, sizeof v); }
static void put_pointer(uint8_t *at, const void *p) { memcpy(at, &p, sizeof p); }

/* every field has a value of its own, so that an entry of the conversion table that is wrong cannot pass: the classic record that they must give */
static const int16_t test_bounds[4] = { 7, 9, 480, 640 };
static void expected_classic(uint8_t out[50], uint32_t base)
{
	memset(out, 0, 50);
	classic_put32(out, base);
	classic_put16(out + 4, 0x8040);
	classic_put16(out + 6, 7); classic_put16(out + 8, 9); classic_put16(out + 10, 480); classic_put16(out + 12, 640);
	classic_put16(out + 14, 0x0102);  /* pmVersion */
	classic_put16(out + 16, 0x0304);  /* packType */
	classic_put32(out + 18, 0x05060708u);  /* packSize */
	classic_put32(out + 22, 0x00480000u);  /* hRes */
	classic_put32(out + 26, 0x00490000u);  /* vRes */
	classic_put16(out + 30, 16);  /* pixelType */
	classic_put16(out + 32, 8);  /* pixelSize */
	classic_put16(out + 34, 3);  /* cmpCount */
	classic_put16(out + 36, 5);  /* cmpSize */
	classic_put32(out + 38, 0x12345678u);  /* planeBytes (pixelFormat) */
	classic_put32(out + 42, 0x42000000u);  /* pmTable */
	classic_put32(out + 46, 0x43000000u);  /* pmReserved (pmExt) */
}

static void build_records(void)
{
	void *pixmap_handle = &pixmap_pointer;
	uint8_t *pm = pixmap_record;

	memset(pixmap_record, 0, sizeof pixmap_record);
	put_pointer(pm, screen_base);
	put_short(pm + P, (int16_t)0x8040);
	memcpy(pm + P + 2, test_bounds, sizeof test_bounds);
	put_short(pm + P + 10, 0x0102);
	put_short(pm + P + 12, 0x0304);
	put_long(pm + P + 14, 0x05060708);
	put_long(pm + P + 18, 0x00480000);
	put_long(pm + P + 22, 0x00490000);
	put_short(pm + P + 26, 16);
	put_short(pm + P + 28, 8);
	put_short(pm + P + 30, 3);
	put_short(pm + P + 32, 5);
	put_long(pm + P + 34, 0x12345678);
	put_pointer(pm + P + 38, tb_host(0x42000000u));
	put_pointer(pm + P + 38 + P, tb_host(0x43000000u));
	memset(gd_record, 0, sizeof gd_record);
	put_pointer(gd_record + NATIVE_GD_PMAP, pixmap_handle);
	memcpy(gd_record + NATIVE_GD_RECT, test_bounds, sizeof test_bounds);
	memcpy(gd_other, gd_record, sizeof gd_other);
}

static void *mock_GetMainDevice(void) { return &gd_pointer; }
static void *mock_GetGDevice(void) { return current_is_main ? (void *)&gd_pointer : (void *)&other_pointer; }
static void mock_UsePixels(void *port, void **pixels) { (void)port; seen_handle = pixels; }

void (*classic_glue_import(const char *name))(void)
{
	void (*f)(void) = tb_import(name);

	if (f == NULL && !strcmp(name, "GetMainDevice"))
		f = (void (*)(void))mock_GetMainDevice;
	else if (f == NULL && !strcmp(name, "GetGDevice"))
		f = (void (*)(void))mock_GetGDevice;
	else if (f == NULL && !strcmp(name, "_QDPortUsePixels"))
		f = (void (*)(void))mock_UsePixels;
	if (f == NULL)
		fprintf(stderr, "check_qd_screen: the import %s is not mocked\n", name);
	return f != NULL ? f : (void (*)(void))abort;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static int pixmap_is_classic(const uint8_t *pm, uint32_t base)
{
	uint8_t want[50];

	expected_classic(want, base);
	return memcmp(pm, want, 50) == 0;
}

static int case_screen_view(void)
{
	const struct classic_qd_host *q = classic_qd_carbon_host();
	struct classic_qd_screen s;

	if (!q->screen_view(q->ctx, &s))
		return 1;
	return !(pixmap_is_classic(s.pixmap, 0x40000000u) && s.rect.top == 7 && s.rect.left == 9 && s.rect.bottom == 480 && s.rect.right == 640);
}

static int case_out_of_reach(void)  /* pixels that are not in guest memory: the seam says there are none */
{
	const struct classic_qd_host *q = classic_qd_carbon_host();
	struct classic_qd_screen s;

	if (sizeof(void *) == 4)
		return 0;
	screen_base = (void *)((uintptr_t)tb.env.base + 0x100000000ull);
	build_records();
	return q->screen_view(q->ctx, &s) ? 1 : 0;
}

static int case_device_out_of_reach(void)  /* another device whose pixels are not in guest memory: no map, as for the main screen */
{
	const struct classic_qd_host *q = classic_qd_carbon_host();

	if (sizeof(void *) == 4)
		return 0;
	screen_base = (void *)((uintptr_t)tb.env.base + 0x100000000ull);
	build_records();
	return q->device_pixmap(q->ctx) != NULL;
}

static int case_device_no_pixels(void)  /* a device that NewGDevice made has a map without a base address: the program gets it, with its color table */
{
	const struct classic_qd_host *q = classic_qd_carbon_host();
	uint8_t want[50];
	const uint8_t *pm;

	screen_base = NULL;
	build_records();
	pm = q->device_pixmap(q->ctx);
	expected_classic(want, 0);
	return !(pm != NULL && memcmp(pm, want, 50) == 0 && classic_get32(pm + 42) == 0x42000000u);
}

static int case_use_screen(void)
{
	const struct classic_qd_host *q = classic_qd_carbon_host();

	return !(q->use_screen(q->ctx, NULL) && seen_handle == &pixmap_pointer);
}

static int case_device_pixmap(void)
{
	const struct classic_qd_host *q = classic_qd_carbon_host();
	const uint8_t *pm = q->device_pixmap(q->ctx);

	return !(pm != NULL && pixmap_is_classic(pm, 0x40000000u));
}

static int case_device_is_main(void)  /* the current device is the main one: it is not "another" device */
{
	const struct classic_qd_host *q = classic_qd_carbon_host();

	current_is_main = 1;
	return q->device_pixmap(q->ctx) != NULL;
}

static const struct { const char *name; int (*run)(void); } cases[] = {
	{ "screen_view: the main device's pixel map and rectangle, in the classic layout", case_screen_view },
	{ "screen_view: pixels outside guest memory give no screen", case_out_of_reach },
	{ "device_pixmap: pixels outside guest memory give no map", case_device_out_of_reach },
	{ "device_pixmap: a map with no base address is given, with its color table", case_device_no_pixels },
	{ "use_screen: the port gets the device's pixel map handle", case_use_screen },
	{ "device_pixmap: another device's pixel map, in the classic layout", case_device_pixmap },
	{ "device_pixmap: the main device is not another device", case_device_is_main },
};

int main(void)
{
	size_t i;

	for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		pid_t pid;
		int status = 0, r;

		fflush(stdout);
		if ((pid = fork()) == 0) {
			if ((r = tb_open()) != 0)
				_exit(r);
			screen_base = tb_host(0x40000000u);
			build_records();
			r = cases[i].run();
			fflush(stdout);
			_exit(r);
		}
		waitpid(pid, &status, 0);
		CHECK(cases[i].name, WIFEXITED(status) && WEXITSTATUS(status) == 0);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
