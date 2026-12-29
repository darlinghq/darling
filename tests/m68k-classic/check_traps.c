/* SPDX-License-Identifier: GPL-3.0-only */
/* The stub page, the vectors and the two trap tables, read back through guest addresses as the 68k sees them. */
#include "classic_be.h"
#include "classic_dispatch_code.h"
#include "classic_internal.h"
#include "classic_mm.h"
#include "classic_test.h"
#include "classic_toolbox.h"

static uint32_t os_entry(const struct classic_image *img, unsigned index)
{
	return classic_get32(classic_image_at(img, CLASSIC_OS_TABLE + 4 * index, 4));
}

static uint32_t tb_entry(const struct classic_image *img, unsigned index)
{
	return classic_get32(classic_image_at(img, CLASSIC_TOOLBOX_TABLE + 4 * index, 4));
}

/* The stub a table entry points at, NULL if the address is not a stub of the page. */
static const struct classic_stub *stub_of(const struct classic_image *img, uint32_t address)
{
	if (address < img->native_base || (address - img->native_base) % 2 || (address - img->native_base) / 2 >= img->nstubs)
		return NULL;
	return &img->stubs[(address - img->native_base) / 2];
}

static int is_stub(const struct classic_stub *s, int kind, const char *name, unsigned status)
{
	return s && s->kind == kind && s->name && !strcmp(s->name, name) && s->status == status;
}

