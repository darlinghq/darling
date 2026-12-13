/* SPDX-License-Identifier: GPL-3.0-only */
/* classic_cfm68k_find: cfrg 0 names an 'rseg' resource, whose 0x38-byte descriptor names the PEF container (Mac OS Runtime
   Architectures Figures 9-5 and 9-10; src/libpef/CFM68K.md CG7 to CG9). The resources are built here byte by byte. */
#include "classic_cfm68k.h"
#include "classic_test.h"

#define M68K "m68k"

struct app {
	struct fake_res res;
	struct classic_res seam;
	uint8_t cfrg[256], rseg0[0x40], rseg1[32];
};

static void app_init(struct app *a)
{
	const char *m68k[] = { M68K };
	uint8_t *m = a->cfrg + 32;

	memset(a, 0, sizeof *a);
	build_cfrg(a->cfrg, m68k, 1);
	m[22] = 1;                                  /* kApplicationCFrag */
	m[23] = 2;                                  /* kResourceCFragLocator */
	memcpy(m + 24, "rseg", 4);
	classic_put32(m + 28, 0);                   /* the descriptor is rseg 0 */
	memcpy(a->rseg0 + 4, "rseg", 4);
	memcpy(a->rseg0 + 8, M68K, 4);
	classic_put32(a->rseg0 + 0x0C, 1);
	classic_put16(a->rseg0 + 0x30, 5);          /* the container is rseg 5 */
	classic_put16(a->rseg0 + 0x32, 2);          /* last CODE */
	classic_put32(a->rseg0 + 0x34, 88);         /* below A5 */
	memcpy(a->rseg1, "Joy!peff", 8);
	res_add(&a->res, CLASSIC_RES_CFRG, 0, a->cfrg, 32 + 44);
	res_add(&a->res, CLASSIC_RES_RSEG, 0, a->rseg0, 0x38);
	res_add(&a->res, CLASSIC_RES_RSEG, 5, a->rseg1, sizeof a->rseg1);
	a->seam = fake_res_seam(&a->res);
}

static int refused(struct app *a, const char *needle)
{
	struct classic_cfm68k_rseg r;
	struct classic_error err;

	return classic_cfm68k_find(&a->seam, &r, &err) == CLASSIC_ERR_RESOURCE && strstr(err.message, needle);
}

int main(void)
{
	static struct app a;
	struct classic_cfm68k_rseg r;
	struct classic_error err;
	const char *fat[] = { M68K, "pwpc" };

	app_init(&a);
	CHECK("the descriptor and the container are found", classic_cfm68k_find(&a.seam, &r, &err) == CLASSIC_OK);
	CHECK("the container is the secondary resource", r.container == a.rseg1 && r.length == sizeof a.rseg1);
	CHECK("below A5 and the last CODE come from rseg 0", r.below_a5 == 88 && r.last_code == 2);

	app_init(&a);
	res_set(&a.res, CLASSIC_RES_RSEG, 0, a.rseg0, 0x37);
	CHECK("a descriptor of 0x37 bytes is refused", refused(&a, "rseg 0"));
	app_init(&a);
	memcpy(a.rseg0 + 4, "peff", 4);
	CHECK("a descriptor whose container ID is peff is refused", refused(&a, "descriptor"));
	app_init(&a);
	memcpy(a.rseg0 + 8, "pwpc", 4);
	CHECK("a descriptor of another architecture is refused", refused(&a, "descriptor"));
	app_init(&a);
	classic_put32(a.rseg0 + 0x0C, 2);
	CHECK("a descriptor of another version is refused", refused(&a, "version"));
	app_init(&a);
	classic_put16(a.rseg0 + 0x30, 0);
	CHECK("a secondary ID of 0 is refused", refused(&a, "secondary"));
	app_init(&a);
	classic_put16(a.rseg0 + 0x32, 5);
	CHECK("the secondary ID is read at 0x30, not at 0x32", classic_cfm68k_find(&a.seam, &r, &err) == CLASSIC_OK && r.length == sizeof a.rseg1);
	app_init(&a);
	classic_put32(a.rseg0 + 0x34, 0);
	CHECK("a below-A5 size of 0 is refused", refused(&a, "below-A5"));
	app_init(&a);
	a.res.n = 2;
	CHECK("a missing secondary resource is refused naming its ID", refused(&a, "rseg 5"));

	app_init(&a);
	a.cfrg[32 + 23] = 1;
	CHECK("a member with a data-fork locator is refused", refused(&a, "locator kind 1"));
	app_init(&a);
	a.cfrg[32 + 22] = 0;
	CHECK("a member that is not an application is refused", refused(&a, "no m68k application member"));
	app_init(&a);
	memcpy(a.cfrg + 32 + 24, "CODE", 4);
	CHECK("a member naming another resource type is refused", refused(&a, "type 0x434F4445"));
	app_init(&a);
	classic_put32(a.cfrg + 32 + 28, 0x10000);
	CHECK("a resource ID outside 16 bits is refused", refused(&a, "ID 0x00010000"));
	app_init(&a);
	classic_put32(a.cfrg + 32 + 28, 7);
	CHECK("a descriptor ID the map lacks is refused", refused(&a, "rseg 7"));
	app_init(&a);
	classic_put16(a.cfrg + 32 + 42, 100);
	CHECK("a member overrunning cfrg is refused", refused(&a, "member 0"));
	app_init(&a);
	a.res.n = 0;
	CHECK("no cfrg is refused", refused(&a, "no cfrg 0"));
	app_init(&a);
	build_cfrg(a.cfrg, (const char *[]){ "pwpc" }, 1);
	CHECK("a cfrg with only a PowerPC member is refused", refused(&a, "no m68k application member"));

	{
		const char *two[] = { M68K, M68K };
		uint8_t *lib = a.cfrg + 32, *app = a.cfrg + 32 + 44;

		app_init(&a);
		res_set(&a.res, CLASSIC_RES_CFRG, 0, a.cfrg, build_cfrg(a.cfrg, two, 2));
		app[22] = 1; app[23] = 2; memcpy(app + 24, "rseg", 4); classic_put32(app + 28, 0);
		lib[22] = 0; lib[23] = 2; memcpy(lib + 24, "rseg", 4); classic_put32(lib + 28, 9);    /* an import library member first */
		CHECK("an m68k library member before the application member is skipped", classic_cfm68k_find(&a.seam, &r, &err) == CLASSIC_OK && r.container == a.rseg1);
		app[22] = 0;
		CHECK("a cfrg whose only m68k member is a library is refused", refused(&a, "no m68k application member"));
	}

	app_init(&a);
	res_set(&a.res, CLASSIC_RES_CFRG, 0, a.cfrg, build_cfrg(a.cfrg, fat, 2));
	{
		enum classic_kind kind;

		CHECK("a fat cfrg stays PPC for the kind check", classic_kind(&a.seam, &kind, &err) == CLASSIC_OK && kind == CLASSIC_KIND_PPC);
	}

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
