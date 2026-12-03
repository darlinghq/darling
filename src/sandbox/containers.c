/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * The container query SPI (container_query_*), which test harnesses use to look up the app container of a bundle.
 *
 * Darling has no app containers and no daemon that manages them, so a query object can be created, configured and freed like on
 * macOS, but it never finds a container: container_query_get_single_result() returns NULL with a "not found" error that
 * container_query_get_last_error() hands out. The calls are noted on stderr when DARLING_LOG_PRIVATE_SYMBOLS is set.
 *
 * QUIRK: the prototypes are inferred from the symbol names (evidence tier: inference); every argument is a register-sized value,
 * and the setters do not keep pointers they are given. Test: tests/src/containers-query.c.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct container_error_s {
	int code;
	const char* description;
};

static const struct container_error_s container_error_not_found = { ENOENT, "No container matches the query" };

struct container_query_s {
	const struct container_error_s* last_error;
};

typedef struct container_query_s* container_query_t;
typedef const struct container_error_s* container_error_t;

// The primary persona of the current user; there is only one persona.
const char* const CONTAINER_PERSONA_PRIMARY = "PersonaPrimary";

static void container_log(const char* name)
{
	if (getenv("DARLING_LOG_PRIVATE_SYMBOLS") != NULL) {
		fprintf(stderr, "darling: libsystem_sandbox private symbol %s called, no containers exist\n", name);
	}
}

container_query_t container_query_create(void)
{
	container_log("container_query_create");
	return calloc(1, sizeof(struct container_query_s));
}

void container_query_free(container_query_t query)
{
	free(query);
}

void container_query_set_class(container_query_t query, uint32_t container_class)
{
	(void)container_class;
	container_log("container_query_set_class");
	if (query != NULL) {
		query->last_error = NULL;
	}
}

void container_query_set_identifiers(container_query_t query, const char* const* identifiers, size_t count)
{
	(void)identifiers; (void)count;
	container_log("container_query_set_identifiers");
	if (query != NULL) {
		query->last_error = NULL;
	}
}

void container_query_set_persona_unique_string(container_query_t query, const char* persona)
{
	(void)persona;
	container_log("container_query_set_persona_unique_string");
	if (query != NULL) {
		query->last_error = NULL;
	}
}

void container_query_operation_set_flags(container_query_t query, uint64_t flags)
{
	(void)flags;
	container_log("container_query_operation_set_flags");
	if (query != NULL) {
		query->last_error = NULL;
	}
}

// Always NULL: there are no containers. The reason is available from container_query_get_last_error().
void* container_query_get_single_result(container_query_t query)
{
	container_log("container_query_get_single_result");
	if (query != NULL) {
		query->last_error = &container_error_not_found;
	}
	return NULL;
}

container_error_t container_query_get_last_error(container_query_t query)
{
	return query != NULL ? query->last_error : NULL;
}

// A malloc'd description of an error obtained from container_query_get_last_error(); NULL for no error.
char* container_error_copy_unlocalized_description(container_error_t error)
{
	return error != NULL ? strdup(error->description) : NULL;
}

void container_query_operation_set_platform(container_query_t query, uint32_t platform)
{
	(void)platform;
	container_log("container_query_operation_set_platform");
	if (query != NULL) {
		query->last_error = NULL;
	}
}

// A query never returns a container, so these have no container to describe; they answer "none".
const char* container_get_path(void* container)
{
	(void)container;
	container_log("container_get_path");
	return NULL;
}

char* container_copy_sandbox_token(void* container)
{
	(void)container;
	container_log("container_copy_sandbox_token");
	return NULL;
}
