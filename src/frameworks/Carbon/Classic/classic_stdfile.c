/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Sources: Inside Macintosh volume I, "The Standard File Package" (SFReply, SFGetFile, SFPutFile, the file filter and dialog hook),
   volume IV and VI (SFPGetFile, SFPPutFile, StandardGetFile, StandardPutFile, CustomGetFile, CustomPutFile, StandardFileReply,
   the hook's first and last call); Inside Macintosh: Files, "Standard File Package"; Navigation Services Reference (NavGetFile,
   NavPutFile, the object filter and type list); Multiversal StdFilePkg.yaml and FileMgr.yaml (MIT) for the selectors, record layouts
   and CInfoPBRec. See classic_stdfile.h. */
#include "classic_stdfile.h"

#include <stdlib.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"
#include "classic_late.h"
#include "classic_mem.h"
#include "classic_toolbox.h"

#define TYPE_FSS 0x66737320u        /* 'fss ' */
#define TYPE_NONE 0x6E756C6Cu       /* 'null' */
#define TYPE_ANY 0x3F3F3F3Fu        /* '????' */
#define USER_CANCELED (-128)

/* The 68K records, in guest byte order (Multiversal StdFilePkg.yaml, FileMgr.yaml; 2-byte packing) */
enum {
	SFREPLY_SIZE = 74, SFR_GOOD = 0, SFR_COPY = 1, SFR_TYPE = 2, SFR_VREF = 6, SFR_VERSION = 8, SFR_NAME = 10, SFR_NAME_MAX = 63,
	STD_SIZE = 88, STD_GOOD = 0, STD_REPLACING = 1, STD_TYPE = 2, STD_FILE = 6, STD_SCRIPT = 76, STD_FLAGS = 78, STD_ISFOLDER = 80,
	STD_ISVOLUME = 81,
	FSSPEC_SIZE = 70, FSS_VREF = 0, FSS_PARID = 2, FSS_NAME = 6,
	CINFO_SIZE = 108, CI_NAMEPTR = 18, CI_VREF = 22, CI_ATTRIB = 30, CI_FNDRINFO = 32, CI_DIRID = 48, CI_LGLEN = 54, CI_PYLEN = 58,
	CI_CRDAT = 72, CI_MDDAT = 76, CI_PARID = 100,
	ROOT_DIR = 2, NUM_TYPES_MAX = 4,
	HOOK_FIRST_CALL = -1, HOOK_LAST_CALL = -2,
};

/* The structures of Navigation Services that are used, as Navigation.h lays them out (2-byte packing) */
enum {
	NAVOPT_SIZE = 1570, NAVOPT_VERSION = 0, NAVOPT_FLAGS = 2, NAVOPT_SAVEDNAME = 1034, NAVOPT_MESSAGE = 1290, NAVOPT_BUFFER = 1600,
	NAVREPLY_VALID = 2, NAVREPLY_REPLACING = 3, NAVREPLY_SELECTION = 6, NAVREPLY_SIZE = 256, NAVREPLY_BUFFER = 512,
	NAVINFO_ISFOLDER = 2, NAVINFO_CREATED = 4, NAVINFO_MODIFIED = 8, NAVINFO_DATASIZE = 16, NAVINFO_TYPE = 24,
	NAVINFO_CREATOR = 28, NAVINFO_FLAGS = 32,
	NAVTYPELIST_COUNT = 6, NAVTYPELIST_TYPES = 8,
};

typedef uint8_t (*sf_filter_fn)(void *pb);
typedef uint8_t (*sf_filter_yd_fn)(void *pb, void *your_data);
typedef int16_t (*sf_hook_fn)(int16_t item, void *dialog);
typedef int16_t (*sf_hook_yd_fn)(int16_t item, void *dialog, void *your_data);

#ifdef CLASSIC_LATE_BIND
CLASSIC_LATE(int16_t, NavGetFile, (const void *location, void *reply, const void *options, void *event, void *preview, void *filter,
	void *types, void *user_data), (location, reply, options, event, preview, filter, types, user_data))
CLASSIC_LATE(int16_t, NavPutFile, (const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator,
	void *user_data), (location, reply, options, event, type, creator, user_data))
CLASSIC_LATE(int16_t, NavDisposeReply, (void *reply), (reply))
CLASSIC_LATE(int16_t, NavGetDefaultDialogOptions, (void *options), (options))
CLASSIC_LATE(int16_t, AEGetNthPtr, (const void *list, int32_t index, uint32_t desired, uint32_t *keyword, uint32_t *type, void *ptr,
	int32_t maximum, int32_t *actual), (list, index, desired, keyword, type, ptr, maximum, actual))
