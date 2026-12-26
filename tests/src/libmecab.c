/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Guest unit test for libmecab.dylib: calls all 82 placeholder functions and
 * checks what each returns.
 */

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

enum stub_result {
	RETURNS_VOID,
	RETURNS_NULL,
	RETURNS_ZERO,
	RETURNS_ONE,
	RETURNS_DOUBLE_ZERO,
	RETURNS_MESSAGE,
	RETURNS_VERSION,
};

struct stub {
	const char *name;
	enum stub_result result;
};

static const struct stub kStubs[] = {
	{ "mecab_cost_train", RETURNS_ONE },
	{ "mecab_destroy", RETURNS_VOID },
	{ "mecab_dict_gen", RETURNS_ONE },
	{ "mecab_dict_index", RETURNS_ONE },
	{ "mecab_dictionary_info", RETURNS_NULL },
	{ "mecab_do", RETURNS_ONE },
	{ "mecab_format_node", RETURNS_NULL },
	{ "mecab_get_all_morphs", RETURNS_ZERO },
	{ "mecab_get_feature", RETURNS_NULL },
	{ "mecab_get_lastname_length", RETURNS_ZERO },
	{ "mecab_get_lattice_level", RETURNS_ZERO },
	{ "mecab_get_partial", RETURNS_ZERO },
	{ "mecab_get_theta", RETURNS_DOUBLE_ZERO },
	{ "mecab_lattice_add_request_type", RETURNS_VOID },
	{ "mecab_lattice_clear", RETURNS_VOID },
	{ "mecab_lattice_destroy", RETURNS_VOID },
	{ "mecab_lattice_get_all_begin_nodes", RETURNS_NULL },
	{ "mecab_lattice_get_all_end_nodes", RETURNS_NULL },
	{ "mecab_lattice_get_begin_nodes", RETURNS_NULL },
	{ "mecab_lattice_get_bos_node", RETURNS_NULL },
	{ "mecab_lattice_get_boundary_constraint", RETURNS_ZERO },
	{ "mecab_lattice_get_end_nodes", RETURNS_NULL },
	{ "mecab_lattice_get_eos_node", RETURNS_NULL },
	{ "mecab_lattice_get_feature_constraint", RETURNS_NULL },
	{ "mecab_lattice_get_request_type", RETURNS_ZERO },
	{ "mecab_lattice_get_sentence", RETURNS_NULL },
	{ "mecab_lattice_get_size", RETURNS_ZERO },
	{ "mecab_lattice_get_theta", RETURNS_DOUBLE_ZERO },
	{ "mecab_lattice_get_z", RETURNS_DOUBLE_ZERO },
	{ "mecab_lattice_has_constraint", RETURNS_ZERO },
	{ "mecab_lattice_has_request_type", RETURNS_ZERO },
	{ "mecab_lattice_is_available", RETURNS_ZERO },
	{ "mecab_lattice_nbest_tostr", RETURNS_NULL },
	{ "mecab_lattice_nbest_tostr2", RETURNS_NULL },
	{ "mecab_lattice_new", RETURNS_NULL },
	{ "mecab_lattice_new_node", RETURNS_NULL },
	{ "mecab_lattice_next", RETURNS_ZERO },
	{ "mecab_lattice_remove_request_type", RETURNS_VOID },
	{ "mecab_lattice_set_boundary_constraint", RETURNS_VOID },
	{ "mecab_lattice_set_feature_constraint", RETURNS_VOID },
	{ "mecab_lattice_set_request_type", RETURNS_VOID },
	{ "mecab_lattice_set_result", RETURNS_VOID },
	{ "mecab_lattice_set_sentence", RETURNS_VOID },
	{ "mecab_lattice_set_sentence2", RETURNS_VOID },
	{ "mecab_lattice_set_theta", RETURNS_VOID },
	{ "mecab_lattice_set_z", RETURNS_VOID },
	{ "mecab_lattice_strerror", RETURNS_MESSAGE },
	{ "mecab_lattice_tostr", RETURNS_NULL },
	{ "mecab_lattice_tostr2", RETURNS_NULL },
	{ "mecab_model_destroy", RETURNS_VOID },
	{ "mecab_model_dictionary_info", RETURNS_NULL },
	{ "mecab_model_lookup", RETURNS_NULL },
	{ "mecab_model_new", RETURNS_NULL },
	{ "mecab_model_new2", RETURNS_NULL },
	{ "mecab_model_new_lattice", RETURNS_NULL },
	{ "mecab_model_new_tagger", RETURNS_NULL },
	{ "mecab_model_swap", RETURNS_ZERO },
	{ "mecab_model_transition_cost", RETURNS_ZERO },
	{ "mecab_nbest_init", RETURNS_ZERO },
	{ "mecab_nbest_init2", RETURNS_ZERO },
	{ "mecab_nbest_next_tonode", RETURNS_NULL },
	{ "mecab_nbest_next_tostr", RETURNS_NULL },
	{ "mecab_nbest_next_tostr2", RETURNS_NULL },
	{ "mecab_nbest_sparse_tostr", RETURNS_NULL },
	{ "mecab_nbest_sparse_tostr2", RETURNS_NULL },
	{ "mecab_nbest_sparse_tostr3", RETURNS_NULL },
	{ "mecab_new", RETURNS_NULL },
	{ "mecab_new2", RETURNS_NULL },
	{ "mecab_parse_lattice", RETURNS_ZERO },
	{ "mecab_set_all_morphs", RETURNS_VOID },
	{ "mecab_set_lattice_level", RETURNS_VOID },
	{ "mecab_set_partial", RETURNS_VOID },
	{ "mecab_set_theta", RETURNS_VOID },
	{ "mecab_sparse_tonode", RETURNS_NULL },
	{ "mecab_sparse_tonode2", RETURNS_NULL },
	{ "mecab_sparse_tostr", RETURNS_NULL },
	{ "mecab_sparse_tostr2", RETURNS_NULL },
	{ "mecab_sparse_tostr3", RETURNS_NULL },
	{ "mecab_strerror", RETURNS_MESSAGE },
	{ "mecab_system_eval", RETURNS_ONE },
	{ "mecab_test_gen", RETURNS_ONE },
	{ "mecab_version", RETURNS_VERSION },
};

