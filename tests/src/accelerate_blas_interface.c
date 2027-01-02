/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * License: GPL-3.0-or-later
 */

/* What is particular to Accelerate's BLAS and LAPACK: the spellings of the names, what the functions return in the
   CLAPACK interface and in that of ACCELERATE_NEW_LAPACK, wrong arguments, and threads. */

#include <complex.h>
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#if __has_include(<BLAS/BLAS.h>)
#include <BLAS/BLAS.h>
#else
#include <Accelerate/Accelerate.h>
#endif

extern char **environ;
static int failures;
#define CHECK(condition, ...) \
	do { if (!(condition)) { failures++; printf("FAIL, line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void *symbol(const char *name)
{
	void *address = dlsym(RTLD_DEFAULT, name);
	if (!address) {
		printf("FAIL: no %s\n", name);
		exit(1);
	}
	return address;
}

static void test_returned_types(void)
{
	const float x[] = { 3, -4 }, y[] = { 2, 1 };
	const int two = 2, one = 1;
	static const char *const old[] = { "%s", "%s_" };
	char name[32];

	/* double in the one, float in the other */
	for (int spelling = 0; spelling < 4; spelling++) {
#define OLD_NAME(lower, upper) \
		(snprintf(name, sizeof(name), old[spelling % 2], spelling < 2 ? lower : upper), symbol(name))
		double result = ((double (*)(const int *, const float *, const int *, const float *, const int *)) OLD_NAME("sdot", "SDOT"))(&two, x, &one, y, &one);
		CHECK(result == 2, "%s: %g", name, result);
		result = ((double (*)(const int *, const float *, const int *)) OLD_NAME("snrm2", "SNRM2"))(&two, x, &one);
		CHECK(result == 5, "%s: %g", name, result);
		result = ((double (*)(const int *, const float *, const int *)) OLD_NAME("sasum", "SASUM"))(&two, x, &one);
		CHECK(result == 7, "%s: %g", name, result);
		result = ((double (*)(const int *, const float *, const int *)) OLD_NAME("scasum", "SCASUM"))(&one, x, &one);
		CHECK(result == 7, "%s: %g", name, result);
		float work[2];
		result = ((double (*)(const char *, const int *, const int *, const float *, const int *, float *)) OLD_NAME("slange", "SLANGE"))("M", &two, &one, x, &two, work);
		CHECK(result == 4, "%s: %g", name, result);
		result = ((double (*)(const char *)) OLD_NAME("slamch", "SLAMCH"))("B");
		CHECK(result == 2, "%s: %g", name, result);
	}
	float work[2];
	CHECK(((float (*)(const int *, const float *, const int *, const float *, const int *)) symbol("sdot$NEWLAPACK"))(&two, x, &one, y, &one) == 2, "sdot$NEWLAPACK");
	CHECK(((float (*)(const int *, const float *, const int *)) symbol("snrm2$NEWLAPACK"))(&two, x, &one) == 5, "snrm2$NEWLAPACK");
	CHECK(((float (*)(const char *, const int *, const int *, const float *, const int *, float *)) symbol("slange$NEWLAPACK"))("M", &two, &one, x, &two, work) == 4, "slange$NEWLAPACK");
	CHECK(((float (*)(const char *)) symbol("slamch$NEWLAPACK"))("B") == 2, "slamch$NEWLAPACK");
	CHECK(cblas_sdot(2, x, 1, y, 1) == 2 && cblas_snrm2(2, x, 1) == 5, "the C functions return float");

	/* complex functions store the result through an additional first argument in both */
	static const char *const complex_names[] = { "cdotc_", "cdotc$NEWLAPACK" };
	for (int i = 0; i < 2; i++) {
		float result[2] = { 0, 0 };
		((void (*)(float *, const int *, const float *, const int *, const float *, const int *)) symbol(complex_names[i]))(result, &one, x, &one, y, &one);
		CHECK(result[0] == 2 && result[1] == 11, "%s: %g%+gi", complex_names[i], result[0], result[1]);
	}

	/* subroutines of the old interface return 0 */
	float a = 2, b = 6; int pivot, info = -1;
	CHECK(((int (*)(const int *, const int *, float *, const int *, int *, float *, const int *, int *)) symbol("sgesv_"))(&one, &one, &a, &one, &pivot, &b, &one, &info) == 0
		&& info == 0 && b == 3, "sgesv_");
}

static const char *reported;
static int reported_position, reports;

static void note_error(const char *function, const char *parameter, const int *position, const int *value)
{
	(void) value;
	reports++;
	reported = strdup(function);
	reported_position = *position;
	CHECK(parameter && !*parameter, "the parameter name");
}

/* In a child process: does the call print and exit, and how? */
static int exit_status(void (*call)(void), char *output, size_t size)
{
	int ends[2], status = 0;
	size_t length = 0;
	pipe(ends);
	fflush(stdout);
	const pid_t child = fork();
	if (!child) {
		dup2(ends[1], 2);
		close(ends[0]);
		close(ends[1]);
		call();
		_exit(0);
	}
	close(ends[1]);
	for (ssize_t got; (got = read(ends[0], output + length, size - 1 - length)) > 0;)
		length += got;
	output[length] = 0;
	close(ends[0]);
	waitpid(child, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
}

static void wrong_c_call(void)
{
	double a = 1;
	cblas_dgemm(CblasColMajor, CblasNoTrans, CblasNoTrans, -1, 1, 1, 1, &a, 1, &a, 1, 0, &a, 1);
}

static void wrong_fortran_call(void)
{
	double a = 1; const int minus = -1, one = 1;
	((void (*)(const char *, const char *, const int *, const int *, const int *, const double *, const double *, const int *, const double *, const int *, const double *, double *, const int *)) symbol("dgemm_"))
		("N", "N", &minus, &one, &one, &a, &a, &one, &a, &one, &a, &a, &one);
}

/* QUIRK: errors.c in our BLAS describes what is not documented about the report */
static void testWrongArguments(void)
{
	void (*const calls[])(void) = { wrong_c_call, wrong_fortran_call };
	for (int i = 0; i < 2; i++) {
		char output[1000];
		const int status = exit_status(calls[i], output, sizeof(output));
		CHECK(status == 255 && strstr(output, "cblas_dgemm") && strstr(output, "arameter number 4 "), "call %d: status %d, %s", i, status, output);
	}
	SetBLASParamErrorProc(note_error);
	for (int i = 0; i < 2; i++) {
		reports = 0;
		calls[i]();
		CHECK(reports == 1 && !strcmp(reported, "cblas_dgemm") && reported_position == 4, "call %d: %d reports, %s %d", i, reports, reported, reported_position);
	}
	float one_value = 1;
	double two_values[] = { 1, 1 };
	reports = 0;
	catlas_sset(1, 2, &one_value, -1);
	CHECK(reports == 1 && reported_position == 4 && one_value == 1, "catlas_sset with a negative stride");
	catlas_zset(1, two_values, two_values, -1);
	CHECK(reports == 1, "catlas_zset with a negative stride");

	/* Conjugation without transposition is no value of CBLAS_TRANSPOSE in Accelerate, though xGEMV for real types takes it as no transposition */
	const enum CBLAS_TRANSPOSE conjugate = (enum CBLAS_TRANSPOSE) 114;
	const double matrix[] = { 1, 2, 3, 4 }, vector[] = { 1, 2 };
	double product[] = { -1, -1, -1, -1 };
	reports = 0;
	cblas_dgemm(CblasColMajor, conjugate, CblasNoTrans, 2, 2, 2, 1, matrix, 2, matrix, 2, 0, product, 2);
	CHECK(reports == 1 && reported_position == 2 && product[0] == -1, "cblas_dgemm with 114: %d reports", reports);
	cblas_dgemv(CblasColMajor, conjugate, 2, 2, 1, matrix, 2, vector, 1, 0, product, 1);
	CHECK(reports == 1 && product[0] == 7 && product[1] == 10, "cblas_dgemv with 114: %g %g", product[0], product[1]);
	SetBLASParamErrorProc(NULL);

	/* LAPACK only prints, and sets INFO */
	double a = 1; const int minus = -1, one = 1; int pivot, info = 0;
	((void (*)(const int *, const int *, double *, const int *, int *, double *, const int *, int *)) symbol("dgesv_"))(&minus, &one, &a, &one, &pivot, &a, &one, &info);
	CHECK(info == -1, "dgesv_: info %d", info);
}

/* ---- threads ---- */

enum { SIZE = 600 };
static double *a, *b, *c, *expected;

static void multiply(void)
{
	cblas_dgemm(CblasColMajor, CblasNoTrans, CblasNoTrans, SIZE, SIZE, SIZE, 1, a, SIZE, b, SIZE, 0, c, SIZE);
}

/* The elements are small integers, so the result has to be the same in any order of operations */
static int is_right(void)
{
	return !memcmp(c, expected, sizeof(double) * SIZE * SIZE);
}

static void prepare(void)
{
	const size_t count = (size_t) SIZE * SIZE;
	a = malloc(count * sizeof(double)), b = malloc(count * sizeof(double)), c = calloc(count, sizeof(double)), expected = calloc(count, sizeof(double));
	for (size_t i = 0; i < count; i++) {
		a[i] = (double) (i * 7919 % 17) - 8;
		b[i] = (double) (i * 104729 % 13) - 6;
	}
	for (int j = 0; j < SIZE; j++)
		for (int k = 0; k < SIZE; k++)
			for (int i = 0; i < SIZE; i++)
				expected[(size_t) j * SIZE + i] += a[(size_t) k * SIZE + i] * b[(size_t) j * SIZE + k];
}

static int thread_count(void)
{
	thread_act_array_t threads;
	mach_msg_type_number_t count = 0;
	if (task_threads(mach_task_self(), &threads, &count) != KERN_SUCCESS)
		return -1;
	for (mach_msg_type_number_t i = 0; i < count; i++)
		mach_port_deallocate(mach_task_self(), threads[i]);
	vm_deallocate(mach_task_self(), (vm_address_t) threads, count * sizeof(*threads));
	return count;
}

static void multiply_in_child(void)
{
	memset(c, 0, sizeof(double) * SIZE * SIZE);
	multiply();
	if (!is_right())
		_exit(1);
}

static void *multiply_on_realtime_thread(void *unused)
{
	mach_timebase_info_data_t base;
	mach_timebase_info(&base);
	const uint32_t millisecond = (uint32_t) (1000000.0 * base.denom / base.numer);
	thread_time_constraint_policy_data_t policy = { 10 * millisecond, 4 * millisecond, 9 * millisecond, TRUE };
	thread_policy_set(mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t) &policy, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
	multiply();
	return unused;
}

static void *multiply_repeatedly(void *unused)
{
	double *result = malloc(sizeof(double) * SIZE * SIZE);
	for (int i = 0; i < 3; i++) {
		cblas_dgemm(CblasColMajor, CblasNoTrans, CblasNoTrans, SIZE, SIZE, SIZE, 1, a, SIZE, b, SIZE, 0, result, SIZE);
		if (memcmp(result, expected, sizeof(double) * SIZE * SIZE))
			unused = (void *) 1;
	}
	free(result);
	return unused;
}

static void test_threads(void)
{
	char output[1000];
	prepare();

	/* nothing runs before the first large operation */
	const double small[] = { 1, 2, 3, 4 };
	double product[4];
	const int before = thread_count();
	cblas_dgemm(CblasColMajor, CblasNoTrans, CblasNoTrans, 2, 2, 2, 1, small, 2, small, 2, 0, product, 2);
	CHECK(thread_count() == before, "a small operation made the number of threads %d, from %d", thread_count(), before);

	pthread_t thread;
	pthread_create(&thread, NULL, multiply_on_realtime_thread, NULL);
	pthread_join(thread, NULL);
	CHECK(is_right(), "the product on a real-time thread");

	CHECK(BLASSetThreading(BLAS_THREADING_SINGLE_THREADED) == 0, "BLASSetThreading");
	CHECK(BLASGetThreading() == BLAS_THREADING_SINGLE_THREADED, "BLASGetThreading");
	multiply();
	CHECK(is_right(), "the product on one thread");
	BLASSetThreading(BLAS_THREADING_MULTI_THREADED);
	CHECK(BLASGetThreading() == BLAS_THREADING_MULTI_THREADED, "BLASGetThreading");

	multiply();
	CHECK(is_right(), "the product");
	printf("%d threads after a large product, %d before\n", thread_count(), before);

	/* more than macOS promises, where this crashes (26.7.3): a child process, which does not have the threads that the first process has started */
	int status = exit_status(multiply_in_child, output, sizeof(output));
	CHECK(status == 0, "the product in a child process: %d, %s", status, output);

	pthread_t several[4];
	for (int i = 0; i < 4; i++)
		pthread_create(&several[i], NULL, multiply_repeatedly, NULL);
	status = exit_status(multiply_in_child, output, sizeof(output));
	CHECK(status == 0, "the product in a child process that was made during others: %d, %s", status, output);
	for (int i = 0; i < 4; i++) {
		void *wrong;
		pthread_join(several[i], &wrong);
		CHECK(!wrong, "the product on several threads at once");
	}
}

/* What the process started with VECLIB_MAXIMUM_THREADS=1 does */
static int limited_process(void)
{
	prepare();
	const int before = thread_count();
	multiply();
	CHECK(is_right(), "the product with a limit");
	CHECK(thread_count() == before, "%d threads with a limit of 1, %d before", thread_count(), before);
	return failures != 0;
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "limited"))
		return limited_process();

	test_returned_types();
	testWrongArguments();
	test_threads();

	setenv("VECLIB_MAXIMUM_THREADS", "1", 1);
	char *arguments[] = { argv[0], "limited", NULL };
	pid_t child;
	int status = -1;
	fflush(stdout);
	CHECK(posix_spawn(&child, argv[0], NULL, NULL, arguments, environ) == 0 && waitpid(child, &status, 0) == child && status == 0, "the process with VECLIB_MAXIMUM_THREADS=1: %d", status);

	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	puts("PASS");
	return 0;
}
