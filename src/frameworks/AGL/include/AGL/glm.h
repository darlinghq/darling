/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#ifndef _AGL_GLM_H_
#define _AGL_GLM_H_

#include <OpenGL/gl.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GLM_VERSION_2_0 1

enum {
	GLM_PAGE_SIZE = 0x0001,
	GLM_NUMBER_PAGES = 0x0002,
	GLM_CURRENT_MEMORY = 0x0003,
	GLM_MAXIMUM_MEMORY = 0x0004
};

enum {
	GLM_NO_ERROR = 0,
	GLM_INVALID_ENUM = 0x0001,
	GLM_INVALID_VALUE = 0x0002,
	GLM_INVALID_OPERATION = 0x0003,
	GLM_OUT_OF_MEMORY = 0x0004
};

GLint glmGetInteger(GLenum param);
GLenum glmGetError(void);

#ifdef __cplusplus
}
#endif

#endif
