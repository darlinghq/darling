/* SPDX-License-Identifier: GPL-3.0-only */
/* The kind check: which runtime an application is for, and where each kind goes. */
#include "classic_internal.h"
#include "classic_test.h"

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
	CHECK("it is routed to the CFM-68K path, which is not there yet", build(&x, &img, &err) == CLASSIC_ERR_UNSUPPORTED && strstr(err.message, "CFM-68K"));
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

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
