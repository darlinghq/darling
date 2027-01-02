/* SPDX-License-Identifier: GPL-3.0-or-later */
// What mldr.c reads from and leaves in the environment; unused code of mldr.c is discarded.
#define main mldr_main
#include "mldr.c"
#undef main

#define OLD "__DARLING_SYSTEM_ROOT=/old"
#define NEW "__mldr_DYLD_ROOT_PATH=/new"
#define SOCK "__mldr_sockpath=/nonexistent.sock"

static const struct {
	const char *name, *in[6], *out[6], *root_path, *dylinker_root;
} cases[] = {
	{ "an inherited root is kept and used for dyld", { SOCK, "A=1", OLD }, { "A=1", OLD }, NULL, "/old" },
	{ "an explicit root replaces an earlier inherited one", { OLD, "A=1", SOCK, NEW }, { "A=1", NEW }, "/new", NULL },
	{ "an explicit root replaces a later inherited one", { NEW, SOCK, "A=1", OLD }, { NEW, "A=1" }, "/new", NULL },
	{ "without either root none is set", { SOCK, "A=1" }, { "A=1" }, NULL, NULL },
};

static bool same(const char* a, const char* b)
{
	return a == b || (a && b && strcmp(a, b) == 0);
}

int main(void)
{
	int failures = 0;

	for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); ++c) {
		char* env[6];
		struct load_results lr = {0};

		memcpy(env, cases[c].in, sizeof(env));
		environ = env;
		process_special_env(&lr);
		bool ok = same(lr.root_path, cases[c].root_path) && same(lr.dylinker_root, cases[c].dylinker_root);
		unset_special_env();
		for (size_t i = 0; ok && (env[i] || cases[c].out[i]); ++i)
			ok = same(env[i], cases[c].out[i]);
		printf("%s: %s\n", ok ? "PASS" : "FAIL", cases[c].name);
		failures += !ok;
	}
	return failures != 0;
}
