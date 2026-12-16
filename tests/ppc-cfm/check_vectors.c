/* SPDX-License-Identifier: GPL-3.0-only */
/* The transition vectors of Mach-O function pointers (cfm_vectors.c) and the bridge routine that uses them,
   CFBundleGetFunctionPointerForName (cfm_bridge.c): the pointer that Darling's CFBundle gives comes back as the address of a
   vector {code, 0}, which is what PEF code calls through. Plain C11 on the host, on a fake host. */
#include <pthread.h>

#include "cfm_bridge.h"
#include "cfm_libmap.h"
#include "cfm_test.h"
#include "cfm_vectors.h"

enum { POOL = 0x38000000u, BUNDLE_FN = 0x50000010u, SLOTS = 4096 };

static uint8_t slots[SLOTS * 8];
static unsigned slots_given, slots_limit;
static int hide_function;

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int fake_alloc_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (slots_given == slots_limit)
		return 0;
	memset(slots + 8 * slots_given, 0xAA, 8);
	*host = slots + 8 * slots_given;
	*address = POOL + 8 * slots_given;
	slots_given++;
	return 1;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path;
	if (hide_function || strcmp(name, "CFBundleGetFunctionPointerForName") != 0)
		return 0;
	*address = BUNDLE_FN;
	return 1;
}

static struct { unsigned calls; uint32_t code, args[CFM_INVOKE_ARGS], r3; } invoked;

static uint32_t fake_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	invoked.calls++;
	invoked.code = code;
	memcpy(invoked.args, args, sizeof invoked.args);
	return invoked.r3;
}

static void test_vectors(void)
{
	struct cfm_host h;
	static struct cfm_vectors v;
	uint32_t a, b, c;
	unsigned i;

	memset(&h, 0, sizeof h);
	h.alloc_tvect = fake_alloc_tvect;
	slots_given = 0;
	slots_limit = SLOTS;
	CHECK("the lock is made", cfm_vectors_init(&v));
	CHECK("a vector is made", cfm_vector_of(&v, &h, 0xEF001000u, &a) && a == POOL && slots_given == 1);
	CHECK("it is {code, 0}, big-endian", be32(slots) == 0xEF001000u && be32(slots + 4) == 0);
	CHECK("the same code has the same vector, and none is made", cfm_vector_of(&v, &h, 0xEF001000u, &c) && c == a
		&& slots_given == 1 && v.used == 1);
	CHECK("another has the next", cfm_vector_of(&v, &h, 0xEF002000u, &b) && b == POOL + 8 && be32(slots + 8) == 0xEF002000u
		&& be32(slots + 12) == 0);
	for (i = 2; i < CFM_VECTOR_KNOWN; i++)
		CHECK("the known ones are kept", cfm_vector_of(&v, &h, 0xEF010000u + 16 * i, &c) && c == POOL + 8 * i);
	CHECK("a pointer past those still gets a vector", cfm_vector_of(&v, &h, 0xEF0FFFF0u, &c) && c == POOL + 8 * CFM_VECTOR_KNOWN
		&& v.used == CFM_VECTOR_KNOWN);
	CHECK("and one that was kept still has its own", cfm_vector_of(&v, &h, 0xEF002000u, &c) && c == b);

	slots_given = 0;
	slots_limit = 0;
	CHECK("a host with no memory gives none", !cfm_vector_of(&v, &h, 0xEF777000u, &a));
	h.alloc_tvect = NULL;
	CHECK("nor does one with no alloc_tvect", !cfm_vector_of(&v, &h, 0xEF777000u, &a));
}

struct cfm_threads {
	struct cfm_host *host;
	struct cfm_vectors *vectors;
};

static void *thread_body(void *arg)
{
	struct cfm_threads *t = arg;
	uint32_t at;
	unsigned i;

	for (i = 0; i < 200; i++)
		if (!cfm_vector_of(t->vectors, t->host, 0xEF100000u + 16 * i, &at))
			return arg;
	return NULL;
}