_Static_assert(sizeof(kStubs) / sizeof(kStubs[0]) == 82, "expected 82 functions");

static void *load_symbol(void *handle, const char *name)
{
	(void)dlerror();
	void *symbol = dlsym(handle, name);
	const char *error = dlerror();
	if (symbol == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, error != NULL ? error : "returned NULL");
	}
	return symbol;
}

/* The stubs use none of their arguments, so each is called without any. */
static int stub_result_ok(void *symbol, enum stub_result result)
{
	const double zero = 0.0;
	double number;
	const char *text;

	switch (result) {
	case RETURNS_VOID:
		((void (*)(void))symbol)();
		return 1;
	case RETURNS_NULL:
		return ((void *(*)(void))symbol)() == NULL;
	case RETURNS_ZERO:
		return ((int (*)(void))symbol)() == 0;
	case RETURNS_ONE:
		return ((int (*)(void))symbol)() == 1;
	case RETURNS_DOUBLE_ZERO:
		number = ((double (*)(void))symbol)();
		return memcmp(&number, &zero, sizeof(zero)) == 0;
	case RETURNS_MESSAGE:
		text = ((const char *(*)(void))symbol)();
		return text != NULL && strcmp(text, "libmecab: unimplemented") == 0;
	case RETURNS_VERSION:
		text = ((const char *(*)(void))symbol)();
		return text != NULL && strcmp(text, "0.0") == 0;
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/usr/lib/libmecab.dylib";
	int failures = 0;

	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, dlerror());
		return 1;
	}

	for (size_t i = 0; i < sizeof(kStubs) / sizeof(kStubs[0]); i++) {
		void *symbol = load_symbol(handle, kStubs[i].name);
		if (symbol == NULL) {
			failures++;
		} else if (!stub_result_ok(symbol, kStubs[i].result)) {
			fprintf(stderr, "FAIL: %s returned something else than expected\n", kStubs[i].name);
			failures++;
		}
	}

	if (dlclose(handle) != 0) {
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, dlerror());
		failures++;
	}
	if (failures != 0) {
		return 1;
	}
	puts("PASS: libmecab_test");
	return 0;
}
