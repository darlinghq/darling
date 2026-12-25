// SPDX-License-Identifier: GPL-3.0-or-later
// Guest test of /usr/lib/libcmph.dylib with the calls that LanguageModeling imports: hash keys held
// in structures, pack, and check that every key gets its own index. Prints the image it loaded.
// Build: clang -I src/external/cmph/src tests/src/cmph_pack_search.c -lcmph -o cmph_pack_search
#include <cmph.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#define NAME "cmph-pack-search"
#define N 5000
static struct { cmph_uint32 pad; char key[12]; } e[N];

static void check(int ok, const char *what, int algo)
{
	if (ok)
		return;
	printf("FAIL: " NAME ": %s, algorithm %d\n", what, algo);
	exit(1);
}

static void round_trip(CMPH_ALGO algo, cmph_uint32 b, double graphsize)
{
	char seen[N] = {0};
	cmph_io_adapter_t *source = cmph_io_struct_vector_adapter(e, sizeof(e[0]), sizeof(e[0].pad), 8, N);
	cmph_config_t *config = cmph_config_new(source);
	cmph_config_set_algo(config, algo);
	cmph_config_set_verbosity(config, 0);
	if (b)
		cmph_config_set_b(config, b);
	if (graphsize > 0)
		cmph_config_set_graphsize(config, graphsize);
	cmph_t *hash = cmph_new(config);
	cmph_config_destroy(config);
	cmph_io_vector_adapter_destroy(source); // as LanguageModeling frees its struct adapter
	check(hash && cmph_size(hash) == N, "cmph_new or cmph_size", algo);
	void *packed = malloc(cmph_packed_size(hash));
	check(packed != NULL, "cmph_packed_size", algo);
	cmph_pack(hash, packed);
	for (int i = 0; i < N; i++) {
		cmph_uint32 id = cmph_search_packed(packed, e[i].key, 8);
		check(id < N && !seen[id], "out of range or collision", algo);
		check(id == cmph_search(hash, e[i].key, 8), "packed and unpacked differ", algo);
		seen[id] = 1;
	}
	cmph_destroy(hash);
	free(packed);
}

int main(void)
{
	Dl_info info;
	check(dladdr((const void *)cmph_new, &info) && info.dli_fname, "dladdr", -1);
	printf("LOADED: " NAME ": %s\n", info.dli_fname);
	fflush(stdout);
	for (int i = 0; i < N; i++)
		snprintf(e[i].key, sizeof(e[i].key), "k%07d", i * 7);
	round_trip(CMPH_BDZ, 7, 0);
	round_trip(CMPH_CHD, 5, 0.9);
	round_trip(CMPH_CHM, 0, 2.09);
	round_trip(CMPH_BMZ, 0, 1.15);
	printf("PASS: " NAME "\n");
	return 0;
}
