// Copyright (C) 2026 Lubos Dolezel
//
// Block, libc and xpc paths that the arm64e signing changes touch, as seen on every slice: qsort_b with a block
// comparator, atexit_b, a copied block (heap block isa and invoke), a thread-local variable in the main thread and a
// second thread, and the type of xpc objects. On x86_64 and i386 these must behave exactly as before the changes;
// on arm64e they additionally exercise the signed isa, the signed block invoke pointer and the signed TLV thunk.
#include <Block.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>

extern void* _NSConcreteMallocBlock[];
extern void* _NSConcreteStackBlock[];
extern void* _NSConcreteGlobalBlock[];

static int failures;
#define CHECK(cond, what) do { int ok_ = !!(cond); printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); if ( !ok_ ) ++failures; } while (0)

static __thread int tls_value = 7;
static int worker_value;
static void* worker(void* arg)
{
	(void)arg;
	tls_value += 35;
	worker_value = tls_value;
	return NULL;
}

static int exit_ran;
static void check_at_exit(void)
{
	if ( exit_ran != 1 ) {
		printf("FAIL atexit_b handler did not run\n");
		_exit(1);
	}
	printf("PASS atexit_b handler ran at exit\n");
}

int main(void)
{
	// qsort_b with a block comparator (stack block, then a heap copy)
	int values[] = { 5, 3, 9, 1, 7, 2 };
	__block int calls = 0;
	qsort_b(values, 6, sizeof(int), ^int(const void* a, const void* b) { ++calls; return *(const int*)a - *(const int*)b; });
	CHECK(values[0] == 1 && values[1] == 2 && values[2] == 3 && values[3] == 5 && values[4] == 7 && values[5] == 9, "qsort_b sorts with a block comparator");
	CHECK(calls > 0, "qsort_b called the block");
	int more[] = { 4, 8, 6 };
	int (^cmp)(const void*, const void*) = Block_copy(^int(const void* a, const void* b) { return *(const int*)b - *(const int*)a; });
	qsort_b(more, 3, sizeof(int), cmp);
	CHECK(more[0] == 8 && more[1] == 6 && more[2] == 4, "qsort_b with a copied block");

	// a copied block is a heap block and still callable
	int captured = 40;
	int (^heap)(int) = Block_copy(^(int x) { return x + captured; });
	CHECK(heap(2) == 42, "copied block invokes");
	CHECK(*(void**)heap == (void*)_NSConcreteMallocBlock, "copied block isa is the malloc block class");
	Block_release(heap);

	// thread-local variables in this and in another thread
	CHECK(tls_value == 7, "thread-local initial value in the main thread");
	pthread_t t;
	pthread_create(&t, NULL, worker, NULL);
	pthread_join(t, NULL);
	CHECK(worker_value == 42 && tls_value == 7, "thread-local storage is per thread");

	// xpc objects keep their type
	xpc_object_t dict = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_int64(dict, "k", 5);
	xpc_object_t str = xpc_string_create("s");
	CHECK(xpc_get_type(dict) == XPC_TYPE_DICTIONARY, "xpc dictionary type");
	CHECK(xpc_get_type(str) == XPC_TYPE_STRING, "xpc string type");
	CHECK(xpc_get_type(xpc_bool_create(true)) == XPC_TYPE_BOOL, "xpc bool type (static object)");
	CHECK(xpc_dictionary_get_int64(dict, "k") == 5, "xpc dictionary value");
	xpc_release(str);
	xpc_release(dict);

	// atexit_b: the handler runs at exit
	atexit_b(^{ check_at_exit(); });
	exit_ran = 1;
	printf(failures ? "FAILED\n" : "ALL PASSED\n");
	fflush(stdout);
	return failures != 0;
}
