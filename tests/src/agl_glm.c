/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The legacy OpenGL memory manager's integer queries and sticky error.
 */
#include <AGL/glm.h>
#include <limits.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %d: %s\n", __LINE__, #x); failures++; } } while (0)

int main(void)
{
	GLint page = glmGetInteger(GLM_PAGE_SIZE);

	CHECK(page > 0);
	CHECK(glmGetInteger(GLM_NUMBER_PAGES) == INT_MAX / page);
	CHECK(glmGetInteger(GLM_CURRENT_MEMORY) == 0);
	CHECK(glmGetInteger(GLM_MAXIMUM_MEMORY) == INT_MAX);
	CHECK(glmGetError() == GLM_NO_ERROR);
	CHECK(glmGetInteger(0xFFFF) == 0);
	CHECK(glmGetError() == GLM_INVALID_ENUM);
	CHECK(glmGetError() == GLM_NO_ERROR);
	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