CLASSIC_LATE(int16_t, AEGetDescData, (const void *desc, void *ptr, int32_t maximum), (desc, ptr, maximum))
CLASSIC_LATE(int16_t, AECreateDesc, (uint32_t type, const void *data, int32_t size, void *desc), (type, data, size, desc))
CLASSIC_LATE(int16_t, AEDisposeDesc, (void *desc), (desc))
CLASSIC_LATE(int16_t, FSpGetFInfo, (const void *spec, void *info), (spec, info))
CLASSIC_LATE(int16_t, HGetVol, (void *name, int16_t *volume, int32_t *dir), (name, volume, dir))
CLASSIC_LATE(int16_t, FSMakeFSSpec, (int16_t volume, int32_t dir, const void *name, void *spec), (volume, dir, name, spec))

struct request {
	int put;
	uint8_t *prompt, *name;        /* Pascal strings, or NULL */
	int16_t num_types;             /* -1: every type */
	const uint8_t *types;          /* the first num_types of the SFTypeList: OSTypes in guest byte order */
	sf_filter_fn filter;
	sf_filter_yd_fn filter_yd;
	sf_hook_fn hook;
	sf_hook_yd_fn hook_yd;
	void *your_data;
	uint8_t *pb, *pb_name;         /* the CInfoPBRec and the name it points at, in memory the 68K can reach */
	const struct classic_glue_env *env;
};

/* A block that a 68K routine can reach (a 24-bit program reaches only the memory below 16 MiB: the classic heap's), else plain memory */
static void *guest_block(uint32_t size)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (m == NULL)
		return calloc(1, size);
	classic_mem_seam(m, &seam);
	return seam.new_ptr(seam.ctx, (int32_t)size, 1);
}

static void guest_free(void *p)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_carbon seam;

	if (p == NULL)
		return;
	if (m == NULL) {
		free(p);
		return;
	}
	classic_mem_seam(m, &seam);
	seam.dispose_ptr(seam.ctx, p);
}

static uint32_t guest_address(const struct request *rq, const void *p)
{
	return rq->env != NULL ? cg_guest(rq->env, p) : (uint32_t)(uintptr_t)p;
}

/* The object filter of Navigation Services: called for each file or folder the dialog may offer. A folder is always offered
   (Standard File shows folders to open); a file is offered unless the program's file filter says TRUE, which hides it. */
static uint8_t object_filter(void *item, void *info_p, void *user_data, int16_t mode)
{
	struct request *rq = user_data;
	const uint8_t *info = info_p;
	uint8_t spec[FSSPEC_SIZE];
	uint8_t *pb = rq->pb;
	uint32_t length;
	uint8_t hide;

	(void)mode;
	if (info == NULL || info[NAVINFO_ISFOLDER])
		return 1;
	if (!rq->put && rq->num_types == 0)  /* a list of no types offers no file */
		return 0;
	if ((rq->filter == NULL && rq->filter_yd == NULL) || rq->pb == NULL || rq->pb_name == NULL || AEGetDescData(item, spec, FSSPEC_SIZE) != 0)
		return 1;
	memset(pb, 0, CINFO_SIZE);
	memset(rq->pb_name, 0, 64);
	memcpy(rq->pb_name, spec + FSS_NAME, spec[FSS_NAME] <= 63u ? spec[FSS_NAME] + 1u : 1u);
	classic_put32(pb + CI_NAMEPTR, guest_address(rq, rq->pb_name));
	memcpy(pb + CI_VREF, spec + FSS_VREF, 2);
	memcpy(pb + CI_FNDRINFO, info + NAVINFO_TYPE, 4);       /* fdType, fdCreator, fdFlags */
	memcpy(pb + CI_FNDRINFO + 4, info + NAVINFO_CREATOR, 4);
	memcpy(pb + CI_FNDRINFO + 8, info + NAVINFO_FLAGS, 2);
	memcpy(pb + CI_PARID, spec + FSS_PARID, 4);
	length = classic_get32(info + NAVINFO_DATASIZE);
	classic_put32(pb + CI_LGLEN, length);
	classic_put32(pb + CI_PYLEN, length);
	classic_put32(pb + CI_CRDAT, classic_get32(info + NAVINFO_CREATED));
	classic_put32(pb + CI_MDDAT, classic_get32(info + NAVINFO_MODIFIED));
	hide = rq->filter_yd != NULL ? rq->filter_yd(pb, rq->your_data) : rq->filter(pb);
	return !hide;
}

static void call_hook(const struct request *rq, int16_t item)
{
	if (rq->hook_yd != NULL)
		rq->hook_yd(item, NULL, rq->your_data);
	else if (rq->hook != NULL)
		rq->hook(item, NULL);
}

