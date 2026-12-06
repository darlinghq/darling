/* SPDX-License-Identifier: GPL-3.0-only */

/* Host test of src/tools/codesign/rules.c: which rule applies to which path of a bundle */

#include <stdio.h>
#include <string.h>

#include "../rules.h"

static int checks, failures;

#define CHECK(name, cond) do { ++checks; if (!(cond)) { printf("FAIL: %s\n", name); ++failures; } } while (0)

enum { PLAIN, OMIT, OPTIONAL, NESTED, NONE };

static int kind(const struct cs_ruleset* set, const char* path, double* weight) {
	const struct cs_rule* rule = cs_ruleset_match(set, path);

	if (!rule) {
		return NONE;
	}
	if (weight) {
		*weight = rule->weight;
	}
	return rule->omit ? OMIT : rule->nested ? NESTED : rule->optional ? OPTIONAL : PLAIN;
}

static void expect(const struct cs_ruleset* set, const char* path, int want, double want_weight) {
	double weight = 0;
	int got = kind(set, path, &weight);
	char name[160];

	snprintf(name, sizeof(name), "%s", path);
	CHECK(name, got == want && (want == NONE || weight == want_weight));
	if (got != want || (want != NONE && weight != want_weight)) {
		printf("  %s: kind %d weight %g, wanted %d weight %g\n", path, got, weight, want, want_weight);
	}
}

int main(void) {
	struct cs_ruleset v2, v1, v2_flat, v1_flat;

	CHECK("v2 compiles", cs_ruleset_open(&v2, cs_rules_v2, cs_rules_v2_count) == 0);
	CHECK("v1 compiles", cs_ruleset_open(&v1, cs_rules_v1, cs_rules_v1_count) == 0);
	CHECK("v2 flat compiles", cs_ruleset_open(&v2_flat, cs_rules_v2_flat, cs_rules_v2_flat_count) == 0);
	CHECK("v1 flat compiles", cs_ruleset_open(&v1_flat, cs_rules_v1_flat, cs_rules_v1_flat_count) == 0);

	/* version 2 rules of a bundle with Resources */
	expect(&v2, "Resources/icon.icns", PLAIN, 20);
	expect(&v2, "Resources/en.lproj/Localizable.strings", OPTIONAL, 1000);
	expect(&v2, "Resources/en.lproj/locversion.plist", OMIT, 1100);
	expect(&v2, "Resources/Base.lproj/Main.nib", PLAIN, 1010);
	expect(&v2, "Info.plist", OMIT, 20);
	expect(&v2, "PkgInfo", OMIT, 20);
	expect(&v2, "version.plist", PLAIN, 20);
	expect(&v2, "embedded.provisionprofile", PLAIN, 20);
	expect(&v2, "MacOS/helper", NESTED, 10);
	expect(&v2, "Frameworks/Core.framework", NESTED, 10);
	/* a top-level entry is "nested" too: a directory of it that is not itself a bundle is looked into */
	expect(&v2, "Frameworks", NESTED, 10);
	expect(&v2, "PlugIns/Thing.appex/Contents/Info.plist", NESTED, 10);
	expect(&v2, "Library/Spotlight/x.mdimporter", NESTED, 10);
	expect(&v2, "Library/Other/x", PLAIN, 1);
	expect(&v2, "notes.txt", NESTED, 10);
	expect(&v2, "Resources/.DS_Store", OMIT, 2000);
	expect(&v2, "data/.DS_Store", OMIT, 2000);
	expect(&v2, "Resources/App.dSYM/Contents/x", PLAIN, 20);
	expect(&v2, "extras/App.dSYM/Contents/x", PLAIN, 11);

	/* version 1 rules: only Resources and version.plist are sealed */
	expect(&v1, "Resources/icon.icns", PLAIN, 1);
	expect(&v1, "Resources/de.lproj/x.strings", OPTIONAL, 1000);
	expect(&v1, "Resources/de.lproj/locversion.plist", OMIT, 1100);
	expect(&v1, "version.plist", PLAIN, 1);
	expect(&v1, "MacOS/helper", NONE, 0);
	expect(&v1, "Info.plist", NONE, 0);

	/* a bundle without Resources: everything is sealed, localizations are one level up */
	expect(&v2_flat, "data.bin", PLAIN, 1);
	expect(&v2_flat, "en.lproj/Localizable.strings", OPTIONAL, 1000);
	expect(&v2_flat, "Info.plist", OMIT, 20);
	expect(&v1_flat, "en.lproj/locversion.plist", OMIT, 1100);
	expect(&v1_flat, "data.bin", PLAIN, 1);

	cs_ruleset_close(&v2);
	cs_ruleset_close(&v1);
	cs_ruleset_close(&v2_flat);
	cs_ruleset_close(&v1_flat);
	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
