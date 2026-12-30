/* SPDX-License-Identifier: GPL-3.0-only */
/* A fake of Darling's Carbon for the classic Toolbox tests: the File Manager of one volume (-100) with directories 2 (the root),
   100 and 200 and two files, the Memory Manager, Gestalt, and the Window Manager and QuickDraw calls the classic layer makes, answering
   with values of its own and recording every call. The includer defines FK_GUEST(address, length), the host pointer of guest memory
   (a flat array in the unit test, the harness's arena in the PEF tests), and includes classic_be.h and string.h first. */
#ifndef FAKE_CLASSIC_CARBON_H
#define FAKE_CLASSIC_CARBON_H

/* ---- the fake Carbon: one volume (-100) with directories 2 (the root), 100 and 200, and two files ---- */

static struct { char name[40]; uint32_t args[8]; } calls[256];
static unsigned ncalls;
static int timer_state;
static int16_t default_vol;
static int32_t default_dir;
static uint32_t next_ptr, next_rgn;
static int memerr_set;
static int16_t memerr_value;
static struct { int dir; char name[32]; int present; uint8_t finfo[16]; int locked; } files[] = {
	{ 100, "Data", 1, { 'T', 'E', 'X', 'T', 'x', 'x', 'x', 'x' } },
	{ 2, "Root", 1, { 0 } },
};

static int dir_exists(int32_t d)
{
	return d == 2 || d == 100 || d == 200;
}

static int find_file(int dir, const char *name)
{
	unsigned i;

	for (i = 0; i < sizeof files / sizeof files[0]; i++)
		if (files[i].present && files[i].dir == dir && strcmp(files[i].name, name) == 0)
			return (int)i;
	return -1;
}

static int called(unsigned n, const char *name)
{
	return n < ncalls && n < 256 && strcmp(calls[n].name, name) == 0;
}

static uint32_t rd32(uint32_t a) { return classic_get32(FK_GUEST(a, 4)); }
static uint32_t rd16(uint32_t a) { return classic_get16(FK_GUEST(a, 2)); }
static void wr32(uint32_t a, uint32_t v) { classic_put32(FK_GUEST(a, 4), v); }
static void wr16(uint32_t a, uint32_t v) { classic_put16(FK_GUEST(a, 2), (uint16_t)v); }

static void pascal_to_c(uint32_t a, char out[40])
{
	uint8_t *p = a != 0 ? FK_GUEST(a, 1) : NULL;
	unsigned n = p != NULL ? p[0] : 0;

	if (n > 31)
		n = 31;
	if (p != NULL)
		memcpy(out, FK_GUEST(a + 1, n), n);
	out[n] = 0;
}

