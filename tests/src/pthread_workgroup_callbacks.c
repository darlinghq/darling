// Copyright (C) 2026 Lubos Dolezel

#include <errno.h>
#include <pthread.h>
#include <stdio.h>

#define PTHREAD_WORKGROUP_SPI 1
#include <pthread/workgroup_private.h>

// The callback owns workgroup setup. Use an opaque token to test that
// libpthread passes it through to the callback without interpreting it.
static char group_token;
static char start_token;
static char reject_token;

static void *start_routine(void *arg)
{
	return arg;
}

static int create_callback(pthread_t *thread, os_workgroup_t group,
		const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
	if (group != (os_workgroup_t)&group_token || start != start_routine)
		return EINVAL;
	if (arg == &reject_token)
		return EAGAIN;
	return pthread_create(thread, attr, start, arg);
}

int main(void)
{
	static const struct pthread_workgroup_functions_s functions = {
		.pwgf_version = PTHREAD_WORKGROUP_FUNCTIONS_VERSION,
		.pwgf_create_with_workgroup = create_callback,
	};
	pthread_t thread;
	void *result;
	os_workgroup_t group = (os_workgroup_t)&group_token;

	pthread_install_workgroup_functions_np(&functions);
	if (pthread_create_with_workgroup_np(&thread, group, NULL, start_routine, &reject_token) != EAGAIN ||
			pthread_create_with_workgroup_np(&thread, group, NULL, start_routine, &start_token) != 0 ||
			pthread_join(thread, &result) != 0 || result != &start_token)
		return 1;

	puts("pthread_workgroup_callbacks: OK");
	return 0;
}
