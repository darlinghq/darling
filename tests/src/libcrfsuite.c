/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Guest unit test for libCRFSuite.dylib: calls all 151 placeholder functions,
 * checks what each returns, and looks up the one other export.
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
};

struct stub {
	const char *name;
	enum stub_result result;
};

static const struct stub kStubs[] = {
	{ "crf_content_copy", RETURNS_VOID },
	{ "crf_content_init", RETURNS_VOID },
	{ "crf_content_set", RETURNS_VOID },
	{ "crf_create_instance", RETURNS_ONE },
	{ "crf_data_append", RETURNS_ZERO },
	{ "crf_data_finish", RETURNS_VOID },
	{ "crf_data_init", RETURNS_VOID },
	{ "crf_data_maxlength", RETURNS_ZERO },
	{ "crf_data_totalitems", RETURNS_ZERO },
	{ "crf_evaluation_init", RETURNS_VOID },
	{ "crf_item_append_content", RETURNS_ZERO },
	{ "crf_item_copy", RETURNS_VOID },
	{ "crf_item_finish", RETURNS_VOID },
	{ "crf_item_init", RETURNS_VOID },
	{ "crf_output_finish", RETURNS_VOID },
	{ "crf_output_init", RETURNS_VOID },
	{ "crf_output_init_n", RETURNS_VOID },
	{ "crf_paragraph_finish", RETURNS_VOID },
	{ "crf_paragraph_get_id", RETURNS_NULL },
	{ "crf_paragraph_get_item_count", RETURNS_ZERO },
	{ "crf_paragraph_get_item_count_for_sentence", RETURNS_ZERO },
	{ "crf_paragraph_init_with_attrs", RETURNS_VOID },
	{ "crf_paragraph_set_id", RETURNS_VOID },
	{ "crf_sequence_append", RETURNS_ZERO },
	{ "crf_sequence_copy", RETURNS_VOID },
	{ "crf_sequence_finish", RETURNS_VOID },
	{ "crf_sequence_init", RETURNS_VOID },
	{ "crfsuite_attribute_copy", RETURNS_VOID },
	{ "crfsuite_attribute_init", RETURNS_VOID },
	{ "crfsuite_attribute_set", RETURNS_VOID },
	{ "crfsuite_attribute_swap", RETURNS_VOID },
	{ "crfsuite_create_instance", RETURNS_ONE },
	{ "crfsuite_create_instance_from_file", RETURNS_ONE },
	{ "crfsuite_create_tokenizer_from_feature_file", RETURNS_NULL },
	{ "crfsuite_data_append", RETURNS_ZERO },
	{ "crfsuite_data_copy", RETURNS_VOID },
	{ "crfsuite_data_finish", RETURNS_VOID },
	{ "crfsuite_data_init", RETURNS_VOID },
	{ "crfsuite_data_init_n", RETURNS_VOID },
	{ "crfsuite_data_maxlength", RETURNS_ZERO },
	{ "crfsuite_data_swap", RETURNS_VOID },
	{ "crfsuite_data_totalitems", RETURNS_ZERO },
	{ "crfsuite_delete_feature_tokenizer", RETURNS_VOID },
	{ "crfsuite_dictioanry_addref", RETURNS_ZERO },
	{ "crfsuite_dictionary_create", RETURNS_NULL },
	{ "crfsuite_dictionary_get_count", RETURNS_ZERO },
	{ "crfsuite_dictionary_get_id_for_string", RETURNS_ZERO },
	{ "crfsuite_dictionary_get_string_for_id", RETURNS_NULL },
	{ "crfsuite_dictionary_release", RETURNS_VOID },
	{ "crfsuite_evaluation_accmulate", RETURNS_VOID },
	{ "crfsuite_evaluation_clear", RETURNS_VOID },
	{ "crfsuite_evaluation_finalize", RETURNS_VOID },
	{ "crfsuite_evaluation_finish", RETURNS_VOID },
	{ "crfsuite_evaluation_init", RETURNS_VOID },
	{ "crfsuite_evaluation_output", RETURNS_ZERO },
	{ "crfsuite_feature_token_get_attribute", RETURNS_NULL },
	{ "crfsuite_feature_token_get_type", RETURNS_ZERO },
	{ "crfsuite_feature_token_get_value", RETURNS_DOUBLE_ZERO },
	{ "crfsuite_feature_tokenizer_get_next_token", RETURNS_NULL },
	{ "crfsuite_get_id_from_dictionary", RETURNS_ZERO },
	{ "crfsuite_instance_append", RETURNS_ZERO },
	{ "crfsuite_instance_copy", RETURNS_VOID },
	{ "crfsuite_instance_empty", RETURNS_ZERO },
	{ "crfsuite_instance_finish", RETURNS_VOID },
	{ "crfsuite_instance_init", RETURNS_VOID },
	{ "crfsuite_instance_init_n", RETURNS_VOID },
	{ "crfsuite_instance_swap", RETURNS_VOID },
	{ "crfsuite_interlocked_decrement", RETURNS_ZERO },
	{ "crfsuite_interlocked_increment", RETURNS_ZERO },
	{ "crfsuite_item_append_attribute", RETURNS_ZERO },
	{ "crfsuite_item_copy", RETURNS_VOID },
	{ "crfsuite_item_empty", RETURNS_ZERO },
	{ "crfsuite_item_finish", RETURNS_VOID },
	{ "crfsuite_item_init", RETURNS_VOID },
	{ "crfsuite_item_init_n", RETURNS_VOID },
	{ "crfsuite_item_init_with_capacity", RETURNS_VOID },
	{ "crfsuite_item_swap", RETURNS_VOID },
	{ "crfsuite_model_addref", RETURNS_ZERO },
	{ "crfsuite_model_create_from_buffer", RETURNS_ONE },
	{ "crfsuite_model_create_from_file", RETURNS_ONE },
	{ "crfsuite_model_dump", RETURNS_ONE },
	{ "crfsuite_model_get_attrs", RETURNS_NULL },
	{ "crfsuite_model_get_labels", RETURNS_NULL },
	{ "crfsuite_model_get_number_of_attributes", RETURNS_ZERO },
	{ "crfsuite_model_get_number_of_labels", RETURNS_ZERO },
	{ "crfsuite_model_get_tagger", RETURNS_ONE },
	{ "crfsuite_model_release", RETURNS_VOID },
	{ "crfsuite_tagger_addref", RETURNS_ZERO },
	{ "crfsuite_tagger_instance_length", RETURNS_ZERO },
	{ "crfsuite_tagger_lognorm", RETURNS_DOUBLE_ZERO },
	{ "crfsuite_tagger_marginal_path", RETURNS_DOUBLE_ZERO },
	{ "crfsuite_tagger_marginal_point", RETURNS_DOUBLE_ZERO },
	{ "crfsuite_tagger_release", RETURNS_VOID },
	{ "crfsuite_tagger_score", RETURNS_DOUBLE_ZERO },
	{ "crfsuite_tagger_set_instance", RETURNS_ONE },
	{ "crfsuite_tagger_tag_paragraph", RETURNS_ONE },
	{ "crfsuite_tagger_viterbi", RETURNS_ONE },
	{ "crfsuite_trainer_addref", RETURNS_ZERO },
	{ "crfsuite_trainer_create", RETURNS_NULL },
	{ "crfsuite_trainer_get_params", RETURNS_NULL },
	{ "crfsuite_trainer_release", RETURNS_VOID },
	{ "crfsuite_trainer_set_message_callback", RETURNS_VOID },
	{ "crfsuite_trainer_train", RETURNS_ONE },
	{ "crfsuite_trainer_train_model_to_file_pointer", RETURNS_ONE },
	{ "maxent_add_training_sample", RETURNS_ZERO },
	{ "maxent_classify", RETURNS_DOUBLE_ZERO },
	{ "maxent_copy_loaded_model_data", RETURNS_NULL },
	{ "maxent_copy_trained_model_data", RETURNS_NULL },
	{ "maxent_get_class_id", RETURNS_ZERO },
	{ "maxent_get_class_label", RETURNS_NULL },
	{ "maxent_load_from_file", RETURNS_NULL },
	{ "maxent_load_with_bytes", RETURNS_NULL },
	{ "maxent_model_create", RETURNS_NULL },
	{ "maxent_model_release", RETURNS_VOID },
	{ "maxent_model_retain", RETURNS_ZERO },
	{ "maxent_mutable_model_release", RETURNS_VOID },
	{ "maxent_num_classes", RETURNS_ZERO },
	{ "maxent_sample_add_feature", RETURNS_VOID },
	{ "maxent_sample_add_feature_with_value", RETURNS_VOID },
	{ "maxent_sample_clear", RETURNS_VOID },
	{ "maxent_sample_create", RETURNS_NULL },
	{ "maxent_sample_description", RETURNS_NULL },
	{ "maxent_sample_get_label", RETURNS_ZERO },
	{ "maxent_sample_release", RETURNS_VOID },
	{ "maxent_sample_set_label", RETURNS_VOID },
	{ "maxent_save_to_file", RETURNS_ONE },
	{ "maxent_save_to_file_with_threshold", RETURNS_ONE },
	{ "maxent_set_heldout", RETURNS_VOID },
	{ "maxent_train", RETURNS_ONE },
	{ "maxent_use_SGD", RETURNS_VOID },
	{ "maxent_use_default_SGD", RETURNS_VOID },
	{ "maxent_use_l1_regularizer", RETURNS_VOID },
	{ "maxent_use_l2_regularizer", RETURNS_VOID },
	{ "my_crf_create_instance_from_file", RETURNS_ONE },
	{ "svm_check_parameter", RETURNS_NULL },
	{ "svm_check_probability_model", RETURNS_ZERO },
	{ "svm_cross_validation", RETURNS_VOID },
	{ "svm_destroy_param", RETURNS_VOID },
	{ "svm_free_and_destroy_model", RETURNS_VOID },
	{ "svm_free_model_content", RETURNS_VOID },
	{ "svm_get_labels", RETURNS_VOID },
	{ "svm_get_nr_class", RETURNS_ZERO },
	{ "svm_get_svm_type", RETURNS_ZERO },
	{ "svm_get_svr_probability", RETURNS_DOUBLE_ZERO },
	{ "svm_load_model", RETURNS_NULL },
	{ "svm_predict", RETURNS_DOUBLE_ZERO },
	{ "svm_predict_probability", RETURNS_DOUBLE_ZERO },
	{ "svm_predict_values", RETURNS_DOUBLE_ZERO },
	{ "svm_save_model", RETURNS_ONE },
	{ "svm_set_print_string_function", RETURNS_VOID },
	{ "svm_train", RETURNS_NULL },
};

_Static_assert(sizeof(kStubs) / sizeof(kStubs[0]) == 151, "expected 151 functions");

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
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/usr/lib/libCRFSuite.dylib";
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
	/* It is not settled whether this one is data or a function, so it is only looked up. */
	if (load_symbol(handle, "libsvm_version") == NULL) {
		failures++;
	}

	if (dlclose(handle) != 0) {
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, dlerror());
		failures++;
	}
	if (failures != 0) {
		return 1;
	}
	puts("PASS: libcrfsuite_test");
	return 0;
}
