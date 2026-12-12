/* SPDX-License-Identifier: GPL-3.0-only */
/* The CFM-68K application fixture as classic resources, shared by the loader tests (check_cfm68k_load.c, check_cfm68k_run.c): CODE 0
   to 2 from the committed prebuilt bytes, cfrg 0 and the two rseg from what gen_container.py wrote into the build directory. */
#ifndef CFM68K_FIXTURE_TEST_H
#define CFM68K_FIXTURE_TEST_H

#include "classic_cfm68k.h"
#include "classic_test.h"

static uint8_t *slurp(const char *dir, const char *name, size_t *len)
{
	char path[512];
	FILE *f;
	uint8_t *b;
	long n;

	snprintf(path, sizeof path, "%s/%s", dir, name);
	f = fopen(path, "rb");
	if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) {
		fprintf(stderr, "check_cfm68k_load: cannot read %s\n", path);
		exit(2);
	}
	b = malloc((size_t)n + 1);
	if (!b || fread(b, 1, (size_t)n, f) != (size_t)n)
		exit(2);
	fclose(f);
	*len = (size_t)n;
	return b;
}

struct app_fixture {
	struct fake_host host;
	struct fake_res res;
	struct classic_res seam;
	uint8_t code0[24], size[10], rseg0[0x38];
	uint8_t *cfrg, *rseg1, *seg1, *seg2;
	size_t cfrg_len, rseg0_len, rseg1_len, seg1_len, seg2_len, code0_len;
};

static void app_fixture(struct app_fixture *x, const char *gen, const char *prebuilt, uint32_t below_code0, uint32_t below_rseg0,
	uint32_t above_extra, const char *rseg1_file)
{
	size_t n;
	uint8_t *b;

	memset(x, 0, sizeof *x);
	b = slurp(prebuilt, "code0.bin", &n);
	memcpy(x->code0, b, sizeof x->code0);
	classic_put32(x->code0 + 4, below_code0);
	classic_put32(x->code0, classic_get32(x->code0) + above_extra);
	x->seg1 = slurp(prebuilt, "seg1.bin", &x->seg1_len);
	x->seg2 = slurp(prebuilt, "seg2.bin", &x->seg2_len);
	x->cfrg = slurp(gen, "cfrg.bin", &x->cfrg_len);
	b = slurp(gen, "rseg0.bin", &n);
	memcpy(x->rseg0, b, sizeof x->rseg0);
	classic_put32(x->rseg0 + 0x34, below_rseg0);
	x->rseg1 = slurp(gen, rseg1_file, &x->rseg1_len);
	build_size(x->size, SIZE_32BIT, 128 * KB, 128 * KB);
	res_add(&x->res, CLASSIC_RES_CODE, 0, x->code0, sizeof x->code0);
	res_add(&x->res, CLASSIC_RES_CODE, 1, x->seg1, (uint32_t)x->seg1_len);
	res_add(&x->res, CLASSIC_RES_CODE, 2, x->seg2, (uint32_t)x->seg2_len);
	res_add(&x->res, CLASSIC_RES_CFRG, 0, x->cfrg, (uint32_t)x->cfrg_len);
	res_add(&x->res, CLASSIC_RES_RSEG, 0, x->rseg0, sizeof x->rseg0);
	res_add(&x->res, CLASSIC_RES_RSEG, 1, x->rseg1, (uint32_t)x->rseg1_len);
	res_add(&x->res, CLASSIC_RES_SIZE, -1, x->size, 10);
	x->seam = fake_res_seam(&x->res);
}

#endif
