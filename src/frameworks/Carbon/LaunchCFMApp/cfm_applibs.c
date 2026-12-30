/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "cfm_applibs.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>

#include "cfm_file.h"
#include "cfm_initblock.h"
#include "cfm_launch.h"
#include "cfm_resfork.h"
#include "classic_internal.h"

enum { MAX_DEPTH = 32 };

static struct applibs {
	const struct cfm_host *host;
	struct cfm_fragments *fragments;
	char program[PATH_MAX], folder[PATH_MAX], library_folder[PATH_MAX];
	int library_folder_known;
	/* the libraries being prepared, the outermost first, each with its fragment once its sections are mapped */
	struct preparing {
		const char *name;
		const struct cfm_fragment *fragment;
	} preparing[MAX_DEPTH];
	unsigned depth;
	char why[256];
} libs;

static uint32_t be32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t be16(const uint8_t *p)
{
	return (uint32_t)p[0] << 8 | p[1];
}

/* 'cfrg' 0 in the bytes of a resource fork (More Macintosh Toolbox, "Resource File Format"): the header gives the offsets of
   the data and of the map, the map's type list gives each type's references */
static int fork_get(void *ctx, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length)
{
	const struct { const uint8_t *p; size_t n; } *fork = ctx;
	const uint8_t *r = fork->p;
	size_t n = fork->n, data_at, map_at, types, count, i;

	if (n < 16 || (data_at = be32(r)) > n || (map_at = be32(r + 4)) > n || n - map_at < 30)
		return 0;
	types = map_at + be16(r + map_at + 24);
	if (types + 2 > n)
		return 0;
	count = (be16(r + types) + 1) & 0xFFFF;
	for (i = 0; i < count && types + 10 + 8 * i <= n; i++) {
		const uint8_t *t = r + types + 2 + 8 * i;
		size_t refs = types + be16(t + 6), k;

		if (be32(t) != type)
			continue;
		for (k = 0; k <= be16(t + 4) && refs + 12 * (k + 1) <= n; k++) {
			const uint8_t *e = r + refs + 12 * k;
			size_t at = data_at + (be32(e + 4) & 0xFFFFFF);

			if ((int16_t)be16(e) != id)
				continue;
			if (at + 4 > n || be32(r + at) > n - at - 4)
				return 0;
			*length = be32(r + at);
			*data = r + at + 4;
			return 1;
		}
	}
	return 0;
}

struct wanted {
	const char *name;
	uint32_t current, old_imp;
	/* the best compatible member so far, and its file */
	int found;
	uint32_t version, old_def, offset, length;
	char path[PATH_MAX];
	const char *file;
};

/* The version check of chapter 1: the importer's definition version against the library's implementation version */
static int compatible(uint32_t def, uint32_t oldest_imp, uint32_t imp, uint32_t oldest_def)
{
	if (def == imp)
		return 1;
	return def > imp ? oldest_imp <= imp : oldest_def <= def;
}

static int visit(void *ctx, const struct classic_cfrg_member *m)
{
	struct wanted *w = ctx;
	size_t n = strlen(w->name);

	/* an import library ('cfrg' usage 0), complete, in the data fork */
	if (m->arch != CLASSIC_FOURCC('p', 'w', 'p', 'c') || m->usage != 0 || m->update != 0 || m->where != 1
		|| m->name[0] != n || memcmp(m->name + 1, w->name, n) != 0)
		return 0;
	/* a request by name has no version to check against */
	if ((w->current != 0 || w->old_imp != 0) && !compatible(w->current, w->old_imp, m->current_version, m->old_def_version))
		return 0;
	if (!w->found || m->current_version > w->version) {
		w->found = 1;
		w->version = m->current_version;
		w->old_def = m->old_def_version;
		w->offset = m->type;
		w->length = m->id;
		snprintf(w->path, sizeof w->path, "%s", w->file);
	}
	return 0;
}

static void look_in(struct wanted *w, const char *path)
{
	struct { uint8_t *p; size_t n; } fork;
	struct classic_res res = { &fork, fork_get };
	struct classic_error err;
	int present;

	fork.p = cfm_resfork_read(path, NULL, &fork.n);
	if (fork.p == NULL)
		return;
	w->file = path;
	(void)classic_cfrg_walk(&res, visit, w, &present, &err);
	free(fork.p);
}

