/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Standard File Package of the classic layer (classic_stdfile.c) over a mock of Navigation Services and of the file calls it makes: the
   records the package fills in (Inside Macintosh volume I and Files, "Standard File Package": SFReply, StandardFileReply), the file filter
   and the type list (numTypes), the dialog hook's first and last call, and a cancel. The layout of the records is the book's; the mock
   dialog "chooses" the file the test names. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "classic_be.h"
#include "classic_stdfile.h"
#include "classic_test.h"
#include "classic_toolbox.h"

#define TYPE_FSS 0x66737320u
#define NFILES 3

/* The mock dialog: three files in the directory 100 of volume -100 */
static const struct { const char *name; uint32_t type; uint32_t size; } files[NFILES] = {
	{ "alpha", 0x54455854u, 5 }, { "hide", 0x54455854u, 9 }, { "beta", 0x50494354u, 7 } };
static int choose = -1;                 /* the file the user picks, -1 for Cancel */
static int offered[NFILES], nfilter;    /* what the object filter said of each file, and how often it ran */
static uint32_t seen_type_count;
static uint32_t seen_types[4];
static int seen_list, seen_put, seen_location;
static uint8_t message[64], saved_name[64];
static uint8_t chosen_spec[70];

static void make_spec(uint8_t spec[70], const char *name)
{
	memset(spec, 0, 70);
	classic_put16(spec, (uint16_t)-100);
	classic_put32(spec + 2, 100);
	spec[6] = (uint8_t)strlen(name);
	memcpy(spec + 7, name, strlen(name));
}

static int16_t mock_defaults(void *options)
{
	memset(options, 0, 1570);
	return 0;
}

static int16_t run_mock(const void *location, uint8_t *reply, const uint8_t *options, void *filter, void **types, void *ud, int put)
{
	int i;

	seen_put = put;
	seen_location = location != NULL;
	memcpy(message, options + 1290, 64);
	memcpy(saved_name, options + 1034, 64);
	seen_list = types != NULL && *types != NULL;
	seen_type_count = 0;
	if (seen_list) {
		const uint8_t *list = (const uint8_t *)*types;

		seen_type_count = classic_get16(list + 6);
		for (i = 0; i < (int)seen_type_count && i < 4; i++)
			seen_types[i] = classic_get32(list + 8 + 4 * i);
	}
	for (i = 0; i < NFILES; i++) {
		uint8_t spec[70], info[48];

		offered[i] = -1;
		if (filter == NULL)
			continue;
		memset(info, 0, sizeof info);
		make_spec(spec, files[i].name);
		classic_put32(info + 4, 3000000000u);
		classic_put32(info + 8, 3000000001u);
		classic_put32(info + 16, files[i].size);
		classic_put32(info + 24, files[i].type);
		classic_put32(info + 28, 0x74747874u);
		classic_put16(info + 32, 0x0100);
		offered[i] = ((uint8_t (*)(void *, void *, void *, int16_t))filter)(spec, info, ud, 0);
		nfilter++;
	}
	if (choose < 0)
		return -128;
	make_spec(chosen_spec, put ? "second" : files[choose].name);
	reply[2] = 1;
	reply[3] = put && choose == 1;
	return 0;
}

static int16_t mock_get(const void *location, void *reply, const void *options, void *event, void *preview, void *filter, void *types, void *ud)
{
	(void)event;
	(void)preview;
	return run_mock(location, reply, options, filter, types, ud, 0);
}

static int16_t mock_put(const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator, void *ud)
{
	(void)event;
	(void)type;
	(void)creator;
	return run_mock(location, reply, options, NULL, NULL, ud, 1);
}

static int16_t mock_dispose(void *reply) { (void)reply; return 0; }
static int16_t mock_nth(const void *list, int32_t index, uint32_t desired, uint32_t *keyword, uint32_t *type, void *ptr, int32_t max, int32_t *actual)
{
	(void)list; (void)index; (void)keyword; (void)max;
	*type = desired;
	memcpy(ptr, chosen_spec, 70);
	*actual = 70;
	return 0;
}
static int16_t mock_data(const void *desc, void *ptr, int32_t max) { memcpy(ptr, desc, (size_t)max < 70 ? (size_t)max : 70); return 0; }
static int16_t mock_create(uint32_t type, const void *data, int32_t size, void *desc) { (void)type; (void)data; (void)size; memset(desc, 0, 8); return 0; }
static int16_t mock_free(void *desc) { (void)desc; return 0; }
static int16_t mock_finfo(const void *spec, void *info)
{
	(void)spec;
	memset(info, 0, 16);
	classic_put32(info, 0x54455854u);
	classic_put32((uint8_t *)info + 4, 0x74747874u);
	classic_put16((uint8_t *)info + 8, 0x0100);
	return 0;
}
static int16_t mock_getvol(void *name, int16_t *vol, int32_t *dir) { (void)name; *vol = -100; *dir = 100; return 0; }
static int16_t mock_makespec(int16_t vol, int32_t dir, const void *name, void *spec) { (void)vol; (void)dir; (void)name; (void)spec; return 0; }

