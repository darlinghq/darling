/* SPDX-License-Identifier: GPL-3.0-only */
/* GetSharedLibrary of LaunchCFMApp's core (cfm_fragments.c) against a fake host: the connections of
   the library table and the loading options. */
#include "cfm_fragments.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define LONGJMP_ADDRESS 0x22222222u
#define SYM_ADDRESS 0x33333333u

struct fake {
	int library_ok;
	unsigned open_calls;
	const char *open_path;
};

static int fake_open(void *ctx, const char *path)
{
	struct fake *f = ctx;

	f->open_calls++;
	f->open_path = path;
	return f->library_ok;
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f;
	h.open_library = fake_open;
	return h;
}

int main(void)
{
	struct fake fake = { .library_ok = 1 };
	struct cfm_host host = host_of(&fake);
	struct cfm_fragments f;
	struct cfm_connection *std, *again, *priv, *found, *bridged, *marker = (struct cfm_connection *)&f;
	struct cfm_connection *out = marker;
	unsigned opened;

	if (!cfm_fragments_init(&f, &host)) {
		printf("cfm_fragments_init failed\n");
		return 2;
	}

	/* loading */
	CHECK("StdCLib is found and connected", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		CFM_LOAD_REFERENCE, &std) == CFM_FRAG_OK && std != NULL);
	CHECK("through the library table: the host was asked about libSystem",
		fake.open_calls == 1 && fake.open_path != NULL && strcmp(fake.open_path, LIBSYSTEM) == 0);
	CHECK("asking again uses the connection (RT p. 1-17, step 1) and does not load again",
		cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &again) == CFM_FRAG_OK
		&& again == std && fake.open_calls == 1);
	CHECK("kFindLib finds that connection", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_ANY, CFM_LOAD_FIND,
		&found) == CFM_FRAG_OK && found == std);
	CHECK("kLoadNewCopy makes a connection of its own", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		CFM_LOAD_PRIVATE, &priv) == CFM_FRAG_OK && priv != NULL && priv != std);
	out = marker;
	opened = fake.open_calls;
	CHECK("kFindLib does not load: MathLib has no connection yet", cfm_get_shared_library(&f, "MathLib",
		CFM_ARCH_POWERPC, CFM_LOAD_FIND, &out) == CFM_FRAG_NO_LIBRARY && out == marker && fake.open_calls == opened);
	CHECK("a library that is not in the table is not found", cfm_get_shared_library(&f, "NoSuchLib",
		CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY && out == marker);
	CHECK("names are matched exactly", cfm_get_shared_library(&f, "stdclib", CFM_ARCH_POWERPC,
		CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY);
	CHECK("a 68K library is not found: there is no emulator", cfm_get_shared_library(&f, "StdCLib",
		0x6D36386B, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_NO_LIBRARY && out == marker);
	CHECK("an unknown option is a parameter error", cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC,
		3, &out) == CFM_FRAG_PARAM && out == marker);
	fake.library_ok = 0;
	CHECK("a library the host cannot load is a connection error", cfm_get_shared_library(&f, "MathLib",
		CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &out) == CFM_FRAG_LIB_CONN && out == marker);
	fake.library_ok = 1;
	CHECK("InterfaceLib, a library with bridge routines, is found through its group of images", (fake.open_calls = 0,
		cfm_get_shared_library(&f, "InterfaceLib", CFM_ARCH_POWERPC, CFM_LOAD_REFERENCE, &bridged) == CFM_FRAG_OK)
		&& bridged != NULL && fake.open_calls >= 1);

	{
		struct cfm_connection *many[20];
		unsigned i, j, distinct = 1;

		for (i = 0; i < 20; i++)
			distinct = distinct && cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_PRIVATE,
				&many[i]) == CFM_FRAG_OK && many[i] != NULL && many[i] != std && many[i] != bridged;
		for (i = 0; distinct && i < 20; i++)
			for (j = 0; j < i; j++)
				distinct = distinct && many[i] != many[j];
		CHECK("twenty private connections are twenty, and the table grows without losing the others", distinct
			&& cfm_get_shared_library(&f, "StdCLib", CFM_ARCH_POWERPC, CFM_LOAD_FIND, &found) == CFM_FRAG_OK
			&& found == std);
	}

	cfm_fragments_destroy(&f);
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
