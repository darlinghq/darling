/* SPDX-License-Identifier: GPL-3.0-only */
/* Built with the address sanitizer: a write past a buffer on the stack is an error, which is the fault that describe_screen and the others have on a
   64-bit host, where Darling's BitMap is 18 bytes and not 14. */
/* The addresses and handles that classic_init.c works on, on the real zone heap (toolbox_mocks.h): InitGraf (the address of thePort, and the
   QuickDraw globals below it, A5's variable), the global width table that FMSwapFont leaves (its handle in WidthTabHandle and the block in WidthPtr)
   and the strings of ParamText (DAStrings). A guest address is not a host pointer, and a program's handle holds a 4-byte master pointer. Every case runs
   in a process of its own, so that one that reads through a wrong pointer fails alone. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_qd.h"
#include "classic_be.h"
#include "classic_glue.h"
#include "classic_grafport.h"
#include "classic_init.h"
#include "classic_internal.h"
#include "classic_mem.h"
#include "classic_test.h"
#include "events_mock.h"
#include "toolbox_mocks.h"

/* ---- Darling's QuickDraw, as much as these cases use ---- */
static void put_pattern(void *buf, uint8_t v) { memset(buf, v, CFM_QD_PATTERN_SIZE); }
static void mock_White(void *b) { put_pattern(b, 0); }
static void mock_Black(void *b) { put_pattern(b, 0xFF); }
static void mock_Gray(void *b) { put_pattern(b, 0xAA); }
static void mock_LightGray(void *b) { put_pattern(b, 0x88); }
static void mock_DarkGray(void *b) { put_pattern(b, 0x77); }
static void mock_Arrow(void *b) { memset(b, 0x11, CFM_QD_CURSOR_SIZE); }
/* Darling's own records, as this host lays them out (QD.h, packed to 2: pointers of the host's size, the host's byte order): a BitMap is the base address,
   rowBytes and the bounds (14 bytes with 4-byte pointers, 18 with 8-byte ones), a GDevice has gdPMap after three shorts, two handles, a short, and
   the PixMap has its rowBytes after the base address. A test that writes the classic 14-byte big-endian BitMap here would hide what a 64-bit host does. */
enum { P = sizeof(void *), NATIVE_BITMAP = P + 10, NATIVE_GD_PMAP = 10 + 3 * P };
static void *screen_base, *pixmap_base;  /* the host addresses of the screen's pixels, as QuickDraw says them and as the device's pixel map does */
static void native_bitmap(uint8_t *b, void *base, int16_t row_bytes)
{
	const int16_t rest[5] = { row_bytes, 0, 0, 480, 640 };

	memset(b, 0, NATIVE_BITMAP);
	memcpy(b, &base, sizeof base);
	memcpy(b + P, rest, sizeof rest);
}
static void mock_ScreenBits(void *b) { native_bitmap(b, screen_base, 64); }
static uint8_t gd_record[128], pixmap_record[NATIVE_BITMAP + 64], *gd_pointer = gd_record, *pixmap_pointer = pixmap_record;
static void *mock_GetMainDevice(void)
{
	void *pixmap_handle = &pixmap_pointer;

	native_bitmap(pixmap_record, pixmap_base, (int16_t)(0x8000 | 128));  /* the PixMap's rowBytes has its flag bit set */
	memcpy(gd_record + NATIVE_GD_PMAP, &pixmap_handle, sizeof pixmap_handle);
	return &gd_pointer;
}
static int16_t mock_SetDepth(void *device, int16_t depth, int16_t which, int16_t flags) { (void)device; (void)depth; (void)which; (void)flags; return 0; }
static int16_t mock_MemError(void) { return 0; }
static void mock_ParamText(const uint8_t *a, const uint8_t *b, const uint8_t *c, const uint8_t *d) { (void)a; (void)b; (void)c; (void)d; }
static void mock_GetPort(void **port) { static int dummy; *port = &dummy; }
static int16_t mock_GetPortTextFont(void *p) { (void)p; return 1; }
static int16_t mock_GetPortTextSize(void *p) { (void)p; return 12; }
static uint8_t mock_GetPortTextFace(void *p) { (void)p; return 0; }
static void mock_TextFont(int16_t v) { (void)v; }
static void mock_TextSize(int16_t v) { (void)v; }
static void mock_TextFace(int16_t v) { (void)v; }
static int16_t mock_CharWidth(int16_t c) { (void)c; return 5; }
static void *mock_FMSwapFont(const void *in)
{
	static uint8_t answer[26];  /* errNum noErr: the first two bytes are 0 */

	(void)in;
	return answer;
}

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
#define E(n, f) { n, (void (*)(void))f }
		E("GetQDGlobalsWhite", mock_White), E("GetQDGlobalsBlack", mock_Black), E("GetQDGlobalsGray", mock_Gray),
		E("GetQDGlobalsLightGray", mock_LightGray), E("GetQDGlobalsDarkGray", mock_DarkGray), E("GetQDGlobalsArrow", mock_Arrow),
		E("GetQDGlobalsScreenBits", mock_ScreenBits), E("GetMainDevice", mock_GetMainDevice), E("MemError", mock_MemError),
		E("ParamText", mock_ParamText), E("GetPort", mock_GetPort), E("GetPortTextFont", mock_GetPortTextFont),
		E("GetPortTextSize", mock_GetPortTextSize), E("GetPortTextFace", mock_GetPortTextFace), E("TextFont", mock_TextFont),
		E("TextSize", mock_TextSize), E("TextFace", mock_TextFace), E("CharWidth", mock_CharWidth), E("FMSwapFont", mock_FMSwapFont), E("SetDepth", mock_SetDepth) };