int main(void)
{
	static struct fx x;
	struct classic_image img;
	struct classic_error err;
	unsigned i, bad = 0, unimplemented_entries = 0;
	uint32_t unimpl;

	fx_init(&x);
	CHECK("build", build(&x, &img, &err) == CLASSIC_OK);
	unimpl = tb_entry(&img, 0xA89F & 0x3FF);

	CHECK("vector 0x28 is the dispatcher's entry for a 68030", classic_get32(classic_image_at(&img, 0x28, 4)) == img.dispatcher
		&& img.dispatcher == img.support.address);
	CHECK("the dispatcher region holds the dispatcher's words and is ILLEGAL after them", classic_image_at(&img, img.dispatcher, 2)
		&& classic_get16(classic_image_at(&img, img.dispatcher, 2)) == classic_dispatch_words[0]
		&& classic_get16(classic_image_at(&img, img.support.address + sizeof classic_dispatch_words - 2, 2))
			== classic_dispatch_words[sizeof classic_dispatch_words / 2 - 1]
		&& classic_get16(classic_image_at(&img, img.support.address + sizeof classic_dispatch_words, 2)) == 0x4AFC);
	CHECK("the dispatcher region ends before the stubs", img.support.address + CLASSIC_DISPATCH_SIZE <= img.native_base);
	CHECK("its S = 0 report is vector 10's stub", img.support.address + CLASSIC_DISPATCH_OFFSET + CLASSIC_DISPATCH_REPORT_AT == classic_stub_address(&img, 1 + CLASSIC_LINE_A_VECTOR)
		&& img.stubs[1 + CLASSIC_LINE_A_VECTOR].kind == CLASSIC_STUB_VECTOR && img.stubs[1 + CLASSIC_LINE_A_VECTOR].index == CLASSIC_LINE_A_VECTOR);
	CHECK("stub 0 returns", img.stubs[0].kind == CLASSIC_STUB_RETURN);
	CHECK("the long at address 0 is the address of the spare block, even and of 64 KiB of zeros; vector 1 reads as zero",
		classic_get32(classic_image_at(&img, 0, 4)) == img.spare.address && img.spare.address % 2 == 0 && img.spare.length >= CLASSIC_SPARE_SIZE
		&& classic_image_at(&img, img.spare.address, CLASSIC_SPARE_SIZE) == img.spare.host && img.spare.host[0] == 0
		&& !memcmp(img.spare.host, img.spare.host + 1, CLASSIC_SPARE_SIZE - 1) && classic_get32(classic_image_at(&img, 4, 4)) == 0);
	CHECK("the import stubs follow the trap stubs, in the order of enum classic_mm_import, the Navigation calls' last", img.import_first + CLASSIC_IMPORT_STUBS == img.nstubs
		&& img.stubs[img.import_first].kind == CLASSIC_STUB_IMPORT && img.stubs[img.import_first].index == 0
		&& img.stubs[img.import_first + 2].kind == CLASSIC_STUB_IMPORT && img.stubs[img.import_first + 2].index == 2
		&& img.stubs[img.import_first + CLASSIC_MM_NEW_GESTALT].kind == CLASSIC_STUB_IMPORT
		&& img.stubs[img.import_first + CLASSIC_MM_NEW_GESTALT].index == CLASSIC_MM_NEW_GESTALT
		&& CLASSIC_IMPORT_STUBS == 45 && img.stubs[img.import_first - 1].kind != CLASSIC_STUB_IMPORT);
	CHECK("the 30 stubs of AppearanceLib follow the four of InterfaceLib and the 11 of NavigationLib the 30, each of kind import with its own index", img.stubs[img.import_first + 44].kind == CLASSIC_STUB_IMPORT
		&& img.stubs[img.import_first + 44].index == 44 && img.stubs[img.import_first + CLASSIC_MM_APPEARANCE_FIRST].index == CLASSIC_MM_APPEARANCE_FIRST
		&& img.stubs[img.import_first + CLASSIC_MM_NAVIGATION_FIRST].index == CLASSIC_MM_NAVIGATION_FIRST && img.import_first + 45 == img.nstubs);
	for (i = 2; i < CLASSIC_VECTORS; i++) {
		const struct classic_stub *s = stub_of(&img, classic_get32(classic_image_at(&img, 4 * i, 4)));

		if (i != CLASSIC_LINE_A_VECTOR && !(s && s->kind == CLASSIC_STUB_VECTOR && s->index == i))
			bad++;
	}
	CHECK("every other vector (2 and up) reports itself", bad == 0);

	CHECK("_Unimplemented's stub is named and native", is_stub(stub_of(&img, unimpl), CLASSIC_STUB_TOOLBOX, "Unimplemented", CLASSIC_STATUS_CLASSIC));
	CHECK("NewHandle is an OS trap served by Darling", is_stub(stub_of(&img, os_entry(&img, 0x22)), CLASSIC_STUB_OS, "NewHandle", CLASSIC_STATUS_DARLING));
	CHECK("NewHandleClear shares NewHandle's slot", os_entry(&img, 0xA322 & 0xFF) == os_entry(&img, 0x22));
	CHECK("DrawString is a Toolbox trap served by Darling", is_stub(stub_of(&img, tb_entry(&img, 0xA884 & 0x3FF)), CLASSIC_STUB_TOOLBOX, "DrawString", CLASSIC_STATUS_DARLING));
	CHECK("LoadSeg is a Toolbox trap served by the classic layer", is_stub(stub_of(&img, tb_entry(&img, 0xA9F0 & 0x3FF)), CLASSIC_STUB_TOOLBOX, "LoadSeg", CLASSIC_STATUS_CLASSIC));
	CHECK("Pack4 (_FP68K) is a Toolbox trap served by the classic layer", is_stub(stub_of(&img, tb_entry(&img, 0xA9EB & 0x3FF)), CLASSIC_STUB_TOOLBOX, "Pack4", CLASSIC_STATUS_CLASSIC));
	CHECK("a Toolbox trap with no mapping line has a stub that names it", is_stub(stub_of(&img, tb_entry(&img, 0xAB03 & 0x3FF)), CLASSIC_STUB_TOOLBOX, "WackyQD32Trap", CLASSIC_STATUS_UNMAPPED));
	CHECK("it is not _Unimplemented", tb_entry(&img, 0xAB03 & 0x3FF) != unimpl);
	CHECK("CloseDialog is served by Darling (GUESS CD1)", is_stub(stub_of(&img, tb_entry(&img, 0xA982 & 0x3FF)), CLASSIC_STUB_TOOLBOX, "CloseDialog", CLASSIC_STATUS_DARLING));
	CHECK("a trap with no mapping line is a reporting stub too", is_stub(stub_of(&img, os_entry(&img, 0x19)), CLASSIC_STUB_OS, "InitZone68K", CLASSIC_STATUS_UNMAPPED));
	CHECK("a slot with no name shares _Unimplemented's entry", tb_entry(&img, 0xA819 & 0x3FF) == unimpl);
	CHECK("_CodeFragmentDispatch is a Toolbox trap served by the classic layer", is_stub(stub_of(&img, tb_entry(&img, 0xAA5A & 0x3FF)), CLASSIC_STUB_TOOLBOX, "CodeFragmentDispatch", CLASSIC_STATUS_CLASSIC));
	CHECK("so does an OS slot with no name", os_entry(&img, 0xFF) == unimpl);
	CHECK("an OS and a Toolbox slot of the same number differ", os_entry(&img, 0x22) != tb_entry(&img, 0x22));

	bad = 0;
	for (i = 0; i < CLASSIC_OS_SLOTS + CLASSIC_TOOLBOX_SLOTS; i++) {
		uint32_t e = i < CLASSIC_OS_SLOTS ? os_entry(&img, i) : tb_entry(&img, i - CLASSIC_OS_SLOTS);
		const uint8_t *code = classic_image_at(&img, e, 2);

		if (!stub_of(&img, e) || !code || classic_get16(code) != 0x4AFC)
			bad++;
		unimplemented_entries += e == unimpl;
	}
	CHECK("every table entry is an ILLEGAL stub of the page", bad == 0);
	CHECK("many slots share _Unimplemented", unimplemented_entries > 100);

	CHECK("one readable word follows the last stub", classic_image_at(&img, img.native_base + 2 * img.nstubs, 2) != NULL);
	{
		struct classic_region r;
		uint32_t exact = (CLASSIC_PAGE_SIZE - CLASSIC_NATIVE_OFFSET) / 2;  /* the last stub ends the first page */
		struct fake_host fh = { 0 };
		struct classic_host ph = fake_host_seam(&fh);

		CHECK("a stub page whose last stub ends a page needs the next page for the word after it",
			classic_map(&ph, 1ull << 32, classic_support_length(exact), &r, &err) == CLASSIC_OK && r.length == 2 * CLASSIC_PAGE_SIZE);
	}
	CHECK("ROMBase points at the identity block", classic_get32(classic_image_at(&img, 0x2AE, 4)) == img.identity
		&& !memcmp(classic_image_at(&img, img.identity + 0x10, 7), "Darling", 7));
	/* IM volume V, Compatibility Guidelines: the ROM version is the word at ROMBase + 8 (0x067C for the Macintosh IIci this model stands for) */
	CHECK("the word at ROMBase + 8 is the ROM version of the machine of the 68030 model",
		classic_get16(classic_image_at(&img, img.identity + 8, 2)) == 0x067C);
	classic_image_free(&img);

	fx_init(&x);
	x.opt.model = CLASSIC_MODEL_68000;
	x.host.start = 0x00800000u;  /* a 68000 reaches 24 bits */
	CHECK("build for a 68000", build(&x, &img, &err) == CLASSIC_OK);
	CHECK("the word at ROMBase + 8 on a 68000 is the version of the 128K ROM of the Macintosh Plus (0x0075)",
		classic_get16(classic_image_at(&img, img.identity + 8, 2)) == 0x0075);
	CHECK("a 68000 enters after the frame normalisation, which only the 8-byte frames of later models need",
		classic_get32(classic_image_at(&img, 0x28, 4)) == img.support.address + CLASSIC_DISPATCH_68000_ENTRY
		&& CLASSIC_DISPATCH_68000_ENTRY > 0);
	classic_image_free(&img);

	fx_init(&x);
	x.host.fail_map = 2;
	CHECK("a host that cannot map the stub page is reported", build(&x, &img, &err) == CLASSIC_ERR_HOST);
	classic_image_free(&img);

	{
		/* the list of a PowerPC process: the Cursor Device Manager's trap _CursorDeviceDispatch ($AADB) exists, so a program that
		   compares its address with _Unimplemented's finds the manager. A 68k program does not: no dispatcher serves it. */
		size_t count, n;
		const struct classic_tb_trap *list = classic_trap_list(&count);
		int present = 0;

		for (n = 0; n < count; n++)
			if (list[n].toolbox && list[n].index == 0x2DB && list[n].present)
				present = 1;
		CHECK("a PowerPC process has _CursorDeviceDispatch", present);
	}

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
