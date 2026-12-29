/* SPDX-License-Identifier: GPL-3.0-only */
/* The kind check: which runtime an application is for, and where each kind goes. */
#include "classic_internal.h"
#include "classic_test.h"

struct seen {
	unsigned n, stop_at;
	struct classic_cfrg_member m[4];
};

static int collect(void *ctx, const struct classic_cfrg_member *m)
{
	struct seen *s = ctx;

	s->m[s->n++] = *m;
	return s->n == s->stop_at;
}

int main(void)
{
	static struct fx x;
	struct classic_image img;
	struct classic_error err;
	enum classic_kind kind;
	const char *ppc[] = { "pwpc" }, *m68k[] = { "m68k" }, *fat[] = { "m68k", "pwpc" };

	fx_init(&x);
	CHECK("CODE is the default kind", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_CODE);
	res_add(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, ppc, 1));
	CHECK("a PowerPC cfrg is PPC", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_PPC);
	CHECK("the 68k builder refuses it and says where it goes", build(&x, &img, &err) == CLASSIC_ERR_PPC && strstr(err.message, "LaunchCFMApp"));
	classic_image_free(&img);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, fat, 2));
	CHECK("a fat cfrg is PPC", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_PPC);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
	CHECK("a 68k-only cfrg is CFM-68K", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_CFM68K);
	CHECK("it builds an image from its CODE 0 (check_world has the details)", build(&x, &img, &err) == CLASSIC_OK);
	classic_image_free(&img);
	x.opt.model = CLASSIC_MODEL_68000;
	CHECK("a 68000 refuses CFM-68K for its model", build(&x, &img, &err) == CLASSIC_ERR_MODEL && strstr(err.message, "68020"));
	classic_image_free(&img);
	x.opt.model = CLASSIC_MODEL_68010;
	CHECK("so does a 68010", build(&x, &img, &err) == CLASSIC_ERR_MODEL);
	classic_image_free(&img);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, 20);
	CHECK("a truncated cfrg is refused", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
	classic_put16(x.cfrg + 0x1E, 3);
	CHECK("a member count past the end is refused", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
	classic_put16(x.cfrg + 0x0A, 2);
	CHECK("a cfrg of another version is refused", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, "version"));
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
	classic_put16(x.cfrg + 32 + 42, 100);
	CHECK("a member that says it is larger than the resource is refused", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, m68k, 1));
	classic_put16(x.cfrg + 32 + 42, 40);
	CHECK("a member smaller than its fixed part is refused", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
	res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, (const char *[]){ "xxxx" }, 1));
	CHECK("a cfrg of unknown architectures falls back to CODE", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_CODE);

	{
		struct seen s = { 0, 0, { { 0 } } };
		int present = -1;
		uint8_t *m1 = x.cfrg + 32 + 44;

		res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, build_cfrg(x.cfrg, fat, 2));
		x.cfrg[32 + 22] = 1; x.cfrg[32 + 23] = 2; memcpy(x.cfrg + 32 + 24, "rseg", 4); classic_put32(x.cfrg + 32 + 28, 7);
		m1[22] = 0; m1[23] = 1; memcpy(m1 + 24, "abcd", 4); classic_put32(m1 + 28, 0x01020304);
		CHECK("the walk reads every member", classic_cfrg_walk(&x.seam, collect, &s, &present, &err) == CLASSIC_OK && present == 1 && s.n == 2);
		CHECK("a member's architecture, usage, locator kind, resource type and ID are read",
			s.m[0].arch == CLASSIC_FOURCC('m', '6', '8', 'k') && s.m[0].usage == 1 && s.m[0].where == 2 &&
			s.m[0].type == CLASSIC_FOURCC('r', 's', 'e', 'g') && s.m[0].id == 7);
		CHECK("the second member's fields are its own",
			s.m[1].arch == CLASSIC_FOURCC('p', 'w', 'p', 'c') && s.m[1].usage == 0 && s.m[1].where == 1 &&
			s.m[1].type == CLASSIC_FOURCC('a', 'b', 'c', 'd') && s.m[1].id == 0x01020304);
		memset(&s, 0, sizeof s);
		s.stop_at = 1;
		CHECK("a visitor that returns nonzero stops the walk", classic_cfrg_walk(&x.seam, collect, &s, &present, &err) == CLASSIC_OK && s.n == 1);
		res_set(&x.res, CLASSIC_RES_CFRG, 0, x.cfrg, 20);
		CHECK("the walk refuses a truncated cfrg", classic_cfrg_walk(&x.seam, collect, &s, &present, &err) == CLASSIC_ERR_RESOURCE);
		fx_init(&x);
		memset(&s, 0, sizeof s);
		CHECK("no cfrg is reported as absent, with no visit", classic_cfrg_walk(&x.seam, collect, &s, &present, &err) == CLASSIC_OK && present == 0 && s.n == 0);
	}

	/* Carbon Code Fragment Manager Reference, pp. 12-13, 18. Two named
	   entries with different sizes; the name bytes are not a size word. */
	{
		uint8_t table[32 + 48 + 52] = { 0 };
		uint8_t *m = table + 32, *next = m + 48;
		struct seen s = { 0, 0, { { 0 } } };
		int present;

		classic_put16(table + 10, 1);
		classic_put16(table + 30, 2);
		memcpy(m, "m68k", 4);
		classic_put16(m + 40, 48);
		m[42] = 4;
		memcpy(m + 43, "Base", 4);
		memcpy(next, "pwpc", 4);
		classic_put16(next + 40, 52);
		next[42] = 8;
		memcpy(next + 43, "Document", 8);
		res_set(&x.res, CLASSIC_RES_CFRG, 0, table, sizeof table);
		CHECK("Carbon records advance by the size at byte 40", classic_cfrg_walk(&x.seam, collect, &s, &present, &err)
			== CLASSIC_OK && s.n == 2 && s.m[1].arch == CLASSIC_FOURCC('p', 'w', 'p', 'c'));
		CHECK("Carbon fat table selects PPC", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_PPC);
		s.n = 0;
		s.stop_at = 1;
		next[42] = 10;
		CHECK("a name may not cross the member boundary, even past an early stop",
			classic_cfrg_walk(&x.seam, collect, &s, &present, &err) == CLASSIC_ERR_RESOURCE && !s.n);
		next[42] = 0;
		classic_put16(next + 40, 0);
		classic_put16(next + 42, 52);
		CHECK("layouts cannot be mixed within a table", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
		classic_put16(next + 42, 0);
		classic_put16(next + 40, 52);
		classic_put16(next + 38, 1);
		classic_put16(next + 44, 0x1234);
		classic_put16(next + 46, 8);
		CHECK("an aligned extension fits after the name", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK);
		classic_put16(next + 46, 12);
		CHECK("an extension cannot exceed its member", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
		classic_put16(next + 46, 8);
		classic_put16(next + 38, 3);
		CHECK("extension headers must fit", classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
		classic_put16(next + 38, 0);
		CHECK("empty Carbon name", classic_kind(&x.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_PPC);
		classic_put16(next + 40, 48);
		CHECK("a short Carbon table cannot leave another record's bytes behind",
			classic_kind(&x.seam, &kind, &err) == CLASSIC_ERR_RESOURCE);
	}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