static int is_shared_library_file(const char *path)
{
	uint8_t info[32];

	return getxattr(path, "com.apple.FinderInfo", info, sizeof info, 0, 0) == sizeof info && memcmp(info, "shlb", 4) == 0;
}

static void look_in_folder(struct wanted *w, const char *folder);

/* The application member of the program's 'cfrg' 0 */
static int visit_application(void *ctx, const struct classic_cfrg_member *m)
{
	if (m->arch != CLASSIC_FOURCC('p', 'w', 'p', 'c') || m->usage != 1)
		return 0;
	*(int16_t *)ctx = m->app_subdir;
	return 1;
}

/* The library folder that 'cfrg' 0 names by the ID of an 'alis' resource of the program's file (chapter 1, "The Code
   Fragment Resource"): an alias record made relative to the program */
static void find_library_folder(void)
{
	typedef int32_t (*make_ref_fn)(const uint8_t *, void *, uint8_t *);
	typedef int16_t (*resolve_fn)(const void *, uint8_t **, void *, uint8_t *);
	typedef uint8_t **(*new_handle_fn)(int32_t);
	typedef void (*dispose_fn)(uint8_t **);
	typedef int32_t (*path_fn)(const void *, uint8_t *, uint32_t);
	make_ref_fn make_ref;
	resolve_fn resolve;
	new_handle_fn new_handle;
	dispose_fn dispose;
	path_fn make_path;
	struct { uint8_t *p; size_t n; } fork;
	struct classic_res res = { &fork, fork_get };
	struct classic_error err;
	const uint8_t *record;
	uint32_t length;
	int16_t id = 0;
	int present;
	uint8_t **handle, changed;
	_Alignas(uint32_t) uint8_t from[80], to[80];

	if (libs.host->find_routine == NULL || (fork.p = cfm_resfork_read(libs.program, NULL, &fork.n)) == NULL)
		return;
	(void)classic_cfrg_walk(&res, visit_application, &id, &present, &err);
	make_ref = (make_ref_fn)libs.host->find_routine(libs.host->ctx, "FSPathMakeRef");
	resolve = (resolve_fn)libs.host->find_routine(libs.host->ctx, "FSResolveAlias");
	new_handle = (new_handle_fn)libs.host->find_routine(libs.host->ctx, "NewHandle");
	dispose = (dispose_fn)libs.host->find_routine(libs.host->ctx, "DisposeHandle");
	make_path = (path_fn)libs.host->find_routine(libs.host->ctx, "FSRefMakePath");
	if (id != 0 && make_ref && resolve && new_handle && dispose && make_path
		&& fork_get(&fork, CLASSIC_FOURCC('a', 'l', 'i', 's'), id, &record, &length)
		&& make_ref((const uint8_t *)libs.program, from, NULL) == 0 && (handle = new_handle((int32_t)length)) != NULL) {
		memcpy(*handle, record, length);
		if (resolve(from, handle, to, &changed) != 0
			|| make_path(to, (uint8_t *)libs.library_folder, sizeof libs.library_folder) != 0)
			libs.library_folder[0] = 0;
		dispose(handle);
	}
	free(fork.p);
}

static void search(struct wanted *w)
{
	/* the program's own file first, then its library folder, then its folder: the newest of the first place that has one */
	look_in(w, libs.program);
	if (!w->found && libs.library_folder[0] != 0)
		look_in_folder(w, libs.library_folder);
	if (!w->found)
		look_in_folder(w, libs.folder);
}

static void look_in_folder(struct wanted *w, const char *folder)
{
	DIR *d;
	struct dirent *e;

	if ((d = opendir(folder)) == NULL)
		return;
	while ((e = readdir(d)) != NULL) {
		char path[PATH_MAX];
		struct stat st;

		if (snprintf(path, sizeof path, "%s/%s", folder, e->d_name) >= (int)sizeof path
			|| stat(path, &st) != 0 || !S_ISREG(st.st_mode) || !is_shared_library_file(path))
			continue;
		look_in(w, path);
	}
	closedir(d);
}

static const struct cfm_fragment *failed(const char **why, const char *name, const char *what)
{
	/* the innermost reason is the one to report */
	if (*why == NULL) {
		snprintf(libs.why, sizeof libs.why, "%s: %s", name, what);
		*why = libs.why;
	}
	return NULL;
}