/* SFSaveDisk and CurDirStore, in the low-memory block of the process: the 68K launch's, else the classic Toolbox state's (a PowerPC program). The
   block is NULL where there is none (a test host). */
static uint8_t *sf_globals(uint32_t *disk_at, uint32_t *dir_at)
{
	struct classic_mem *m = classic_mem_peek();
	struct classic_error err;
	uint8_t *block = m != NULL && m->lm != NULL ? m->lm->block : classic_tb_process()->lowmem;

	if (block == NULL || classic_lowmem_address("SFSaveDisk", 2, disk_at, &err) != CLASSIC_OK
		|| classic_lowmem_address("CurDirStore", 4, dir_at, &err) != CLASSIC_OK)
		return NULL;
	return block;
}

/* Leaves SFSaveDisk (the negated volume reference number) and CurDirStore on the directory the package last showed (Inside Macintosh
   volume IV, Standard File Package) */
static void set_sf_directory(int16_t vol, int32_t dir)
{
	uint32_t disk_at, dir_at;
	uint8_t *block = sf_globals(&disk_at, &dir_at);

	if (block == NULL)
		return;
	classic_put16(block + disk_at, (uint16_t)-vol);
	classic_put32(block + dir_at, (uint32_t)dir);
}

/* The directory the dialog starts in as a file specification descriptor in desc (8 bytes): the one SFSaveDisk and CurDirStore name, which is
   the default directory until a dialog has left another there. Returns 1 when desc holds a descriptor (to be disposed). */
static int start_location(uint8_t desc[8])
{
	uint32_t disk_at, dir_at;
	uint8_t *block = sf_globals(&disk_at, &dir_at);
	int16_t vol = block != NULL ? (int16_t)-classic_get16(block + disk_at) : 0;
	int32_t dir = block != NULL ? (int32_t)classic_get32(block + dir_at) : 0;
	uint8_t spec[FSSPEC_SIZE], empty[2] = { 0, 0 };

	if (vol == 0 || dir == 0) {
		if (HGetVol(NULL, &vol, &dir) != 0)
			return 0;
		set_sf_directory(vol, dir);
	}
	if (FSMakeFSSpec(vol, dir, empty, spec) != 0)
		return 0;
	return AECreateDesc(TYPE_FSS, spec, FSSPEC_SIZE, desc) == 0;
}

/* Runs the dialog; returns 1 with the FSSpec of the choice in spec (70 bytes), the Finder type and flags of the file, and whether
   an existing file would be replaced; 0 when the user cancelled or the dialog could not be shown */
static int run_dialog(struct request *rq, uint8_t spec[FSSPEC_SIZE], uint32_t *type, uint16_t *flags, int *replacing)
{
	uint8_t *buffer = calloc(1, NAVOPT_BUFFER + NAVREPLY_BUFFER + 64);
	uint8_t *options = buffer, *reply = buffer + NAVOPT_BUFFER, finfo[16] = { 0 };
	uint8_t **type_list = NULL, *type_data = NULL, location[8] = { 0 };
	int have_location;
	uint32_t keyword, found;
	int32_t actual = 0;
	int ok = 0;
	int16_t err = USER_CANCELED;

	if (buffer == NULL)
		return 0;
	if (classic_glue_import_data("NavGetFile") == NULL || classic_glue_import_data("NavPutFile") == NULL) {
		free(buffer);  /* no Navigation Services in this environment: the user cannot be asked */
		return 0;
	}
	rq->pb = guest_block(CINFO_SIZE);
	rq->pb_name = guest_block(64);
	rq->env = classic_mem_peek() != NULL ? classic_mem_peek()->env : NULL;
	NavGetDefaultDialogOptions(options);
	if (rq->put && rq->prompt != NULL && rq->prompt[0] != 0)
		memcpy(options + NAVOPT_MESSAGE, rq->prompt, rq->prompt[0] + 1u);
	if (rq->put && rq->name != NULL && rq->name[0] != 0)
		memcpy(options + NAVOPT_SAVEDNAME, rq->name, rq->name[0] + 1u);
	have_location = start_location(location);
	call_hook(rq, HOOK_FIRST_CALL);
	if (rq->put) {
		err = NavPutFile(have_location ? location : NULL, reply, options, NULL, TYPE_ANY, TYPE_ANY, NULL);
	} else {
		/* a handle to a NavTypeList of the types: the list is read through the handle by Navigation Services */
		int count = rq->num_types > NUM_TYPES_MAX ? NUM_TYPES_MAX : rq->num_types;
		int i;

		if (count > 0) {
			type_data = calloc(1, NAVTYPELIST_TYPES + 4u * (unsigned)count);
			type_list = type_data != NULL ? calloc(1, sizeof *type_list) : NULL;
			if (type_list == NULL) {
				free(type_data);
				goto done;
			}
			*type_list = type_data;
			classic_put16(type_data + NAVTYPELIST_COUNT, (uint16_t)count);
			for (i = 0; i < count; i++)
				memcpy(type_data + NAVTYPELIST_TYPES + 4 * i, rq->types + 4 * i, 4);
		}
		err = NavGetFile(have_location ? location : NULL, reply, options, NULL, NULL, rq->filter != NULL || rq->filter_yd != NULL || rq->num_types == 0 ? (void *)object_filter : NULL,
			type_list, rq);
	}
	if (err == 0 && reply[NAVREPLY_VALID] != 0
		&& AEGetNthPtr(reply + NAVREPLY_SELECTION, 1, TYPE_FSS, &keyword, &found, spec, FSSPEC_SIZE, &actual) == 0
		&& actual == FSSPEC_SIZE) {
		ok = 1;
		*replacing = reply[NAVREPLY_REPLACING] != 0;
		if (FSpGetFInfo(spec, finfo) == 0) {
			*type = classic_get32(finfo);
			*flags = classic_get16(finfo + 8);
		}
	}
	NavDisposeReply(reply);
done:
	if (have_location)
		AEDisposeDesc(location);
	call_hook(rq, HOOK_LAST_CALL);
	guest_free(rq->pb);
	guest_free(rq->pb_name);
	free(type_list);
	free(type_data);
	free(buffer);
	return ok;
}

