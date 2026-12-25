/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Guest smoke test for libCRFSuite.dylib: verifies all 152 exported C symbols
 * resolve via dlsym and exercises representative placeholder calls safely.
 */
#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef void (*void_fn)(void);
typedef int (*int_fn)(void);
typedef void *(*ptr_fn)(void);
typedef double (*double_fn)(void);

_Static_assert(sizeof(void_fn) == sizeof(void *), "function pointer size");
_Static_assert(sizeof(int_fn) == sizeof(void *), "function pointer size");
_Static_assert(sizeof(ptr_fn) == sizeof(void *), "function pointer size");
_Static_assert(sizeof(double_fn) == sizeof(void *), "function pointer size");

static const char *const k_all_symbols[] = {
	/* Group A: CoreNLP statically bound crfsuite_* exports (21) */
	"crfsuite_create_instance",
	"crfsuite_data_append",
	"crfsuite_data_finish",
	"crfsuite_data_init",
	"crfsuite_dictionary_get_count",
	"crfsuite_dictionary_get_id_for_string",
	"crfsuite_dictionary_release",
	"crfsuite_instance_finish",
	"crfsuite_instance_init_n",
	"crfsuite_item_append_attribute",
	"crfsuite_item_init_with_capacity",
	"crfsuite_model_create_from_buffer",
	"crfsuite_model_get_tagger",
	"crfsuite_model_release",
	"crfsuite_tagger_marginal_point",
	"crfsuite_tagger_set_instance",
	"crfsuite_tagger_viterbi",
	"crfsuite_trainer_get_params",
	"crfsuite_trainer_release",
	"crfsuite_trainer_set_message_callback",
	"crfsuite_trainer_train_model_to_file_pointer",
	/* crf_* exports (27) */
	"crf_content_copy",
	"crf_content_init",
	"crf_content_set",
	"crf_create_instance",
	"crf_data_append",
	"crf_data_finish",
	"crf_data_init",
	"crf_data_maxlength",
	"crf_data_totalitems",
	"crf_evaluation_init",
	"crf_item_append_content",
	"crf_item_copy",
	"crf_item_finish",
	"crf_item_init",
	"crf_output_finish",
	"crf_output_init",
	"crf_output_init_n",
	"crf_paragraph_finish",
	"crf_paragraph_get_id",
	"crf_paragraph_get_item_count",
	"crf_paragraph_get_item_count_for_sentence",
	"crf_paragraph_init_with_attrs",
	"crf_paragraph_set_id",
	"crf_sequence_append",
	"crf_sequence_copy",
	"crf_sequence_finish",
	"crf_sequence_init",
	/* Remaining crfsuite_* exports (56) */
	"crfsuite_attribute_copy",
	"crfsuite_attribute_init",
	"crfsuite_attribute_set",
	"crfsuite_attribute_swap",
	"crfsuite_create_instance_from_file",
	"crfsuite_create_tokenizer_from_feature_file",
	"crfsuite_data_copy",
	"crfsuite_data_init_n",
	"crfsuite_data_maxlength",
	"crfsuite_data_swap",
	"crfsuite_data_totalitems",
	"crfsuite_delete_feature_tokenizer",
	"crfsuite_dictioanry_addref",
	"crfsuite_dictionary_create",
	"crfsuite_dictionary_get_string_for_id",
	"crfsuite_evaluation_accmulate",
	"crfsuite_evaluation_clear",
	"crfsuite_evaluation_finalize",
	"crfsuite_evaluation_finish",
	"crfsuite_evaluation_init",
	"crfsuite_evaluation_output",
	"crfsuite_feature_token_get_attribute",
	"crfsuite_feature_token_get_type",
	"crfsuite_feature_token_get_value",
	"crfsuite_feature_tokenizer_get_next_token",
	"crfsuite_get_id_from_dictionary",
	"crfsuite_instance_append",
	"crfsuite_instance_copy",
	"crfsuite_instance_empty",
	"crfsuite_instance_init",
	"crfsuite_instance_swap",
	"crfsuite_interlocked_decrement",
	"crfsuite_interlocked_increment",
	"crfsuite_item_copy",
	"crfsuite_item_empty",
	"crfsuite_item_finish",
	"crfsuite_item_init",
	"crfsuite_item_init_n",
	"crfsuite_item_swap",
	"crfsuite_model_addref",
	"crfsuite_model_create_from_file",
	"crfsuite_model_dump",
	"crfsuite_model_get_attrs",
	"crfsuite_model_get_labels",
	"crfsuite_model_get_number_of_attributes",
	"crfsuite_model_get_number_of_labels",
	"crfsuite_tagger_addref",
	"crfsuite_tagger_instance_length",
	"crfsuite_tagger_lognorm",
	"crfsuite_tagger_marginal_path",
	"crfsuite_tagger_release",
	"crfsuite_tagger_score",
	"crfsuite_tagger_tag_paragraph",
	"crfsuite_trainer_addref",
	"crfsuite_trainer_create",
	"crfsuite_trainer_train",
	/* my_crf_* export (1) */
	"my_crf_create_instance_from_file",
	/* maxent_* exports (29) */
	"maxent_add_training_sample",
	"maxent_classify",
	"maxent_copy_loaded_model_data",
	"maxent_copy_trained_model_data",
	"maxent_get_class_id",
	"maxent_get_class_label",
	"maxent_load_from_file",
	"maxent_load_with_bytes",
	"maxent_model_create",
	"maxent_model_release",
	"maxent_model_retain",
	"maxent_mutable_model_release",
	"maxent_num_classes",
	"maxent_sample_add_feature",
	"maxent_sample_add_feature_with_value",
	"maxent_sample_clear",
	"maxent_sample_create",
	"maxent_sample_description",
	"maxent_sample_get_label",
	"maxent_sample_release",
	"maxent_sample_set_label",
	"maxent_save_to_file",
	"maxent_save_to_file_with_threshold",
	"maxent_set_heldout",
	"maxent_train",
	"maxent_use_SGD",
	"maxent_use_default_SGD",
	"maxent_use_l1_regularizer",
	"maxent_use_l2_regularizer",
	/* svm_* exports (17) */
	"svm_check_parameter",
	"svm_check_probability_model",
	"svm_cross_validation",
	"svm_destroy_param",
	"svm_free_and_destroy_model",
	"svm_free_model_content",
	"svm_get_labels",
	"svm_get_nr_class",
	"svm_get_svm_type",
	"svm_get_svr_probability",
	"svm_load_model",
	"svm_predict",
	"svm_predict_probability",
	"svm_predict_values",
	"svm_save_model",
	"svm_set_print_string_function",
	"svm_train",
	/* libsvm_* export (1) - resolve only; never call or dereference */
	"libsvm_version",
};