#undef E
	void (*f)(void) = tb_import(name);
	size_t i;

	for (i = 0; f == NULL && i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			f = t[i].f;
	if (f == NULL)
		fprintf(stderr, "check_init_handles: the import %s is not mocked\n", name);
	return f != NULL ? f : (void (*)(void))abort;
}
void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

/* ---- the cases: each starts on fresh guest memory in a process of its own ---- */
enum { WT_FID = 1036 };  /* the family in the global width table */
static struct classic_grafport gp;
static uint8_t *low;

static uint32_t lowmem_at(const char *name, uint32_t size)
{
	uint32_t at = 0;
	struct classic_error err;

	return classic_lowmem_address(name, size, &at, &err) == CLASSIC_OK ? at : 0;
}
static int zone_pointer(const void *p) { return (const uint8_t *)p >= tb.mem + TB_ZONE && (const uint8_t *)p < tb.mem + TB_ZONE + TB_ZONE_SIZE; }

static int case_init_graf(void)
{
	uint8_t *a5_variable = tb_scratch(4), *qd = tb_scratch(CFM_QD_SPAN + 16), *the_port = qd + CFM_QD_BELOW_THEPORT;

	classic_init_bind(&tb.env, &gp, tb_guest(a5_variable), low, 1);
	classic_InitGraf(the_port);  /* the glue has made the guest address of the parameter a host pointer */
	return !(classic_get32(a5_variable) == tb_guest(the_port)             /* A5 points at thePort */
		&& classic_get32(qd + CFM_QD_AT_RANDSEED) == 1 && classic_get32(qd + CFM_QD_AT_SCREENBITS) == 0x40000000u  /* the globals below it */
		&& gp.the_port_slot == the_port && gp.rand_seed_slot == qd);
}

static int case_init_screen(void)  /* the launch gives the screen's globals to low memory */
{
	const uint32_t scrn_base = lowmem_at("ScrnBase", 4), screen_row = lowmem_at("ScreenRow", 2);

	classic_init_bind(&tb.env, &gp, 0, low, 8);
	classic_init_screen();
	return !(scrn_base != 0 && classic_get32(low + scrn_base) == 0x40000000u && classic_get16(low + screen_row) == 64);
}

static int case_init_screen_out_of_reach(void)  /* pixels outside guest memory have no guest address: 0, not the cut pointer */
{
	const uint32_t scrn_base = lowmem_at("ScrnBase", 4);

	if (sizeof(void *) == 4)
		return 0;
	screen_base = (void *)((uintptr_t)tb.env.base + 0x100000000ull);
	classic_init_bind(&tb.env, &gp, 0, low, 8);
	classic_init_screen();
	return !(scrn_base != 0 && classic_get32(low + scrn_base) == 0);
}

