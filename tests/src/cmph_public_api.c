// CFLAGS: -Isrc/external/cmph/src -lcmph
/*
 * Public API test for cmph (/usr/lib/libcmph.dylib).
 *
 * Documentation each part rests on:
 * - definition of a minimal perfect hash (n keys, n distinct results in 0..n-1):
 *   CONCEPTS.t2t "Basic Concepts";
 * - CHM is order preserving (README.t2t "Supported Algorithms", BMZ.t2t), and an
 *   ordered function's ids are the input indices (FAQ.t2t);
 * - BDZ and the newline-separated file adapter: README.t2t "Examples",
 *   examples/file_adapter_ex2.c; in-memory vector adapter:
 *   examples/vector_adapter_ex1.c;
 * - cmph_dump/cmph_load: examples/vector_adapter_ex1.c (file_adapter_ex2.c does
 *   neither); that cmph_dump returns nonzero on success is not documented, it
 *   comes from the code;
 * - BDZ ids differing from the input indices: an observation with this library
 *   and these keys, not a documented promise (README.t2t only says BDZ is not
 *   order preserving); it catches a library that always uses CHM;
 * - cmph_pack/cmph_packed_size/cmph_search_packed: comments in src/cmph.h;
 * - cmph_size: declared in src/cmph.h, used this way in tests/mphf_tests.c;
 * - more than 100 unique keys so that construction works in practice: FAQ.t2t;
 * - BRZ writes to the file given by cmph_config_set_mphf_fd and is loaded from
 *   it before use: README.t2t "Examples", examples/small_set_ex4.c.
 */
#include <cmph.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define NKEYS 200

static char storage[NKEYS][16];
static char *keys[NKEYS];
static int failures;

static void expect(int ok, const char *algo, const char *what)
{
	if (!ok) {
		printf("FAIL %s: %s\n", algo, what);
		failures++;
	}
}

static cmph_uint32 look(cmph_t *h, int i)
{
	return cmph_search(h, keys[i], (cmph_uint32)strlen(keys[i]));
}

static void check_packed(cmph_t *hash, const cmph_uint32 *ids, const char *name)
{
	cmph_uint32 size = cmph_packed_size(hash);
	void *packed = size ? malloc(size) : NULL;
	int i, same = 1;

	expect(packed != NULL, name, "no packed size or no memory");
	if (!packed)
		return;
	cmph_pack(hash, packed);
	for (i = 0; i < NKEYS; i++)
		same &= cmph_search_packed(packed, keys[i], (cmph_uint32)strlen(keys[i])) == ids[i];
	expect(same, name, "packed function gives different results");
	free(packed);
}

static void verify_brz(cmph_io_adapter_t *source, double c, const char *name)
{
	cmph_uint32 ids[NKEYS];
	char seen[NKEYS] = {0};
	int i, valid = 1;
	/* BRZ names its work files 0.cmph, 1.cmph...: a directory of its own keeps
	 * the slices of this test apart. 200 keys need only the first. */
	char dir[] = "/var/tmp/cmph-brz-XXXXXX", part[sizeof(dir) + 8];
	FILE *f = tmpfile();
	cmph_config_t *config;
	cmph_t *hash;

	expect(f != NULL && mkdtemp(dir) != NULL, name, "no temporary files");
	if (failures)
		return;
	config = cmph_config_new(source);
	cmph_config_set_algo(config, CMPH_BRZ);
	cmph_config_set_graphsize(config, c);
	cmph_config_set_tmp_dir(config, (cmph_uint8 *)dir);
	cmph_config_set_mphf_fd(config, f);
	hash = cmph_new(config);
	cmph_config_destroy(config);
	snprintf(part, sizeof(part), "%s/0.cmph", dir);
	expect(unlink(part) == 0 && rmdir(dir) == 0, name, "work file not where expected");
	expect(hash != NULL, name, "construction failed");
	if (!hash) {
		fclose(f);
		return;
	}
	expect(cmph_dump(hash, f) != 0, name, "dump failed");
	cmph_destroy(hash);
	rewind(f);
	hash = cmph_load(f);
	fclose(f);
	expect(hash != NULL, name, "load failed");
	if (!hash)
		return;
	for (i = 0; i < NKEYS; i++) {
		ids[i] = look(hash, i);
		if (ids[i] >= NKEYS || seen[ids[i]]++)
			valid = 0;
	}
	expect(valid, name, "results out of range or not distinct");
	check_packed(hash, ids, name);
	cmph_destroy(hash);
}

