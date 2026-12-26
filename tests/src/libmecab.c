/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Guest unit test for libmecab.dylib.
 * Verifies dlopen, dlsym resolution of all 82 unprefixed C identifiers,
 * and safe-to-call unverified stub return values.
 */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef const char *(*str_void_fn)(void);
typedef const char *(*str_ptr_fn)(const void *);
typedef void *(*ptr_void_fn)(void);
typedef void *(*ptr_argc_fn)(int, char **);
typedef void *(*ptr_str_fn)(const char *);
typedef void *(*ptr_cptr_fn)(const void *);
typedef void *(*ptr_ptr_fn)(void *);
typedef void *(*ptr_pstr_len_fn)(void *, const char *, size_t);
typedef int (*int_cptr_fn)(const void *);
typedef int (*int_pstr_fn)(void *, const char *);
typedef int (*int_argc_fn)(int, char **);
typedef double (*dbl_cptr_fn)(const void *);
typedef void (*void_ptr_fn)(void *);

static const char *const kSymbols[] = {
	/* Basic tagger entry points (7) */
	"mecab_destroy",
	"mecab_get_feature",
	"mecab_get_lastname_length",
	"mecab_nbest_init2",
	"mecab_nbest_next_tonode",
	"mecab_new2",
	"mecab_sparse_tonode2",
	/* Remaining exports (75) */
	"mecab_cost_train",
	"mecab_dict_gen",
	"mecab_dict_index",
	"mecab_dictionary_info",
	"mecab_do",
	"mecab_format_node",
	"mecab_get_all_morphs",
	"mecab_get_lattice_level",
	"mecab_get_partial",
	"mecab_get_theta",
	"mecab_lattice_add_request_type",
	"mecab_lattice_clear",
	"mecab_lattice_destroy",
	"mecab_lattice_get_all_begin_nodes",
	"mecab_lattice_get_all_end_nodes",
	"mecab_lattice_get_begin_nodes",
	"mecab_lattice_get_bos_node",
	"mecab_lattice_get_boundary_constraint",
	"mecab_lattice_get_end_nodes",
	"mecab_lattice_get_eos_node",
	"mecab_lattice_get_feature_constraint",
	"mecab_lattice_get_request_type",
	"mecab_lattice_get_sentence",
	"mecab_lattice_get_size",
	"mecab_lattice_get_theta",
	"mecab_lattice_get_z",
	"mecab_lattice_has_constraint",
	"mecab_lattice_has_request_type",
	"mecab_lattice_is_available",
	"mecab_lattice_nbest_tostr",
	"mecab_lattice_nbest_tostr2",
	"mecab_lattice_new",
	"mecab_lattice_new_node",
	"mecab_lattice_next",
	"mecab_lattice_remove_request_type",
	"mecab_lattice_set_boundary_constraint",
	"mecab_lattice_set_feature_constraint",
	"mecab_lattice_set_request_type",
	"mecab_lattice_set_result",
	"mecab_lattice_set_sentence",
	"mecab_lattice_set_sentence2",
	"mecab_lattice_set_theta",
	"mecab_lattice_set_z",
	"mecab_lattice_strerror",
	"mecab_lattice_tostr",
	"mecab_lattice_tostr2",
	"mecab_model_destroy",
	"mecab_model_dictionary_info",
	"mecab_model_lookup",
	"mecab_model_new",
	"mecab_model_new2",
	"mecab_model_new_lattice",
	"mecab_model_new_tagger",
	"mecab_model_swap",
	"mecab_model_transition_cost",
	"mecab_nbest_init",
	"mecab_nbest_next_tostr",
	"mecab_nbest_next_tostr2",
	"mecab_nbest_sparse_tostr",
	"mecab_nbest_sparse_tostr2",
	"mecab_nbest_sparse_tostr3",
	"mecab_new",
	"mecab_parse_lattice",
	"mecab_set_all_morphs",
	"mecab_set_lattice_level",
	"mecab_set_partial",
	"mecab_set_theta",
	"mecab_sparse_tonode",
	"mecab_sparse_tostr",
	"mecab_sparse_tostr2",
	"mecab_sparse_tostr3",
	"mecab_strerror",
	"mecab_system_eval",
	"mecab_test_gen",
	"mecab_version",
};

