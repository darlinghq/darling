#include "../src/external/cocotron/QuartzCore/GLStringExtensions.h"

int main(void) {
	if (!darlingGLExtensionNameMatches("GL_EXT_memory_object",
	                                  "GL_EXT_memory_object")) {
		return 1;
	}
	if (darlingGLExtensionNameMatches("GL_EXT_memory_object_fd",
	                                 "GL_EXT_memory_object")) {
		return 2;
	}
	if (darlingGLExtensionNameMatches("GL_EXT_memory_object",
	                                 "gl_ext_memory_object")) {
		return 3;
	}
	if (darlingGLExtensionNameMatches(NULL, "GL_EXT_memory_object") ||
	    darlingGLExtensionNameMatches("GL_EXT_memory_object", NULL) ||
	    darlingGLExtensionNameMatches("", "")) {
		return 4;
	}
	return 0;
}