static void test_threads(void)
{
	struct cfm_host h;
	static struct cfm_vectors v;
	struct cfm_threads t = { &h, &v };
	pthread_t th[4];
	void *r[4];
	unsigned i;

	memset(&h, 0, sizeof h);
	h.alloc_tvect = fake_alloc_tvect;
	slots_given = 0;
	slots_limit = SLOTS;
	cfm_vectors_init(&v);
	for (i = 0; i < 4; i++)
		pthread_create(&th[i], NULL, thread_body, &t);
	for (i = 0; i < 4; i++)
		pthread_join(th[i], &r[i]);
	CHECK("four threads over the same 200 pointers make 200 vectors, once each", r[0] == NULL && r[1] == NULL && r[2] == NULL
		&& r[3] == NULL && v.used == 200 && slots_given == 200);
}

struct rig {
	struct cfm_host host;
	struct cfm_vectors vectors;
	struct cfm_bridge_env env;
};

static void rig_init(struct rig *g)
{
	memset(g, 0, sizeof *g);
	memset(&invoked, 0, sizeof invoked);
	slots_given = 0;
	slots_limit = SLOTS;
	hide_function = 0;
	g->host.alloc_tvect = fake_alloc_tvect;
	g->host.lookup = fake_lookup;
	cfm_vectors_init(&g->vectors);
	g->env.host = &g->host;
	g->env.vectors = &g->vectors;
	g->env.call = fake_invoke;
}

static void test_routine(void)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("CarbonLib", "CFBundleGetFunctionPointerForName");
	struct rig g;
	uint32_t args[CFM_BRIDGE_ARGS] = { 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7 }, res = 0xDEADBEEFu;
	const char *msg;

	CHECK("the routine is a row of CarbonLib", r != NULL && r->fn != NULL && cfm_bridge_find("InterfaceLib",
		"CFBundleGetFunctionPointerForName") == NULL);
	if (r == NULL)
		return;
	rig_init(&g);
	invoked.r3 = 0xEF583768u;
	CHECK("a pointer becomes a vector of {pointer, 0}", r->fn(&g.env, args, &res) == NULL && res == POOL && be32(slots) == 0xEF583768u
		&& be32(slots + 4) == 0 && invoked.calls == 1 && invoked.code == BUNDLE_FN);
	CHECK("with every register as it came", invoked.args[0] == 0xA0 && invoked.args[1] == 0xA1 && invoked.args[7] == 0xA7);
	invoked.r3 = 0xEF584000u;
	CHECK("the next pointer, the next vector", r->fn(&g.env, args, &res) == NULL && res == POOL + 8);
	invoked.r3 = 0xEF583768u;
	CHECK("the same pointer, the same vector", r->fn(&g.env, args, &res) == NULL && res == POOL && g.vectors.used == 2);
	invoked.r3 = 0;
	CHECK("NULL stays NULL, with no vector", r->fn(&g.env, args, &res) == NULL && res == 0 && g.vectors.used == 2);

	rig_init(&g);
	invoked.r3 = 0xEF583768u;
	slots_limit = 0;
	res = 7;
	CHECK("no memory for a vector is a refusal", (msg = r->fn(&g.env, args, &res)) != NULL
		&& strstr(msg, "CFBundleGetFunctionPointerForName") != NULL && strstr(msg, "no memory") != NULL && res == 7);
	rig_init(&g);
	hide_function = 1;
	CHECK("a function the images lack is a refusal", (msg = r->fn(&g.env, args, &res)) != NULL && invoked.calls == 0);
	rig_init(&g); g.env.vectors = NULL;
	CHECK("an environment without vectors refuses", r->fn(&g.env, args, &res) != NULL && invoked.calls == 0);
	rig_init(&g); g.env.call = NULL;
	CHECK("so does one that cannot call code", r->fn(&g.env, args, &res) != NULL);
	rig_init(&g); g.env.host = NULL;
	CHECK("or has no host", r->fn(&g.env, args, &res) != NULL);
}

int main(void)
{
	test_vectors();
	test_threads();
	test_routine();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
