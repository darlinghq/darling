/* SPDX-License-Identifier: GPL-3.0-only */
#include "rules.h"

#include <stdlib.h>

/* the weight of a rule that has none: 1 */
const struct cs_rule cs_rules_v1[] = {
	{ "^Resources/", false, false, false, 1 },
	{ "^Resources/.*\\.lproj/", false, true, false, 1000 },
	{ "^Resources/.*\\.lproj/locversion.plist$", true, false, false, 1100 },
	{ "^Resources/Base\\.lproj/", false, false, false, 1010 },
	{ "^version.plist$", false, false, false, 1 },
};
const size_t cs_rules_v1_count = sizeof(cs_rules_v1) / sizeof(cs_rules_v1[0]);

const struct cs_rule cs_rules_v2[] = {
	{ ".*\\.dSYM($|/)", false, false, false, 11 },
	{ "^(.*/)?\\.DS_Store$", true, false, false, 2000 },
	{ "^(Frameworks|SharedFrameworks|PlugIns|Plug-ins|XPCServices|Helpers|MacOS|Library/(Automator|Spotlight|LoginItems))/", false, false, true, 10 },
	{ "^.*", false, false, false, 1 },
	{ "^Info\\.plist$", true, false, false, 20 },
	{ "^PkgInfo$", true, false, false, 20 },
	{ "^Resources/", false, false, false, 20 },
	{ "^Resources/.*\\.lproj/", false, true, false, 1000 },
	{ "^Resources/.*\\.lproj/locversion.plist$", true, false, false, 1100 },
	{ "^Resources/Base\\.lproj/", false, false, false, 1010 },
	{ "^[^/]+$", false, false, true, 10 },
	{ "^embedded\\.provisionprofile$", false, false, false, 20 },
	{ "^version\\.plist$", false, false, false, 20 },
};
const size_t cs_rules_v2_count = sizeof(cs_rules_v2) / sizeof(cs_rules_v2[0]);

/* a bundle that has no Resources directory (a flat one): the same rules, one level up */
const struct cs_rule cs_rules_v1_flat[] = {
	{ "^version.plist$", false, false, false, 1 },
	{ "^.*", false, false, false, 1 },
	{ "^.*\\.lproj/", false, true, false, 1000 },
	{ "^Base\\.lproj/", false, false, false, 1010 },
	{ "^.*\\.lproj/locversion.plist$", true, false, false, 1100 },
};
const size_t cs_rules_v1_flat_count = sizeof(cs_rules_v1_flat) / sizeof(cs_rules_v1_flat[0]);

const struct cs_rule cs_rules_v2_flat[] = {
	{ "^.*", false, false, false, 1 },
	{ ".*\\.dSYM($|/)", false, false, false, 11 },
	{ "^(.*/)?\\.DS_Store$", true, false, false, 2000 },
	{ "^Info\\.plist$", true, false, false, 20 },
	{ "^version\\.plist$", false, false, false, 20 },
	{ "^embedded\\.provisionprofile$", false, false, false, 20 },
	{ "^PkgInfo$", true, false, false, 20 },
	{ "^.*\\.lproj/", false, true, false, 1000 },
	{ "^Base\\.lproj/", false, false, false, 1010 },
	{ "^.*\\.lproj/locversion.plist$", true, false, false, 1100 },
};
const size_t cs_rules_v2_flat_count = sizeof(cs_rules_v2_flat) / sizeof(cs_rules_v2_flat[0]);

int cs_ruleset_open(struct cs_ruleset* set, const struct cs_rule* rules, size_t count) {
	set->rules = rules;
	set->count = count;
	set->compiled = calloc(count ? count : 1, sizeof(*set->compiled));
	if (!set->compiled) {
		return -1;
	}
	for (size_t i = 0; i < count; ++i) {
		if (regcomp(&set->compiled[i], rules[i].pattern, REG_EXTENDED | REG_NOSUB) != 0) {
			while (i--) {
				regfree(&set->compiled[i]);
			}
			free(set->compiled);
			set->compiled = NULL;
			return -1;
		}
	}
	return 0;
}

void cs_ruleset_close(struct cs_ruleset* set) {
	for (size_t i = 0; i < set->count; ++i) {
		regfree(&set->compiled[i]);
	}
	free(set->compiled);
	set->compiled = NULL;
}

const struct cs_rule* cs_ruleset_match(const struct cs_ruleset* set, const char* path) {
	const struct cs_rule* best = NULL;

	for (size_t i = 0; i < set->count; ++i) {
		if (regexec(&set->compiled[i], path, 0, NULL, 0) == 0 && (!best || set->rules[i].weight > best->weight)) {
			best = &set->rules[i];
		}
	}
	return best;
}