static void *load_symbol(void *handle, const char *name)
{
	const char *err;
	void *sym;

	(void)dlerror();
	sym = dlsym(handle, name);
	err = dlerror();
	if (err != NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err);
		return NULL;
	}
	if (sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s) returned NULL\n", name);
		return NULL;
	}
	return sym;
}

static int load_fn(void *handle, const char *name, void *out, size_t out_size)
{
	void *sym = load_symbol(handle, name);
	if (sym == NULL || out_size != sizeof(sym)) {
		return 0;
	}
	memcpy(out, &sym, sizeof(sym));
	return 1;
}

static int check_str(const char *name, const char *got, const char *want)
{
	if (got == NULL || strcmp(got, want) != 0) {
		fprintf(stderr, "FAIL: %s returned %s, want %s\n",
			name, got != NULL ? got : "(null)", want);
		return 0;
	}
	return 1;
}

static int check_null(const char *name, const void *got)
{
	if (got != NULL) {
		fprintf(stderr, "FAIL: %s returned non-NULL\n", name);
		return 0;
	}
	return 1;
}

static int check_int(const char *name, int got, int want)
{
	if (got != want) {
		fprintf(stderr, "FAIL: %s returned %d, want %d\n", name, got, want);
		return 0;
	}
	return 1;
}

static int check_dbl(const char *name, double got, double want)
{
	if (got != want || memcmp(&got, &want, sizeof(got)) != 0) {
		fprintf(stderr, "FAIL: %s returned %f, want %f\n", name, got, want);
		return 0;
	}
	return 1;
}