_Static_assert(sizeof(k_all_symbols) / sizeof(k_all_symbols[0]) == 152,
	"expected exactly 152 exported symbols");

static void *load_symbol(void *handle, const char *name) {
	void *sym;
	const char *err;

	(void)dlerror();
	sym = dlsym(handle, name);
	err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: %s: %s\n", name, err != NULL ? err : "returned NULL");
		return NULL;
	}
	return sym;
}

static int check_void(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	void_fn fn;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	fn();
	return 0;
}

static int check_int(void *handle, const char *name, int expected) {
	void *sym = load_symbol(handle, name);
	int_fn fn;
	int got;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	got = fn();
	if (got != expected) {
		fprintf(stderr, "FAIL: %s returned %d, expected %d\n", name, got, expected);
		return 1;
	}
	return 0;
}

static int check_null(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	ptr_fn fn;
	void *got;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	got = fn();
	if (got != NULL) {
		fprintf(stderr, "FAIL: %s returned non-NULL\n", name);
		return 1;
	}
	return 0;
}

static int check_dzero(void *handle, const char *name) {
	void *sym = load_symbol(handle, name);
	double_fn fn;
	double got;
	double expected = 0.0;

	if (sym == NULL) {
		return 1;
	}
	memcpy(&fn, &sym, sizeof(fn));
	got = fn();
	if (memcmp(&got, &expected, sizeof(expected)) != 0) {
		fprintf(stderr, "FAIL: %s did not return IEEE-754 +0.0\n", name);
		return 1;
	}
	return 0;
}

int main(int argc, char **argv) {
	const char *path = "/usr/lib/libCRFSuite.dylib";
	const size_t count = sizeof(k_all_symbols) / sizeof(k_all_symbols[0]);
	void *handle;
	size_t i;
	int failed = 0;

	if (argc > 1 && argv[1][0] != '\0') {
		path = argv[1];
	}

	(void)dlerror();
	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	for (i = 0; i < count; i++) {
		if (load_symbol(handle, k_all_symbols[i]) == NULL) {
			failed = 1;
		}
	}

	/* Representative safe calls; libsvm_version is intentionally never called or dereferenced. */
	failed |= check_void(handle, "crfsuite_data_init");
	failed |= check_void(handle, "crfsuite_evaluation_accmulate");
	failed |= check_void(handle, "crfsuite_model_release");

	failed |= check_int(handle, "crfsuite_dictioanry_addref", 0);
	failed |= check_int(handle, "crfsuite_dictionary_get_count", 0);
	failed |= check_int(handle, "svm_get_nr_class", 0);

	failed |= check_int(handle, "crfsuite_create_instance", 1);
	failed |= check_int(handle, "crfsuite_trainer_train", 1);
	failed |= check_int(handle, "svm_save_model", 1);

	failed |= check_null(handle, "crfsuite_trainer_get_params");
	failed |= check_null(handle, "maxent_model_create");
	failed |= check_null(handle, "svm_load_model");

	failed |= check_dzero(handle, "crfsuite_tagger_marginal_point");
	failed |= check_dzero(handle, "crfsuite_tagger_lognorm");
	failed |= check_dzero(handle, "svm_predict");

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	if (failed != 0) {
		return 1;
	}

	printf("PASS: libcrfsuite_test\n");
	return 0;
}