static void mapped(void *ctx, const struct cfm_fragment *fragment)
{
	((struct preparing *)ctx)->fragment = fragment;
}

static const struct cfm_fragment *load(void *ctx, const char *name, uint32_t current, uint32_t old_imp, int fresh,
	const char **why)
{
	struct cfm_fragments *f = libs.fragments;
	struct cfm_connection *c;
	struct cfm_fragment *fragment;
	struct cfm_file file;
	struct wanted w = { .name = name, .current = current, .old_imp = old_imp };
	struct cfm_error error;
	uint32_t length;
	unsigned i;
	char msg[200];

	(void)ctx;
	*why = NULL;
	if (!fresh && (c = cfm_fragments_library(f, name)) != NULL) {
		/* one instance of a library in a process: an incompatible one fails the importer */
		if ((current != 0 || old_imp != 0) && !compatible(current, old_imp, c->current_version, c->old_def_version))
			return failed(why, name, "the version that is loaded is not compatible");
		return c->fragment;
	}
	for (i = 0; i < libs.depth; i++)
		/* libraries that import each other: the outer one's exports have their addresses already */
		if (strcmp(libs.preparing[i].name, name) == 0 && libs.preparing[i].fragment != NULL)
			return libs.preparing[i].fragment;
	if (!libs.library_folder_known) {
		libs.library_folder_known = 1;
		find_library_folder();
	}
	search(&w);
	if (!w.found)
		return NULL;
	if (libs.depth == MAX_DEPTH)
		return failed(why, name, "too many libraries import one another");
	if (!cfm_file_load(w.path, libs.host, &file, msg, sizeof msg))
		return failed(why, name, msg);
	if (w.offset >= file.length || w.length > file.length - w.offset)
		return failed(why, name, "'cfrg' 0 names a fragment outside the data fork");
	length = w.length != 0 ? w.length : (uint32_t)file.length - w.offset;
	if ((fragment = calloc(1, sizeof *fragment)) == NULL)
		return failed(why, name, "out of memory");
	libs.preparing[libs.depth].name = name;
	libs.preparing[libs.depth].fragment = NULL;
	if (cfm_prepare_mapped(file.data + w.offset, length, libs.host, fragment, mapped, &libs.preparing[libs.depth++], &error) != CFM_OK) {
		libs.depth--;
		cfm_error_message(&error, msg, sizeof msg);
		free(fragment);
		return failed(why, name, msg);
	}
	libs.depth--;
	/* what its own imports loaded is in the table ahead of it */
	if ((c = cfm_fragments_add_library(f, name, fragment)) == NULL) {
		cfm_fragment_free(fragment);
		free(fragment);
		return failed(why, name, "out of memory");
	}
	c->private_copy = fresh;
	c->current_version = w.version;
	c->old_def_version = w.old_def;
	c->container_at = file.address + w.offset;
	c->container_length = length;
	c->container_offset = w.offset;
	/* for the initialization block: the specification of the library's file, where it has one */
	if (libs.host->find_routine != NULL) {
		typedef int32_t (*make_ref_fn)(const uint8_t *, void *, uint8_t *);
		typedef int32_t (*catalog_fn)(const void *, uint32_t, void *, void *, void *, void *);
		make_ref_fn make_ref = (make_ref_fn)libs.host->find_routine(libs.host->ctx, "FSPathMakeRef");
		catalog_fn catalog = (catalog_fn)libs.host->find_routine(libs.host->ctx, "FSGetCatalogInfo");
		_Alignas(uint32_t) uint8_t ref[80];
		uint8_t *spec = calloc(1, CFM_FSSPEC_SIZE);

		if (spec != NULL && make_ref != NULL && catalog != NULL && make_ref((const uint8_t *)w.path, ref, NULL) == 0
			&& catalog(ref, 0, NULL, NULL, spec, NULL) == 0)
			c->file_spec = spec;
		else
			free(spec);
	}
	return fragment;
}

void cfm_applibs_init(struct cfm_host *host, struct cfm_fragments *f, const char *path)
{
	char *slash;

	if (realpath(path, libs.program) == NULL)
		return;
	snprintf(libs.folder, sizeof libs.folder, "%s", libs.program);
	if ((slash = strrchr(libs.folder, '/')) == NULL)
		return;
	slash[slash == libs.folder] = 0;
	libs.host = host;
	libs.fragments = f;
	host->app_library = load;
	host->app_libraries = &libs;
}