static int g_carbon(void *ctx, const char *name, const uint32_t a[8], uint32_t *r3)
{
	char s[40];

	(void)ctx;
	if (ncalls < 256) {
		snprintf(calls[ncalls].name, sizeof calls[0].name, "%s", name);
		memcpy(calls[ncalls].args, a, sizeof calls[0].args);
	}
	ncalls++;
	*r3 = 0;
	if (strcmp(name, "HGetVol") == 0) {
		if (a[0] != 0) {
			uint8_t *p = FK_GUEST(a[0], 5);

			p[0] = 4;
			memcpy(p + 1, "Disk", 4);
		}
		wr16(a[1], (uint32_t)(uint16_t)default_vol);
		wr32(a[2], (uint32_t)default_dir);
	} else if (strcmp(name, "HSetVol") == 0) {
		int16_t vol = (int16_t)(a[1] & 0xFFFF);
		int32_t dir = (int32_t)a[2];

		pascal_to_c(a[0], s);
		if (s[0] != 0 && strcmp(s, "Disk") != 0)
			*r3 = (uint32_t)(int32_t)-35;
		else if (vol != 0 && vol != (int16_t)BOOT)
			*r3 = (uint32_t)(int32_t)-35;
		else if (dir != 0 && !dir_exists(dir))
			*r3 = (uint32_t)(int32_t)-120;  /* dirNFErr */
		else if (dir != 0)
			default_dir = dir;
	} else if (strcmp(name, "FSMakeFSSpec") == 0) {
		int16_t vol = (int16_t)(a[0] & 0xFFFF);
		int32_t dir = (int32_t)a[1];
		uint8_t *spec = FK_GUEST(a[3], 70);
		int f;

		pascal_to_c(a[2], s);
		memset(spec, 0, 70);
		if (vol != 0 && vol != (int16_t)BOOT) {
			*r3 = (uint32_t)(int32_t)-35;
		} else {
			if (dir == 0)
				dir = default_dir;
			if (!dir_exists(dir)) {
				*r3 = (uint32_t)(int32_t)-43;
			} else {
				classic_put16(spec, BOOT);
				classic_put32(spec + 2, (uint32_t)dir);
				spec[6] = (uint8_t)strlen(s);
				memcpy(spec + 7, s, strlen(s));
				f = s[0] != 0 ? find_file(dir, s) : 0;
				*r3 = (uint32_t)(int32_t)(f < 0 ? -43 : 0);
			}
		}
	} else if (strcmp(name, "FSpOpenDF") == 0 || strcmp(name, "FSpDelete") == 0 || strcmp(name, "FSpGetFInfo") == 0
		|| strcmp(name, "FSpSetFInfo") == 0
		|| strcmp(name, "FSpRename") == 0 || strcmp(name, "FSpSetFLock") == 0 || strcmp(name, "FSpRstFLock") == 0) {
		uint8_t *spec = FK_GUEST(a[0], 70);
		char fname[40];
		int f;

		memcpy(fname, spec + 7, spec[6]);
		fname[spec[6]] = 0;
		f = find_file((int)classic_get32(spec + 2), fname);
		if (f < 0) {
			*r3 = (uint32_t)(int32_t)-43;
		} else if (strcmp(name, "FSpOpenDF") == 0) {
			wr16(a[2], 7);
		} else if (strcmp(name, "FSpDelete") == 0) {
			files[f].present = 0;
		} else if (strcmp(name, "FSpRename") == 0) {
			pascal_to_c(a[1], files[f].name);
		} else if (strcmp(name, "FSpSetFLock") == 0 || strcmp(name, "FSpRstFLock") == 0) {
			files[f].locked = strcmp(name, "FSpSetFLock") == 0;
		} else if (strcmp(name, "FSpGetFInfo") == 0) {
			memcpy(FK_GUEST(a[1], 16), files[f].finfo, 16);
		} else {
			memcpy(files[f].finfo, FK_GUEST(a[1], 16), 16);
		}
	} else if (strcmp(name, "NewPtrClear") == 0) {
		*r3 = next_ptr;
		next_ptr += 0x100;
	} else if (strcmp(name, "NewHandleClear") == 0) {
		/* the master pointer at the handle, the zeroed block 16 bytes on */
		*r3 = next_ptr;
		memset(FK_GUEST(next_ptr, 16 + a[0]), 0, 16 + a[0]);
		wr32(next_ptr, next_ptr + 16);
		next_ptr += 0x100;
	} else if (strcmp(name, "LMSetMemErr") == 0) {
		memerr_set = 1;
		memerr_value = (int16_t)(a[0] & 0xFFFF);
	} else if (strcmp(name, "Gestalt") == 0) {
		wr32(a[1], a[0] == 0x73797376u ? 0x0904u : 0x00000028u);
	} else if (strcmp(name, "FrontWindow") == 0) {
		*r3 = 0x50000000u;
	} else if (strcmp(name, "GetWindowList") == 0) {
		*r3 = 0x50000030u;  /* a hidden window before the front one */
	} else if (strcmp(name, "GetNextWindow") == 0) {
		*r3 = a[0] == 0x50000000u ? 0x50000010u : a[0] == 0x50000010u ? 0x50000020u : 0;
	} else if (strcmp(name, "IsWindowVisible") == 0) {
		*r3 = a[0] == 0x50000010u ? 0xAB00u : 1;  /* the second window is hidden: only the low byte is the Boolean */
	} else if (strcmp(name, "GetWindowPort") == 0) {
		*r3 = a[0] + 1;
	} else if (strcmp(name, "GetPortBounds") == 0 || strcmp(name, "GetWindowPortBounds") == 0) {
		uint32_t rect = strcmp(name, "GetPortBounds") == 0 ? a[1] : a[1];

		wr16(rect, 5); wr16(rect + 2, 6); wr16(rect + 4, 105); wr16(rect + 6, 206);
	} else if (strcmp(name, "GetWindowBounds") == 0) {
		wr16(a[2], 50); wr16(a[2] + 2, 60); wr16(a[2] + 4, 150); wr16(a[2] + 6, 260);
	} else if (strcmp(name, "NewRgn") == 0) {
		*r3 = next_rgn += 0x10;
	} else if (strcmp(name, "GetQDGlobalsScreenBits") == 0) {
		wr16(a[0] + 6, 0); wr16(a[0] + 8, 0); wr16(a[0] + 10, 768); wr16(a[0] + 12, 1024);
	} else if (strcmp(name, "NewGWorld") == 0) {
		wr32(a[0], 0x60000000u);
	}
	return 1;
}


#endif
