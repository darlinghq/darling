// Copyright (C) 2026 Lubos Dolezel
//
// thread_policy_get() reports the time constraint policy a thread was given with
// thread_policy_set(), and the arguments the two calls refuse.
// Prints OK, or the failures with a non-zero exit status.
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	uint32_t ms = (uint32_t)(1000000ull * tb.denom / tb.numer);
	thread_port_t self = mach_thread_self();
	thread_time_constraint_policy_data_t set = {10 * ms, 2 * ms, 5 * ms, FALSE}, got = {0};
	mach_msg_type_number_t count = THREAD_TIME_CONSTRAINT_POLICY_COUNT;
	boolean_t get_default = FALSE;

	CHECK(thread_policy_set(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&set,
		THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_SUCCESS);
	CHECK(thread_policy_get(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&got, &count, &get_default) == KERN_SUCCESS);
	CHECK(get_default == FALSE);
	CHECK(got.period == set.period && got.computation == set.computation && got.constraint == set.constraint
		&& got.preemptible == set.preemptible);

	thread_time_constraint_policy_data_t bad = {0, 5 * ms, 2 * ms, TRUE};
	CHECK(thread_policy_set(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&bad,
		THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_INVALID_ARGUMENT);
	CHECK(thread_policy_set(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&set, 1) == KERN_INVALID_ARGUMENT);

	// a standard policy takes the thread back to time sharing
	thread_standard_policy_data_t standard = {0};
	CHECK(thread_policy_set(self, THREAD_STANDARD_POLICY, (thread_policy_t)&standard,
		THREAD_STANDARD_POLICY_COUNT) == KERN_SUCCESS);
	count = THREAD_TIME_CONSTRAINT_POLICY_COUNT;
	get_default = FALSE;
	CHECK(thread_policy_get(self, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&got, &count, &get_default) == KERN_SUCCESS);
	CHECK(get_default == TRUE);

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
