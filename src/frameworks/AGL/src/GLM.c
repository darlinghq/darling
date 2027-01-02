/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#include <AGL/glm.h>
#include <limits.h>
#include <unistd.h>

static _Thread_local GLenum lastError;

// QUIRK: glm.h names these queries but does not specify their defaults. Darling's manager owns no allocations, so
// current memory is zero; its page geometry is the process's and its positive GLint address range is the capacity.
// Evidence: the public Mac OS X 10.4 glm.h selector/result types. Test: tests/src/agl_glm.c.
GLint glmGetInteger(GLenum param)
{
	long pageSize = sysconf(_SC_PAGESIZE);

	if (pageSize <= 0 || pageSize > INT_MAX)
		pageSize = 4096;
	switch (param)
	{
		case GLM_PAGE_SIZE:
			return (GLint) pageSize;
		case GLM_NUMBER_PAGES:
			return INT_MAX / (GLint) pageSize;
		case GLM_CURRENT_MEMORY:
			return 0;
		case GLM_MAXIMUM_MEMORY:
			return INT_MAX;
		default:
			lastError = GLM_INVALID_ENUM;
			return 0;
	}
}

GLenum glmGetError(void)
{
	GLenum error = lastError;

	lastError = GLM_NO_ERROR;
	return error;
}
