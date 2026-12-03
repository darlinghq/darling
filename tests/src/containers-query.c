// The container query SPI of libsystem_sandbox: a query can be created, configured and freed, but Darling has no app containers,
// so it never finds one: container_query_get_single_result() is NULL, container_query_get_last_error() then describes why, and
// a query that was not asked reports no error.
//   clang -o /tmp/containers-query tests/src/containers-query.c   (run inside Darling; any arch)
// Exits non-zero on failure.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct container_query_s* container_query_t;
typedef const void* container_error_t;
extern const char* const CONTAINER_PERSONA_PRIMARY;
extern container_query_t container_query_create(void);
extern void container_query_free(container_query_t);
extern void container_query_set_class(container_query_t, uint32_t);
extern void container_query_set_identifiers(container_query_t, const char* const*, size_t);
extern void container_query_set_persona_unique_string(container_query_t, const char*);
extern void container_query_operation_set_flags(container_query_t, uint64_t);
extern void* container_query_get_single_result(container_query_t);
extern container_error_t container_query_get_last_error(container_query_t);
extern char* container_error_copy_unlocalized_description(container_error_t);
extern void container_query_operation_set_platform(container_query_t, uint32_t);
extern const char* container_get_path(void*);
extern char* container_copy_sandbox_token(void*);

static int fail;

static void check(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	check(CONTAINER_PERSONA_PRIMARY != NULL && CONTAINER_PERSONA_PRIMARY[0] != '\0', "the primary persona is a non-empty string");
	container_query_t q = container_query_create();
	check(q != NULL, "a query is created");
	check(container_query_get_last_error(q) == NULL, "a new query has no error");
	const char* ids[] = { "org.example.app" };
	container_query_set_class(q, 2);
	container_query_set_identifiers(q, ids, 1);
	container_query_set_persona_unique_string(q, CONTAINER_PERSONA_PRIMARY);
	container_query_operation_set_flags(q, 0);
	container_query_operation_set_platform(q, 1);
	check(container_query_get_last_error(q) == NULL, "configuring does not set an error");
	check(container_query_get_single_result(q) == NULL, "no container is found");
	container_error_t err = container_query_get_last_error(q);
	check(err != NULL, "the failed lookup sets an error");
	char* text = container_error_copy_unlocalized_description(err);
	check(text != NULL && strlen(text) > 0, "the error has a description");
	free(text);
	check(container_error_copy_unlocalized_description(NULL) == NULL, "no error, no description");
	check(container_query_get_last_error(NULL) == NULL, "a NULL query has no error");
	check(container_query_get_single_result(NULL) == NULL, "a NULL query finds nothing");
	check(container_get_path(NULL) == NULL && container_copy_sandbox_token(NULL) == NULL, "no container, no path and no sandbox token");
	container_query_free(q);
	container_query_free(NULL);
	return fail;
}