/* The working directory reference number for the directory with the file and the default directory of the next dialog */
static int16_t note_directory(const uint8_t spec[FSSPEC_SIZE])
{
	struct classic_tb *tb = classic_tb_process();
	int16_t vol = (int16_t)classic_get16(spec + FSS_VREF);
	int32_t dir = (int32_t)classic_get32(spec + FSS_PARID);

	set_sf_directory(vol, dir);
	return classic_tb_wd_ref(tb, vol, dir, 0);
}

static void fill_sf_reply(uint8_t *reply, int put, const uint8_t spec[FSSPEC_SIZE], uint32_t type)
{
	uint8_t len = spec[FSS_NAME] < SFR_NAME_MAX ? spec[FSS_NAME] : SFR_NAME_MAX;

	memset(reply, 0, SFREPLY_SIZE);
	reply[SFR_GOOD] = 1;
	if (!put)
		classic_put32(reply + SFR_TYPE, type);
	classic_put16(reply + SFR_VREF, (uint16_t)note_directory(spec));
	reply[SFR_NAME] = len;
	memcpy(reply + SFR_NAME + 1, spec + FSS_NAME + 1, len);
}

static void fill_standard_reply(uint8_t *reply, int put, const uint8_t spec[FSSPEC_SIZE], uint32_t type, uint16_t flags, int replacing)
{
	memset(reply, 0, STD_SIZE);
	reply[STD_GOOD] = 1;
	reply[STD_REPLACING] = (uint8_t)replacing;
	if (!put) {
		classic_put32(reply + STD_TYPE, type);
		classic_put16(reply + STD_FLAGS, flags);
	}
	memcpy(reply + STD_FILE, spec, FSSPEC_SIZE);
	note_directory(spec);
}

static void ask(struct request *rq, uint8_t *reply, int standard)
{
	uint8_t spec[FSSPEC_SIZE];
	uint32_t type = 0;
	uint16_t flags = 0;
	int replacing = 0;

	if (reply == NULL)
		return;
	if (!run_dialog(rq, spec, &type, &flags, &replacing)) {
		memset(reply, 0, standard ? STD_SIZE : SFREPLY_SIZE);
		return;
	}
	if (standard)
		fill_standard_reply(reply, rq->put, spec, type, flags, replacing);
	else
		fill_sf_reply(reply, rq->put, spec, type);
}

static struct request get_request(void *filter, int16_t num_types, void *type_list)
{
	struct request rq = { .put = 0, .filter = (sf_filter_fn)filter, .num_types = num_types, .types = type_list };

	if (rq.num_types < -1)
		rq.num_types = -1;
	if (rq.types == NULL && rq.num_types > 0)
		rq.num_types = -1;
	return rq;
}

void classic_sf_StandardGetFile(void *filter, int16_t num_types, void *type_list, void *reply)
{
	struct request rq = get_request(filter, num_types, type_list);

	ask(&rq, reply, 1);
}

