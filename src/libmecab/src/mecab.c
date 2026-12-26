/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Clean-room minimal stub of libmecab.dylib.
 * Exports the 82 _mecab_* symbols with unverified GUESS fail-safe
 * signatures and return values. No morphological state is fabricated.
 */

#include <stddef.h>

#define MECAB_EXPORT __attribute__((visibility("default")))

/* CoreNLP statically bound exports (7) */

MECAB_EXPORT void mecab_destroy(void *mecab)
{ (void)mecab; }

MECAB_EXPORT void *mecab_get_feature(const void *node)
{ (void)node; return NULL; }

MECAB_EXPORT int mecab_get_lastname_length(const void *mecab)
{ (void)mecab; return 0; }

MECAB_EXPORT int mecab_nbest_init2(void *mecab, const char *str)
{ (void)mecab; (void)str; return 0; }

MECAB_EXPORT void *mecab_nbest_next_tonode(void *mecab)
{ (void)mecab; return NULL; }

MECAB_EXPORT void *mecab_new2(const char *arg)
{ (void)arg; return NULL; }

MECAB_EXPORT void *mecab_sparse_tonode2(void *mecab, const char *str, size_t len)
{ (void)mecab; (void)str; (void)len; return NULL; }

/* Remaining exports (75) */

MECAB_EXPORT int mecab_cost_train(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT int mecab_dict_gen(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT int mecab_dict_index(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT void *mecab_dictionary_info(void *mecab)
{ (void)mecab; return NULL; }

MECAB_EXPORT int mecab_do(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT void *mecab_format_node(void *mecab, const void *node)
{ (void)mecab; (void)node; return NULL; }

MECAB_EXPORT int mecab_get_all_morphs(const void *mecab)
{ (void)mecab; return 0; }

MECAB_EXPORT int mecab_get_lattice_level(const void *mecab)
{ (void)mecab; return 0; }

MECAB_EXPORT int mecab_get_partial(const void *mecab)
{ (void)mecab; return 0; }

MECAB_EXPORT double mecab_get_theta(const void *mecab)
{ (void)mecab; return 0.0; }

MECAB_EXPORT void mecab_lattice_add_request_type(void *lattice, int request_type)
{ (void)lattice; (void)request_type; }

MECAB_EXPORT void mecab_lattice_clear(void *lattice)
{ (void)lattice; }

MECAB_EXPORT void mecab_lattice_destroy(void *lattice)
{ (void)lattice; }

MECAB_EXPORT void *mecab_lattice_get_all_begin_nodes(const void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT void *mecab_lattice_get_all_end_nodes(const void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT void *mecab_lattice_get_begin_nodes(const void *lattice, size_t pos)
{ (void)lattice; (void)pos; return NULL; }

MECAB_EXPORT void *mecab_lattice_get_bos_node(const void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT int mecab_lattice_get_boundary_constraint(const void *lattice, size_t pos)
{ (void)lattice; (void)pos; return 0; }

MECAB_EXPORT void *mecab_lattice_get_end_nodes(const void *lattice, size_t pos)
{ (void)lattice; (void)pos; return NULL; }

MECAB_EXPORT void *mecab_lattice_get_eos_node(const void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT void *mecab_lattice_get_feature_constraint(const void *lattice, size_t pos)
{ (void)lattice; (void)pos; return NULL; }

MECAB_EXPORT int mecab_lattice_get_request_type(const void *lattice)
{ (void)lattice; return 0; }

MECAB_EXPORT void *mecab_lattice_get_sentence(const void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT int mecab_lattice_get_size(const void *lattice)
{ (void)lattice; return 0; }

MECAB_EXPORT double mecab_lattice_get_theta(const void *lattice)
{ (void)lattice; return 0.0; }

MECAB_EXPORT double mecab_lattice_get_z(const void *lattice)
{ (void)lattice; return 0.0; }

MECAB_EXPORT int mecab_lattice_has_constraint(const void *lattice)
{ (void)lattice; return 0; }

MECAB_EXPORT int mecab_lattice_has_request_type(const void *lattice, int request_type)
{ (void)lattice; (void)request_type; return 0; }

MECAB_EXPORT int mecab_lattice_is_available(const void *lattice)
{ (void)lattice; return 0; }

MECAB_EXPORT void *mecab_lattice_nbest_tostr(void *lattice, size_t n)
{ (void)lattice; (void)n; return NULL; }

MECAB_EXPORT void *mecab_lattice_nbest_tostr2(void *lattice, size_t n, char *buf, size_t size)
{ (void)lattice; (void)n; (void)buf; (void)size; return NULL; }

MECAB_EXPORT void *mecab_lattice_new(void)
{ return NULL; }

MECAB_EXPORT void *mecab_lattice_new_node(void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT int mecab_lattice_next(void *lattice)
{ (void)lattice; return 0; }

MECAB_EXPORT void mecab_lattice_remove_request_type(void *lattice, int request_type)
{ (void)lattice; (void)request_type; }

MECAB_EXPORT void mecab_lattice_set_boundary_constraint(void *lattice, size_t pos, int boundary_type)
{ (void)lattice; (void)pos; (void)boundary_type; }

MECAB_EXPORT void mecab_lattice_set_feature_constraint(void *lattice, size_t begin_pos, size_t end_pos, const char *feature)
{ (void)lattice; (void)begin_pos; (void)end_pos; (void)feature; }

MECAB_EXPORT void mecab_lattice_set_request_type(void *lattice, int request_type)
{ (void)lattice; (void)request_type; }

MECAB_EXPORT void mecab_lattice_set_result(void *lattice, const char *str)
{ (void)lattice; (void)str; }

MECAB_EXPORT void mecab_lattice_set_sentence(void *lattice, const char *sentence)
{ (void)lattice; (void)sentence; }

MECAB_EXPORT void mecab_lattice_set_sentence2(void *lattice, const char *sentence, size_t len)
{ (void)lattice; (void)sentence; (void)len; }

MECAB_EXPORT void mecab_lattice_set_theta(void *lattice, double theta)
{ (void)lattice; (void)theta; }

MECAB_EXPORT void mecab_lattice_set_z(void *lattice, double z)
{ (void)lattice; (void)z; }

MECAB_EXPORT const char *mecab_lattice_strerror(const void *lattice)
{ (void)lattice; return "libmecab: unimplemented"; }

MECAB_EXPORT void *mecab_lattice_tostr(void *lattice)
{ (void)lattice; return NULL; }

MECAB_EXPORT void *mecab_lattice_tostr2(void *lattice, char *buf, size_t size)
{ (void)lattice; (void)buf; (void)size; return NULL; }

MECAB_EXPORT void mecab_model_destroy(void *model)
{ (void)model; }

MECAB_EXPORT void *mecab_model_dictionary_info(const void *model)
{ (void)model; return NULL; }

MECAB_EXPORT void *mecab_model_lookup(void *model, const char *begin, const char *end, void *lattice)
{ (void)model; (void)begin; (void)end; (void)lattice; return NULL; }

MECAB_EXPORT void *mecab_model_new(int argc, char **argv)
{ (void)argc; (void)argv; return NULL; }

MECAB_EXPORT void *mecab_model_new2(const char *arg)
{ (void)arg; return NULL; }

MECAB_EXPORT void *mecab_model_new_lattice(void *model)
{ (void)model; return NULL; }

MECAB_EXPORT void *mecab_model_new_tagger(void *model)
{ (void)model; return NULL; }

MECAB_EXPORT int mecab_model_swap(void *model, void *new_model)
{ (void)model; (void)new_model; return 0; }

MECAB_EXPORT int mecab_model_transition_cost(const void *model, unsigned short rc_attr, unsigned short lc_attr)
{ (void)model; (void)rc_attr; (void)lc_attr; return 0; }

MECAB_EXPORT int mecab_nbest_init(void *mecab, const char *str)
{ (void)mecab; (void)str; return 0; }

MECAB_EXPORT void *mecab_nbest_next_tostr(void *mecab)
{ (void)mecab; return NULL; }

MECAB_EXPORT void *mecab_nbest_next_tostr2(void *mecab, char *ostr, size_t olen)
{ (void)mecab; (void)ostr; (void)olen; return NULL; }

MECAB_EXPORT void *mecab_nbest_sparse_tostr(void *mecab, size_t n, const char *str)
{ (void)mecab; (void)n; (void)str; return NULL; }

MECAB_EXPORT void *mecab_nbest_sparse_tostr2(void *mecab, size_t n, const char *str, size_t len)
{ (void)mecab; (void)n; (void)str; (void)len; return NULL; }

MECAB_EXPORT void *mecab_nbest_sparse_tostr3(void *mecab, size_t n, const char *str, size_t len, char *ostr, size_t olen)
{ (void)mecab; (void)n; (void)str; (void)len; (void)ostr; (void)olen; return NULL; }

MECAB_EXPORT void *mecab_new(int argc, char **argv)
{ (void)argc; (void)argv; return NULL; }

MECAB_EXPORT int mecab_parse_lattice(void *mecab, void *lattice)
{ (void)mecab; (void)lattice; return 0; }

MECAB_EXPORT void mecab_set_all_morphs(void *mecab, int all_morphs)
{ (void)mecab; (void)all_morphs; }

MECAB_EXPORT void mecab_set_lattice_level(void *mecab, int level)
{ (void)mecab; (void)level; }

MECAB_EXPORT void mecab_set_partial(void *mecab, int partial)
{ (void)mecab; (void)partial; }

MECAB_EXPORT void mecab_set_theta(void *mecab, double theta)
{ (void)mecab; (void)theta; }

MECAB_EXPORT void *mecab_sparse_tonode(void *mecab, const char *str)
{ (void)mecab; (void)str; return NULL; }

MECAB_EXPORT void *mecab_sparse_tostr(void *mecab, const char *str)
{ (void)mecab; (void)str; return NULL; }

MECAB_EXPORT void *mecab_sparse_tostr2(void *mecab, const char *str, size_t len)
{ (void)mecab; (void)str; (void)len; return NULL; }

MECAB_EXPORT void *mecab_sparse_tostr3(void *mecab, const char *str, size_t len, char *ostr, size_t olen)
{ (void)mecab; (void)str; (void)len; (void)ostr; (void)olen; return NULL; }

MECAB_EXPORT const char *mecab_strerror(const void *mecab)
{ (void)mecab; return "libmecab: unimplemented"; }

MECAB_EXPORT int mecab_system_eval(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT int mecab_test_gen(int argc, char **argv)
{ (void)argc; (void)argv; return 1; }

MECAB_EXPORT const char *mecab_version(void)
{ return "0.0"; }