static void verify(cmph_io_adapter_t *source, CMPH_ALGO algo, const char *name, int ordered)
{
	cmph_uint32 ids[NKEYS];
	char seen[NKEYS] = {0};
	int i, in_range = 1, distinct = 1, in_order = 1, same = 1;
	cmph_config_t *config = cmph_config_new(source);
	cmph_t *hash, *loaded;
	FILE *f;

	cmph_config_set_algo(config, algo);
	hash = cmph_new(config);
	cmph_config_destroy(config);
	expect(hash != NULL, name, "construction failed");
	if (!hash)
		return;
	expect(cmph_size(hash) == NKEYS, name, "size differs from the number of keys");
	for (i = 0; i < NKEYS; i++) {
		ids[i] = look(hash, i);
		if (ids[i] >= NKEYS)
			in_range = 0;
		else if (seen[ids[i]]++)
			distinct = 0;
		if (ids[i] != (cmph_uint32)i)
			in_order = 0;
	}
	expect(in_range, name, "result out of range");
	expect(distinct, name, "two keys have the same result");
	if (ordered)
		expect(in_order, name, "key order not preserved");
	else
		expect(!in_order, name, "ids equal the input indices, algorithm ignored?");

	f = tmpfile();
	expect(f != NULL, name, "tmpfile failed");
	if (f) {
		expect(cmph_dump(hash, f) != 0, name, "dump failed");
		cmph_destroy(hash);
		rewind(f);
		loaded = cmph_load(f);
		fclose(f);
		expect(loaded != NULL, name, "load failed");
		if (!loaded)
			return;
		expect(cmph_size(loaded) == NKEYS, name, "loaded function has a different size");
		for (i = 0; i < NKEYS; i++)
			same &= look(loaded, i) == ids[i];
		expect(same, name, "loaded function gives different results");
		hash = loaded;
	}

	check_packed(hash, ids, name);
	cmph_destroy(hash);
}

int main(void)
{
	cmph_io_adapter_t *source;
	FILE *keyfile;
	int i;

	for (i = 0; i < NKEYS; i++) {
		snprintf(storage[i], sizeof(storage[i]), "key-%03d", i);
		keys[i] = storage[i];
	}

	source = cmph_io_vector_adapter(keys, NKEYS);
	verify(source, CMPH_CHM, "chm", 1);
	/* BRZ.t2t allows a c of 0.93 to 1.15; the packed form has to keep its fraction. */
	verify_brz(source, 1.0, "brz");
	verify_brz(source, 0.95, "brz, c 0.95");
	verify_brz(source, 1.15, "brz, c 1.15");
	cmph_io_vector_adapter_destroy(source);

	keyfile = tmpfile();
	expect(keyfile != NULL, "bdz", "tmpfile for keys failed");
	if (keyfile) {
		for (i = 0; i < NKEYS; i++)
			fprintf(keyfile, "%s\n", keys[i]);
		rewind(keyfile);
		source = cmph_io_nlfile_adapter(keyfile);
		expect(source->nkeys == NKEYS, "bdz", "file adapter counted wrong");
		verify(source, CMPH_BDZ, "bdz", 0);
		cmph_io_nlfile_adapter_destroy(source);
		fclose(keyfile);
	}

	if (failures)
		return 1;
	printf("PASS cmph_public_api\n");
	return 0;
}
