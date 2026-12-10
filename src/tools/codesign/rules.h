/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_CODESIGN_RULES_H
#define DARLING_TOOLS_CODESIGN_RULES_H

/*
 * The resource rules of a bundle, which decide how each file of the bundle is sealed in its
 * CodeResources file: sealed by its hash, left out (omit), allowed to be missing (optional), or
 * treated as code that is signed on its own (nested). Each rule is a regular expression on the
 * path of the file relative to the directory that holds Info.plist (the Contents directory of a macOS
 * bundle) and a weight; of the rules that match a path, the one with the highest weight applies.
 * The tables are the default rules for bundles: the version 1 rules (the "rules" of CodeResources) and
 * the version 2 rules ("rules2"), for a bundle that has a Resources directory and for one that does not
 * (the _flat tables).
 */

#include <regex.h>
#include <stdbool.h>
#include <stddef.h>

struct cs_rule {
	const char* pattern;     /* POSIX extended regular expression */
	bool omit;
	bool optional;
	bool nested;
	double weight;
};

struct cs_ruleset {
	const struct cs_rule* rules;
	size_t count;
	regex_t* compiled;
};

extern const struct cs_rule cs_rules_v1[];
extern const size_t cs_rules_v1_count;
extern const struct cs_rule cs_rules_v2[];
extern const size_t cs_rules_v2_count;
extern const struct cs_rule cs_rules_v1_flat[];
extern const size_t cs_rules_v1_flat_count;
extern const struct cs_rule cs_rules_v2_flat[];
extern const size_t cs_rules_v2_flat_count;

/* Compiles @p rules. Returns 0, or -1 if a pattern does not compile. Release with cs_ruleset_close. */
int cs_ruleset_open(struct cs_ruleset* set, const struct cs_rule* rules, size_t count);
void cs_ruleset_close(struct cs_ruleset* set);

/* the rule that applies to @p path, or NULL if none matches */
const struct cs_rule* cs_ruleset_match(const struct cs_ruleset* set, const char* path);

#endif