static int case_set_depth(void)  /* SetDepth reads the device's pixel map and makes qd.screenBits again, which is 14 bytes */
{
	uint8_t *a5_variable = tb_scratch(4), *qd = tb_scratch(CFM_QD_SPAN + 16), *the_port = qd + CFM_QD_BELOW_THEPORT, arrow[4];
	const uint32_t scrn_base = lowmem_at("ScrnBase", 4), screen_row = lowmem_at("ScreenRow", 2);

	classic_init_bind(&tb.env, &gp, tb_guest(a5_variable), low, 1);
	classic_InitGraf(the_port);
	memcpy(arrow, qd + CFM_QD_AT_ARROW, sizeof arrow);
	if (classic_SetDepth(&gd_pointer, 8, 0, 0) != 0)
		return 1;
	return !(memcmp(arrow, qd + CFM_QD_AT_ARROW, sizeof arrow) == 0  /* the field after qd.screenBits is not written over */
		&& classic_get32(qd + CFM_QD_AT_SCREENBITS) == 0x40000000u && classic_get16(qd + CFM_QD_AT_SCREENBITS + 4) == 64
		&& classic_get32(low + scrn_base) == 0x41000000u && classic_get16(low + screen_row) == 128);
}

static int case_width_table(void)
{
	uint8_t *request = tb_scratch(16), *handle, *block;
	uint32_t h_at = lowmem_at("WidthTabHandle", 4), p_at = lowmem_at("WidthPtr", 4);

	classic_init_bind(&tb.env, &gp, 0, low, 1);
	classic_put16(request, 3);  /* family 3 */
	classic_FMSwapFont(request);
	if (h_at == 0 || p_at == 0 || classic_get32(low + h_at) == 0)
		return 1;
	handle = tb_host(classic_get32(low + h_at));
	block = tb_host(classic_get32(low + p_at));
	return !(zone_pointer(handle) && block == tb_host(classic_get32(handle)) && zone_pointer(block) && classic_get16(block + WT_FID) == 3);
}

static int case_param_text(void)
{
	uint8_t *a = tb_scratch(8), *b = tb_scratch(8), *slot;
	uint32_t at = lowmem_at("DAStrings", 16);
	int i;

	if (at == 0)
		return 1;
	memcpy(a, "\5Hello", 6);
	memcpy(b, "\2Hi", 3);
	classic_init_bind(&tb.env, &gp, 0, low, 1);
	classic_ParamText(a, NULL, b, a);
	for (i = 0; i < 4; i++) {
		const uint8_t *want = i == 0 || i == 3 ? a : i == 2 ? b : (const uint8_t *)"\0";
		uint8_t *h, *data;

		slot = low + at + 4 * i;
		if (classic_get32(slot) == 0)
			return 1;
		h = tb_host(classic_get32(slot));
		data = tb_host(classic_get32(h));
		if (!zone_pointer(h) || !zone_pointer(data) || memcmp(data, want, 1u + want[0]) != 0)
			return 1;
	}
	classic_ParamText(b, b, b, b);  /* the handles are resized and filled again */
	for (i = 0; i < 4; i++) {
		uint8_t *data = tb_host(classic_get32(tb_host(classic_get32(low + at + 4 * i))));

		if (memcmp(data, b, 3) != 0)
			return 1;
	}
	return 0;
}

static const struct { const char *name; int (*run)(void); } cases[] = {
	{ "InitGraf: thePort, the globals below it and A5's variable are found in guest memory", case_init_graf },
	{ "classic_init_screen: ScrnBase and ScreenRow come from QuickDraw's own BitMap", case_init_screen },
	{ "classic_init_screen: pixels outside guest memory give ScrnBase 0", case_init_screen_out_of_reach },
	{ "SetDepth: the device's pixel map is found at the host's offset, and qd.screenBits stays 14 bytes", case_set_depth },
	{ "FMSwapFont: WidthTabHandle and WidthPtr name the handle and its table", case_width_table },
	{ "ParamText: DAStrings holds handles of the program's zone with the strings", case_param_text },
};

int main(void)
{
	size_t i;

	for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		pid_t pid;
		int status = 0, refused;

		fflush(stdout);
		if ((pid = fork()) == 0) {
			if ((refused = tb_open()) != 0)
				_exit(refused);
			low = tb.mem + TB_LOWMEM;
			memset(&gp, 0, sizeof gp);
			screen_base = tb_host(0x40000000u);
			pixmap_base = tb_host(0x41000000u);
			_exit(cases[i].run());
		}
		waitpid(pid, &status, 0);
		CHECK(cases[i].name, WIFEXITED(status) && WEXITSTATUS(status) == 0);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
