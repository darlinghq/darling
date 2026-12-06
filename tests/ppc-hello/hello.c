// Copyright (C) 2026 Lubos Dolezel
// A C program for 32-bit PowerPC, built for Mac OS X 10.5, that runs through the ppc dyld and libSystem: it prints with
// printf and checks a few things of the C library along the way.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <sys/time.h>

static int fails;

static void check(int ok, const char* what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		fails++;
	}
}

static int compare_ints(const void* a, const void* b)
{
	return *(const int*)a - *(const int*)b;
}

int main(int argc, char** argv, char** envp)
{
	// `fault`: a load from an address that is not mapped, which ends the program with SIGSEGV
	if (argc > 1 && strcmp(argv[1], "fault") == 0) {
		volatile int* nowhere = (volatile int*)16;
		return *nowhere;
	}

	printf("hello from ppc, through dyld and libSystem\n");

	check(argc >= 1 && argv[0] != NULL && argv[argc] == NULL, "argv");
	check(envp != NULL, "envp");

	// the heap
	char* p = malloc(64);
	check(p != NULL, "malloc");
	strcpy(p, "big-endian");
	check(strlen(p) == 10 && strcmp(p, "big-endian") == 0, "string functions");
	p = realloc(p, 4096);
	check(p != NULL && strcmp(p, "big-endian") == 0, "realloc");
	free(p);

	// formatting, including a 64-bit integer and a double
	char buf[128];
	snprintf(buf, sizeof(buf), "%d %lld %.3f %s", -42, 1234567890123LL, 3.25, "x");
	check(strcmp(buf, "-42 1234567890123 3.250 x") == 0, "snprintf");
	check(strtol("-0x7f", NULL, 16) == -127, "strtol");
	check(atof("2.5") == 2.5, "atof");

	int v[] = { 5, 3, 9, 1 };
	qsort(v, 4, sizeof(int), compare_ints);
	check(v[0] == 1 && v[3] == 9, "qsort");

	// system calls through libsystem_kernel
	check(getpid() > 0, "getpid");
	struct timeval tv;
	check(gettimeofday(&tv, NULL) == 0 && tv.tv_sec > 1000000000, "gettimeofday");
	check(time(NULL) > 1000000000, "time");
	int fd = open("/nonexistent/ppc-hello", O_RDONLY);
	check(fd == -1 && errno == ENOENT, "errno of open");

	// the environment
	check(setenv("PPC_HELLO", "1", 1) == 0 && getenv("PPC_HELLO") != NULL && strcmp(getenv("PPC_HELLO"), "1") == 0,
		"setenv and getenv");

	printf("%s, %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
