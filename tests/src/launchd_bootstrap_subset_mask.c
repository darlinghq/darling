// Copyright (C) 2026 Lubos Dolezel
//
// An explicit bootstrap subset can hide a service its ancestors registered: the bootstrap header documents that a
// subset's registration of a name overrides the same name of its ancestors, and that registering
// MACH_PORT_NULL for a name makes the name unknown in the subset (and in the subsets below it) without changing the
// ancestors. The test:
//
// - registers a service in the session bootstrap and makes a subset,
// - looks the service up in the subset (inherited: it is found),
// - registers MACH_PORT_NULL for the name in the subset: the lookup in the subset now fails with
//   BOOTSTRAP_UNKNOWN_SERVICE, a lookup in a subset made inside the first subset fails too, and the
//   lookup in the session bootstrap still returns the original port,
// - registers a real port for the name in the subset: the subset returns that port, the session bootstrap still
//   returns the original one, and a second subset of the session bootstrap (a sibling) is unaffected,
// - checks that a name that was never registered is unknown in the subset and that masking it does not fail.
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static mach_port_t new_service_port(void)
{
	mach_port_t port = MACH_PORT_NULL;

	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return MACH_PORT_NULL;
	if (mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND) != KERN_SUCCESS)
		return MACH_PORT_NULL;
	return port;
}

// The port a lookup returned is a send right to the port that was registered: both are send rights on the same
// receive port in this task, so they carry the same name.
static int lookup_is(mach_port_t bootstrap, const char *name, mach_port_t expected)
{
	mach_port_t found = MACH_PORT_NULL;

	if (bootstrap_look_up(bootstrap, name, &found) != BOOTSTRAP_SUCCESS)
		return 0;
	return found == expected;
}

static kern_return_t lookup_error(mach_port_t bootstrap, const char *name)
{
	mach_port_t found = MACH_PORT_NULL;

	return bootstrap_look_up(bootstrap, name, &found);
}

int main(void)
{
	char name[128], unregistered[128];
	mach_port_t original, replacement, subset = MACH_PORT_NULL, nested = MACH_PORT_NULL, sibling = MACH_PORT_NULL;

	signal(SIGALRM, on_alarm);
	alarm(60);
	snprintf(name, sizeof name, "org.darling.test.subsetmask.%d", getpid());
	snprintf(unregistered, sizeof unregistered, "org.darling.test.subsetmask.none.%d", getpid());

	original = new_service_port();
	replacement = new_service_port();
	CHECK(original != MACH_PORT_NULL && replacement != MACH_PORT_NULL);
	CHECK(bootstrap_register(bootstrap_port, (char *)name, original) == BOOTSTRAP_SUCCESS);
	CHECK(bootstrap_subset(bootstrap_port, mach_task_self(), &subset) == BOOTSTRAP_SUCCESS);
	CHECK(bootstrap_subset(bootstrap_port, mach_task_self(), &sibling) == BOOTSTRAP_SUCCESS);

	// The subset inherits the ancestor's service.
	CHECK(lookup_is(subset, name, original));

	// Registering MACH_PORT_NULL hides the name in the subset only.
	CHECK(bootstrap_register(subset, (char *)name, MACH_PORT_NULL) == BOOTSTRAP_SUCCESS);
	CHECK(lookup_error(subset, name) == BOOTSTRAP_UNKNOWN_SERVICE);
	CHECK(bootstrap_subset(subset, mach_task_self(), &nested) == BOOTSTRAP_SUCCESS);
	CHECK(lookup_error(nested, name) == BOOTSTRAP_UNKNOWN_SERVICE);
	CHECK(lookup_is(bootstrap_port, name, original));
	CHECK(lookup_is(sibling, name, original));

	// A registration of a real port replaces the mask.
	CHECK(bootstrap_register(subset, (char *)name, replacement) == BOOTSTRAP_SUCCESS);
	CHECK(lookup_is(subset, name, replacement));
	CHECK(lookup_is(bootstrap_port, name, original));
	CHECK(lookup_is(sibling, name, original));

	// A name nobody registered is unknown, and hiding it is not an error.
	CHECK(lookup_error(subset, unregistered) == BOOTSTRAP_UNKNOWN_SERVICE);
	CHECK(bootstrap_register(subset, (char *)unregistered, MACH_PORT_NULL) == BOOTSTRAP_SUCCESS);
	CHECK(lookup_error(subset, unregistered) == BOOTSTRAP_UNKNOWN_SERVICE);

	if (g_failures == 0)
		printf("PASS: bootstrap subset masks inherited services\n");
	return g_failures ? 1 : 0;
}