void (*classic_glue_import(const char *name))(void)
{
	static const struct { const char *n; void (*f)(void); } t[] = {
		{ "NavGetFile", (void (*)(void))mock_get }, { "NavPutFile", (void (*)(void))mock_put }, { "NavDisposeReply", (void (*)(void))mock_dispose },
		{ "NavGetDefaultDialogOptions", (void (*)(void))mock_defaults }, { "AEGetNthPtr", (void (*)(void))mock_nth },
		{ "AEGetDescData", (void (*)(void))mock_data }, { "AECreateDesc", (void (*)(void))mock_create }, { "AEDisposeDesc", (void (*)(void))mock_free },
		{ "FSpGetFInfo", (void (*)(void))mock_finfo }, { "HGetVol", (void (*)(void))mock_getvol }, { "FSMakeFSSpec", (void (*)(void))mock_makespec } };
	size_t i;

	for (i = 0; i < sizeof t / sizeof t[0]; i++)
		if (!strcmp(t[i].n, name))
			return t[i].f;
	return NULL;
}

void *classic_glue_import_data(const char *name) { return (void *)(uintptr_t)classic_glue_import(name); }

static int hooks[4], nhooks;
static int16_t hook(int16_t item, void *dialog) { (void)dialog; if (nhooks < 4) hooks[nhooks++] = item; return item; }
static int16_t hook_yd(int16_t item, void *dialog, void *yd) { (void)dialog; if (nhooks < 4) hooks[nhooks++] = item + (*(int *)yd); return item; }

static int filter_calls;
static uint8_t hide_hide(void *pb)
{
	filter_calls++;
	return classic_get32((uint8_t *)pb + 54) == 9;   /* ioFlLgLen: hides the file of 9 bytes ("hide") */
}
static uint8_t hide_all_yd(void *pb, void *yd) { (void)pb; return (uint8_t)(*(int *)yd != 0); }

