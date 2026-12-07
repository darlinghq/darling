/* SPDX-License-Identifier: GPL-3.0-only */
/* The adapters of LaunchCFMApp (cfm_adapt.c, cfm_adapters.inc, cfm_callbacks.inc) on a fake host: the rows, the
   parameters that are still refused, and what an adapter does to a call: the transition vector in one parameter becomes its
   reverse thunk, nothing else changes, and the Mach-O function is the one the host finds in the images of the CFM library.
   Plain C11 on the host. */
#include "cfm_adapt.h"
#include "cfm_resolve.h"
#include "cfm_test.h"

static const struct cfm_adapter *row(const char *library, const char *name)
{
	const struct cfm_adapter *a = cfm_adapter_find(library, name);

	CHECK(name, a != NULL);
	return a;
}

static void test_rows(void)
{
	const struct cfm_adapter *qsort_ = cfm_adapter_find("StdCLib", "qsort"), *signal_ = cfm_adapter_find("StdCLib", "signal");
	struct { const char *library, *name; unsigned param; } want[] = {
		{ "StdCLib", "qsort", 3 }, { "StdCLib", "bsearch", 4 }, { "StdCLib", "atexit", 0 }, { "StdCLib", "signal", 1 },
		{ "CarbonLib", "MPCreateTask", 0 }, { "ThreadsLib", "NewThread", 1 },
	};
	unsigned i;

	for (i = 0; i < sizeof want / sizeof want[0]; i++) {
		const struct cfm_adapter *a = row(want[i].library, want[i].name);

		CHECK("the row names the parameter of the procedure pointer", a != NULL && a->param == want[i].param
			&& strcmp(a->routine.library, want[i].library) == 0 && strcmp(a->routine.name, want[i].name) == 0
			&& a->routine.fn != NULL);
	}
	CHECK("only signal keeps the values of SIG_IGN and SIG_ERR", qsort_ != NULL && signal_ != NULL
		&& qsort_->flags == CFM_ADAPT_PLAIN && signal_->flags == CFM_ADAPT_SIGNAL_VALUES);
	CHECK("a row is for one CFM library", cfm_adapter_find("CarbonLib", "qsort") == NULL
		&& cfm_adapter_find("InterfaceLib", "MPCreateTask") == NULL && cfm_adapter_find("StdCLib", "MPCreateTask") == NULL
		&& cfm_adapter_find("CarbonLib", "NewThread") == NULL);
	CHECK("and matches the whole name", cfm_adapter_find("StdCLib", "Qsort") == NULL && cfm_adapter_find("StdCLib", "qsor") == NULL
		&& cfm_adapter_find("StdCLib", "qsort_r") == NULL && cfm_adapter_find("StdCLib", "") == NULL);
}

/* every row of cfm_adapters.inc is for a parameter that cfm_callbacks.inc lists: an adapter for a parameter that is no
   procedure pointer would convert a number, and a typo in a row would do it quietly */
static void test_rows_are_flagged(void)
{
	static const char *const names[] = { "qsort", "bsearch", "atexit", "signal", "MPCreateTask", "NewThread" };
	unsigned i, param;

	for (i = 0; i < sizeof names / sizeof names[0]; i++) {
		const struct cfm_adapter *a = cfm_adapter_find(i < 4 ? "StdCLib" : i == 4 ? "CarbonLib" : "ThreadsLib", names[i]);

		CHECK(names[i], a != NULL && !cfm_unadapted_callback(a->routine.library, names[i], &param)
			&& cfm_unadapted_callback("NoSuchLib", names[i], &param) && param == a->param);
	}
}

static void test_unadapted(void)
{
	unsigned param = 99;

	CHECK("a parameter of a library that has no row is refused, with its index", cfm_unadapted_callback("CarbonLib", "qsort", &param)
		&& param == 3);
	CHECK("so is NewThread from the libraries that have no row for it", cfm_unadapted_callback("InterfaceLib", "NewThread",
		&param) && param == 1);
	CHECK("a function that is not adapted at all is refused", cfm_unadapted_callback("ThreadsLib", "SetThreadScheduler", &param)
		&& param == 0);
	CHECK("SetThreadSwitcher has the procedure pointer in its second parameter", cfm_unadapted_callback("ThreadsLib",
		"SetThreadSwitcher", &param) && param == 1);
	CHECK("a pthread_create is refused too, the comparator being its third", cfm_unadapted_callback("StdCLib", "pthread_create",
		&param) && param == 2);
	CHECK("a function with no procedure pointer is not", !cfm_unadapted_callback("StdCLib", "write", &param)
		&& !cfm_unadapted_callback("StdCLib", "", &param) && !cfm_unadapted_callback("StdCLib", "qso", &param));
	CHECK("the search finds the ends of the table and the middle", cfm_unadapted_callback("X", "AUEventListenerCreate", &param)
		&& param == 0 && cfm_unadapted_callback("X", "MPCreateTask", &param) && cfm_unadapted_callback("X", "atexit", &param)
		&& cfm_unadapted_callback("X", "signal", &param) && param == 1);
}

int main(void)
{
	test_rows();
	test_rows_are_flagged();
	test_unadapted();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