int main(int argc, char **argv)
{
	static const size_t kExpectedCount = 82;
	static const char kUnimplemented[] = "libmecab: unimplemented";
	const char *path = (argc > 1) ? argv[1] : "/usr/lib/libmecab.dylib";
	size_t count = sizeof(kSymbols) / sizeof(kSymbols[0]);
	void *handle;
	int ok = 1;

	if (count != kExpectedCount) {
		fprintf(stderr, "FAIL: expected %zu symbols, have %zu\n", kExpectedCount, count);
		return 1;
	}

	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	for (size_t i = 0; i < count; i++) {
		if (load_symbol(handle, kSymbols[i]) == NULL) {
			ok = 0;
		}
	}

	{
		str_void_fn fn_version = NULL;
		str_ptr_fn fn_str = NULL;
		ptr_argc_fn fn_pargc = NULL;
		ptr_str_fn fn_pstr = NULL;
		ptr_void_fn fn_pvoid = NULL;
		ptr_cptr_fn fn_pcptr = NULL;
		ptr_ptr_fn fn_pptr = NULL;
		ptr_pstr_len_fn fn_sparse2 = NULL;
		int_cptr_fn fn_icptr = NULL;
		int_pstr_fn fn_ipstr = NULL;
		dbl_cptr_fn fn_dcptr = NULL;
		void_ptr_fn fn_vptr = NULL;
		int_argc_fn fn_driver = NULL;

		const char *str_null_names[] = {"mecab_strerror", "mecab_lattice_strerror"};
		const char *ptr_argc_names[] = {"mecab_new", "mecab_model_new"};
		const char *ptr_str_names[] = {"mecab_new2", "mecab_model_new2"};
		const char *int_cptr_names[] = {
			"mecab_get_lastname_length",
			"mecab_lattice_is_available",
			"mecab_lattice_has_constraint",
			"mecab_lattice_get_size",
		};
		const char *dbl_cptr_names[] = {
			"mecab_get_theta",
			"mecab_lattice_get_theta",
			"mecab_lattice_get_z",
		};
		const char *void_ptr_names[] = {
			"mecab_destroy",
			"mecab_lattice_destroy",
			"mecab_model_destroy",
			"mecab_lattice_clear",
		};
		const char *driver_names[] = {
			"mecab_cost_train",
			"mecab_dict_gen",
			"mecab_dict_index",
			"mecab_do",
			"mecab_system_eval",
			"mecab_test_gen",
		};

		if (load_fn(handle, "mecab_version", &fn_version, sizeof(fn_version))) {
			ok &= check_str("mecab_version", fn_version(), "0.0");
		} else {
			ok = 0;
		}
		for (size_t i = 0; i < sizeof(str_null_names) / sizeof(str_null_names[0]); i++) {
			if (load_fn(handle, str_null_names[i], &fn_str, sizeof(fn_str))) {
				ok &= check_str(str_null_names[i], fn_str(NULL), kUnimplemented);
			} else {
				ok = 0;
			}
		}
		for (size_t i = 0; i < sizeof(ptr_argc_names) / sizeof(ptr_argc_names[0]); i++) {
			if (load_fn(handle, ptr_argc_names[i], &fn_pargc, sizeof(fn_pargc))) {
				ok &= check_null(ptr_argc_names[i], fn_pargc(0, NULL));
			} else {
				ok = 0;
			}
		}
		for (size_t i = 0; i < sizeof(ptr_str_names) / sizeof(ptr_str_names[0]); i++) {
			if (load_fn(handle, ptr_str_names[i], &fn_pstr, sizeof(fn_pstr))) {
				ok &= check_null(ptr_str_names[i], fn_pstr(""));
			} else {
				ok = 0;
			}
		}
		if (load_fn(handle, "mecab_lattice_new", &fn_pvoid, sizeof(fn_pvoid))) {
			ok &= check_null("mecab_lattice_new", fn_pvoid());
		} else {
			ok = 0;
		}
		if (load_fn(handle, "mecab_get_feature", &fn_pcptr, sizeof(fn_pcptr))) {
			ok &= check_null("mecab_get_feature", fn_pcptr(NULL));
		} else {
			ok = 0;
		}
		if (load_fn(handle, "mecab_nbest_next_tonode", &fn_pptr, sizeof(fn_pptr))) {
			ok &= check_null("mecab_nbest_next_tonode", fn_pptr(NULL));
		} else {
			ok = 0;
		}
		if (load_fn(handle, "mecab_sparse_tonode2", &fn_sparse2, sizeof(fn_sparse2))) {
			ok &= check_null("mecab_sparse_tonode2", fn_sparse2(NULL, "", 0));
		} else {
			ok = 0;
		}
		for (size_t i = 0; i < sizeof(int_cptr_names) / sizeof(int_cptr_names[0]); i++) {
			if (load_fn(handle, int_cptr_names[i], &fn_icptr, sizeof(fn_icptr))) {
				ok &= check_int(int_cptr_names[i], fn_icptr(NULL), 0);
			} else {
				ok = 0;
			}
		}
		if (load_fn(handle, "mecab_nbest_init2", &fn_ipstr, sizeof(fn_ipstr))) {
			ok &= check_int("mecab_nbest_init2", fn_ipstr(NULL, ""), 0);
		} else {
			ok = 0;
		}
		for (size_t i = 0; i < sizeof(dbl_cptr_names) / sizeof(dbl_cptr_names[0]); i++) {
			if (load_fn(handle, dbl_cptr_names[i], &fn_dcptr, sizeof(fn_dcptr))) {
				ok &= check_dbl(dbl_cptr_names[i], fn_dcptr(NULL), 0.0);
			} else {
				ok = 0;
			}
		}
		for (size_t i = 0; i < sizeof(void_ptr_names) / sizeof(void_ptr_names[0]); i++) {
			if (load_fn(handle, void_ptr_names[i], &fn_vptr, sizeof(fn_vptr))) {
				fn_vptr(NULL);
			} else {
				ok = 0;
			}
		}
		for (size_t i = 0; i < sizeof(driver_names) / sizeof(driver_names[0]); i++) {
			if (load_fn(handle, driver_names[i], &fn_driver, sizeof(fn_driver))) {
				ok &= check_int(driver_names[i], fn_driver(0, NULL), 1);
			} else {
				ok = 0;
			}
		}
	}

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, err != NULL ? err : "unknown error");
		ok = 0;
	}

	if (!ok) {
		return 1;
	}
	puts("PASS: libmecab_test");
	return 0;
}