void classic_sf_StandardPutFile(void *prompt, void *default_name, void *reply)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = default_name, .num_types = -1 };

	ask(&rq, reply, 1);
}

void classic_sf_SFGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply)
{
	struct request rq = get_request(filter, num_types, type_list);

	(void)where;   /* the panel is placed by the window system (GUESS SF3) */
	(void)prompt;  /* SFGetFile's prompt is not used by the dialog (Inside Macintosh volume I) */
	rq.hook = (sf_hook_fn)hook;
	ask(&rq, reply, 0);
}

void classic_sf_SFPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = name, .num_types = -1, .hook = (sf_hook_fn)hook };

	(void)where;
	ask(&rq, reply, 0);
}

void classic_sf_SFPGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply,
	int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id;
	(void)modal_filter;
	classic_sf_SFGetFile(where, prompt, filter, num_types, type_list, hook, reply);
}

void classic_sf_SFPPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply, int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id;
	(void)modal_filter;
	classic_sf_SFPutFile(where, prompt, name, hook, reply);
}

void classic_sf_CustomGetFile(void *filter, int16_t num_types, void *type_list, void *reply, int16_t dialog_id, uint32_t where,
	void *hook, void *modal_filter, void *active_list, void *activate, void *your_data)
{
	struct request rq = get_request(NULL, num_types, type_list);

	(void)dialog_id;
	(void)where;
	(void)modal_filter;
	(void)active_list;
	(void)activate;
	rq.filter_yd = (sf_filter_yd_fn)filter;
	rq.hook_yd = (sf_hook_yd_fn)hook;
	rq.your_data = your_data;
	ask(&rq, reply, 1);
}

void classic_sf_CustomPutFile(void *prompt, void *default_name, void *reply, int16_t dialog_id, uint32_t where, void *hook,
	void *modal_filter, void *active_list, void *activate, void *your_data)
{
	struct request rq = { .put = 1, .prompt = prompt, .name = default_name, .num_types = -1, .hook_yd = (sf_hook_yd_fn)hook,
		.your_data = your_data };

	(void)dialog_id;
	(void)where;
	(void)modal_filter;
	(void)active_list;
	(void)activate;
	ask(&rq, reply, 1);
}

#else

/* A program with no Navigation Services (a host test of the bridge): the user cancels, which the packages answer with a zero record */
static void cancel(void *reply, unsigned size)
{
	if (reply != NULL)
		memset(reply, 0, size);
}

void classic_sf_StandardGetFile(void *filter, int16_t num_types, void *type_list, void *reply)
{
	(void)filter; (void)num_types; (void)type_list;
	cancel(reply, STD_SIZE);
}
void classic_sf_StandardPutFile(void *prompt, void *default_name, void *reply)
{
	(void)prompt; (void)default_name;
	cancel(reply, STD_SIZE);
}
void classic_sf_SFGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply)
{
	(void)where; (void)prompt; (void)filter; (void)num_types; (void)type_list; (void)hook;
	cancel(reply, SFREPLY_SIZE);
}
void classic_sf_SFPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply)
{
	(void)where; (void)prompt; (void)name; (void)hook;
	cancel(reply, SFREPLY_SIZE);
}
void classic_sf_SFPGetFile(uint32_t where, void *prompt, void *filter, int16_t num_types, void *type_list, void *hook, void *reply,
	int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id; (void)modal_filter;
	classic_sf_SFGetFile(where, prompt, filter, num_types, type_list, hook, reply);
}
void classic_sf_SFPPutFile(uint32_t where, void *prompt, void *name, void *hook, void *reply, int16_t dialog_id, void *modal_filter)
{
	(void)dialog_id; (void)modal_filter;
	classic_sf_SFPutFile(where, prompt, name, hook, reply);
}
void classic_sf_CustomGetFile(void *filter, int16_t num_types, void *type_list, void *reply, int16_t dialog_id, uint32_t where,
	void *hook, void *modal_filter, void *active_list, void *activate, void *your_data)
{
	(void)filter; (void)num_types; (void)type_list; (void)dialog_id; (void)where; (void)hook; (void)modal_filter; (void)active_list;
	(void)activate; (void)your_data;
	cancel(reply, STD_SIZE);
}
void classic_sf_CustomPutFile(void *prompt, void *default_name, void *reply, int16_t dialog_id, uint32_t where, void *hook,
	void *modal_filter, void *active_list, void *activate, void *your_data)
{
	(void)prompt; (void)default_name; (void)dialog_id; (void)where; (void)hook; (void)modal_filter; (void)active_list;
	(void)activate; (void)your_data;
	cancel(reply, STD_SIZE);
}

#endif
