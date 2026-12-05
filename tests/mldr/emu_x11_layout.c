#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "emu/emu_x11_layout.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// Offsets are written out by hand here, not taken from the table under test.
static void put32(uint8_t* b, size_t off, uint32_t v) { memcpy(b + off, &v, 4); }
static void put64(uint8_t* b, size_t off, uint64_t v) { memcpy(b + off, &v, 8); }

#define CANARY_LEN 16

// A guest buffer is `size` poisoned bytes then a canary; the expected one is zero, the listed u32 fields, the canary.
static void guest_init(uint8_t* g, size_t size)
{
	memset(g, 0xaa, size);
	memset(g + size, 0xcc, CANARY_LEN);
}

static int guest_is(const uint8_t* g, size_t size, const uint32_t* fields, size_t nfields)
{
	uint8_t want[256] = { 0 };
	memset(want + size, 0xcc, CANARY_LEN);
	for (size_t i = 0; i < nfields; i++)
		put32(want, fields[2 * i], fields[2 * i + 1]);
	return memcmp(g, want, size + CANARY_LEN) == 0;
}

static int overflows(int rc) { return rc == -EOVERFLOW; }

static void host_display(uint8_t* h)
{
	memset(h, 0xaa, EMU_X11_DISPLAY_HOST_SIZE);
	put32(h, 16, 7);                // fd
	put64(h, 152, 0x5678);          // request
	put32(h, 224, 2);               // default_screen
	put64(h, 232, 0x7f0000001000u); // screens: a host pointer the converter must not copy
}

static void test_display(void)
{
	uint8_t h[EMU_X11_DISPLAY_HOST_SIZE], g[EMU_X11_DISPLAY_GUEST_SIZE + CANARY_LEN];
	const uint32_t want[] = { 8, 7, 96, 0x5678, 132, 2, 140, 0x11223344 };
	host_display(h);
	guest_init(g, EMU_X11_DISPLAY_GUEST_SIZE);
	check(emu_x11_display_to_guest(h, g, 0x11223344) == 0 && guest_is(g, EMU_X11_DISPLAY_GUEST_SIZE, want, 4),
		"display fd, request, default_screen and the caller's screens land at the i386 offsets, the rest is zero");
	put64(h, 152, 0x100000005ull);
	const uint32_t wrapped[] = { 8, 7, 96, 5, 132, 2, 140, 1 };
	check(emu_x11_display_to_guest(h, g, 1) == 0 && guest_is(g, EMU_X11_DISPLAY_GUEST_SIZE, wrapped, 4),
		"a request of 0x100000005 keeps its low 32 bits (5) like native i386, and does not fail");
}

static void test_refresh(void)
{
	uint8_t h[EMU_X11_DISPLAY_HOST_SIZE], g[EMU_X11_DISPLAY_GUEST_SIZE + CANARY_LEN];
	host_display(h);
	guest_init(g, EMU_X11_DISPLAY_GUEST_SIZE);
	emu_x11_display_to_guest(h, g, 0x11223344);
	put32(h, 16, 99);
	put32(h, 224, 5);
	put64(h, 152, 0x2002);
	const uint32_t want[] = { 8, 7, 96, 0x2002, 132, 2, 140, 0x11223344 };
	check(emu_x11_display_refresh(h, g) == 0 && guest_is(g, EMU_X11_DISPLAY_GUEST_SIZE, want, 4),
		"refresh updates request and nothing else, though the host fd and default_screen changed");
	put64(h, 152, 0x300000007ull);
	const uint32_t wrapped[] = { 8, 7, 96, 7, 132, 2, 140, 0x11223344 };
	check(emu_x11_display_refresh(h, g) == 0 && guest_is(g, EMU_X11_DISPLAY_GUEST_SIZE, wrapped, 4),
		"refresh of a request over 32 bits wraps to the low half, never fails and leaves no partial update");
}

static void test_screen(void)
{
	uint8_t h[EMU_X11_SCREEN_HOST_SIZE], g[EMU_X11_SCREEN_GUEST_SIZE + CANARY_LEN];
	memset(h, 0xaa, sizeof(h));
	put64(h, 16, 0x4a0);
	put32(h, 24, 1920);
	put32(h, 28, 1080);
	put32(h, 32, 508);
	put32(h, 36, 285);
	put32(h, 56, 24);
	put64(h, 64, 0x7f0000002000u);
	guest_init(g, EMU_X11_SCREEN_GUEST_SIZE);
	const uint32_t want[] = { 8, 0x4a0, 12, 1920, 16, 1080, 20, 508, 24, 285, 36, 24, 40, 0x55667788 };
	check(emu_x11_screen_to_guest(h, g, 0x55667788) == 0 && guest_is(g, EMU_X11_SCREEN_GUEST_SIZE, want, 7),
		"screen root, size, size in mm, root_depth and the caller's root_visual land at the i386 offsets, the rest is zero");
	put64(h, 16, 1ull << 40);
	check(overflows(emu_x11_screen_to_guest(h, g, 1)), "a root window over 32 bits fails with -EOVERFLOW, not truncated");
}

static void test_host_screens(void)
{
	uint8_t d[EMU_X11_DISPLAY_HOST_SIZE] = { 0 }, scr[EMU_X11_SCREEN_HOST_SIZE] = { 0 };
	struct emu_x11_host_screens hs;
	check(emu_x11_host_screens(d, &hs) == -EINVAL && emu_x11_host_screens(NULL, &hs) == -EINVAL && emu_x11_host_screens(d, NULL) == -EINVAL,
		"a host display with no first Screen, or a NULL argument, fails with -EINVAL");
	put32(d, 224, 3);
	put32(d, 228, 2);
	put64(d, 232, (uintptr_t)scr);
	put64(scr, 64, 0x7f0000003000u);
	check(emu_x11_host_screens(d, &hs) == 0 && hs.default_screen == 3 && hs.nscreens == 2 && hs.screen0 == scr &&
		hs.root_visual == (const void*)(uintptr_t)0x7f0000003000u, "the host default screen, screen count, first Screen and its root Visual are read at the host offsets");
}

int main(void)
{
	test_host_screens();
	test_display();
	test_refresh();
	test_screen();
	uint8_t buf[EMU_X11_DISPLAY_HOST_SIZE] = { 0 };
	check(emu_x11_display_to_guest(NULL, buf, 0) == -EINVAL && emu_x11_screen_to_guest(buf, NULL, 0) == -EINVAL &&
		emu_x11_display_refresh(NULL, buf) == -EINVAL, "a NULL buffer fails with -EINVAL");
	printf("%s\n", failures ? "FAILED" : "all passed");
	return failures ? 1 : 0;
}