int main(void)
{
	uint8_t std[88], sf[74], types[16], put_prompt[9] = { 8, 'S', 'a', 'v', 'e', ' ', 'a', 's', ':' }, put_name[6] = { 5, 'd', 'r', 'a', 'f', 't' };
	struct classic_tb *tb = classic_tb_process();
	int16_t wd1, wd2;

	memset(types, 0, sizeof types);
	classic_put32(types, 0x54455854u);

	/* StandardGetFile: the file the user chose fills the StandardFileReply of the book */
	memset(std, 0xEE, sizeof std);
	choose = 0;
	classic_sf_StandardGetFile((void *)hide_hide, 1, types, std);
	CHECK("sfGood is TRUE and sfReplacing FALSE for a file that is chosen to be opened", std[0] == 1 && std[1] == 0);
	CHECK("sfType is the Finder type of the file", classic_get32(std + 2) == 0x54455854u);
	CHECK("sfFile is the file specification of the choice: volume, parent directory, name (offset 6, 70 bytes)",
		classic_get16(std + 6) == (uint16_t)-100 && classic_get32(std + 8) == 100 && std[12] == 5 && !memcmp(std + 13, "alpha", 5));
	CHECK("sfScript is the system script, sfFlags the Finder flags, sfIsFolder and sfIsVolume FALSE", classic_get16(std + 76) == 0
		&& classic_get16(std + 78) == 0x0100 && std[80] == 0 && std[81] == 0);
	CHECK("the type list went to Navigation Services as a list of the first numTypes types", seen_list && seen_type_count == 1 && seen_types[0] == 0x54455854u
		&& !seen_put);
	CHECK("the dialog starts in a directory (the default directory)", seen_location);
	CHECK("the file filter was called for each file, with the CInfoPBRec of the file: the file that it answers TRUE for is not offered",
		filter_calls == NFILES && offered[0] == 1 && offered[1] == 0 && offered[2] == 1);

	/* numTypes of -1: every type; of 0: none */
	choose = 1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardGetFile(NULL, -1, types, std);
	CHECK("numTypes -1 passes no type list and no filter", !seen_list && offered[0] == -1 && std[0] == 1 && std[13] == 'h');
	classic_sf_StandardGetFile(NULL, 0, types, std);
	CHECK("numTypes 0 offers no file: the object filter says FALSE for each file", offered[0] == 0 && offered[1] == 0 && offered[2] == 0);

	/* Cancel: good is FALSE and the rest of the record zero */
	choose = -1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardGetFile(NULL, -1, types, std);
	CHECK("a cancel is sfGood FALSE and zeroes all 88 bytes", !memcmp(std, (uint8_t[88]){ 0 }, 88));

	/* StandardPutFile: prompt and default name, and a replacing flag */
	choose = 1;
	memset(std, 0xEE, sizeof std);
	classic_sf_StandardPutFile(put_prompt, put_name, std);
	CHECK("the prompt is the message and the default name the name of the dialog", seen_put && message[0] == 8 && !memcmp(message + 1, "Save as:", 8)
		&& saved_name[0] == 5 && !memcmp(saved_name + 1, "draft", 5));
	CHECK("sfGood TRUE, sfReplacing as the dialog said, sfType 0, the name of the choice", std[0] == 1 && std[1] == 1 && classic_get32(std + 2) == 0
		&& std[12] == 6 && !memcmp(std + 13, "second", 6));

	/* SFGetFile and SFPutFile: the 74 bytes of the SFReply with a working directory reference number */
	choose = 0;
	memset(sf, 0xEE, sizeof sf);
	nhooks = 0;
	classic_sf_SFGetFile(0x00500060, put_prompt, NULL, -1, types, (void *)hook, sf);
	CHECK("SFReply: good TRUE, copy FALSE, fType the type of the file, version 0, fName the name", sf[0] == 1 && sf[1] == 0 && classic_get32(sf + 2) == 0x54455854u
		&& classic_get16(sf + 8) == 0 && sf[10] == 5 && !memcmp(sf + 11, "alpha", 5));
	wd1 = (int16_t)classic_get16(sf + 6);
	CHECK("vRefNum is a working directory reference number of the classic layer's table, for the directory of the file", wd1 >= CLASSIC_TB_WD_FIRST
		&& wd1 < 0 && wd1 == classic_tb_wd_ref(tb, -100, 100, 0));
	CHECK("the dialog hook is called with sfHookFirstCall (-1) before the dialog and sfHookLastCall (-2) after it", nhooks == 2 && hooks[0] == -1 && hooks[1] == -2);
	choose = 1;
	memset(sf, 0xEE, sizeof sf);
	classic_sf_SFPutFile(0, put_prompt, put_name, NULL, sf);
	wd2 = (int16_t)classic_get16(sf + 6);
	CHECK("SFPutFile: good TRUE, fType 0 and the name", sf[0] == 1 && classic_get32(sf + 2) == 0 && sf[10] == 6 && !memcmp(sf + 11, "second", 6) && wd2 == wd1);
	choose = -1;
	memset(sf, 0xEE, sizeof sf);
	classic_sf_SFPutFile(0, put_prompt, put_name, NULL, sf);
	CHECK("a cancel zeroes all 74 bytes of the SFReply", !memcmp(sf, (uint8_t[74]){ 0 }, 74));

	/* the Custom calls: the file filter and hook take the program's data pointer */
	{
		int yd = 0;

		choose = 0;
		nhooks = 0;
		memset(std, 0xEE, sizeof std);
		classic_sf_CustomGetFile((void *)hide_all_yd, 1, types, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("CustomGetFile fills the StandardFileReply and calls the hook first and last", std[0] == 1 && std[13] == 'a' && nhooks == 2 && hooks[0] == -1
			&& hooks[1] == -2);
		CHECK("the filter of CustomGetFile is given the data pointer: with 0 it hides nothing", offered[0] == 1 && offered[1] == 1 && offered[2] == 1);
		yd = 1;
		classic_sf_CustomGetFile((void *)hide_all_yd, 1, types, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("with 1 the data pointer's filter hides every file", offered[0] == 0 && offered[1] == 0 && offered[2] == 0);
		yd = 10;
		nhooks = 0;
		classic_sf_CustomPutFile(put_prompt, put_name, std, 0, 0, (void *)hook_yd, NULL, NULL, NULL, &yd);
		CHECK("CustomPutFile fills the reply and passes the data pointer to the hook", std[0] == 1 && nhooks == 2 && hooks[0] == -1 + 10 && hooks[1] == -2 + 10);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
