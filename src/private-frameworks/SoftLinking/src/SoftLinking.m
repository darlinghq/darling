/*
	SoftLinking.private

	Apple's private framework behind the "softlink" interposition used by system
	frameworks that resolve optional symbols in another library without binding
	hard against it. Six of the local apps link it, and they bind two symbols:
	sl_dlopen and TSUSoftLinkingGetFrameworkFunction.

	_sl_dlopen(paths, &errorMessage) loads the first loadable library out of a
	NULL-terminated list of candidate paths. On failure it returns NULL and stores a
	malloc'd message in *errorMessage (optional, may be NULL) that the caller frees;
	soft-link wrappers typically abort with that message. An empty or NULL list is a
	failure with its own message. The prototype is inferred from Darling's runtime
	trace (arg 1 is not a C string, arg 2 is a stack out-pointer) and from the shape
	of public callers such as pookjw/MySwiftUI Safari.m; no Apple binary was read.

	TSUSoftLinkingGetFrameworkFunction returns a symbol out of a framework that has
	been softlinked, or NULL when that framework is not present. Nothing is
	softlinked here, so it reports NULL for everything, which is the honest answer
	and the one a caller is required to handle.
*/

#include <SoftLinking/SoftLinking.h>
#include <dlfcn.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static void sl_report(char** errorMessage, const char* text)
{
	if (errorMessage != NULL)
	{
		*errorMessage = (text != NULL) ? strdup(text) : NULL;
	}
}

void* _sl_dlopen(const char* const paths[], char** errorMessage)
{
	const char* failure = "no candidate paths";
	size_t i;

	sl_report(errorMessage, NULL);

	for (i = 0; paths != NULL && paths[i] != NULL; i++)
	{
		void* handle = dlopen(paths[i], RTLD_LAZY);

		if (handle != NULL)
		{
			return handle;
		}

		const char* reason = dlerror();
		failure = (reason != NULL) ? reason : "dlopen failed";
	}

	sl_report(errorMessage, failure);
	return NULL;
}

void* TSUSoftLinkingGetFrameworkFunction(const char* framework, const char* function)
{
	void* handle;

	/* No framework is softlinked on this system, so there is no handle to resolve
	   out of. NULL is the documented answer for an absent framework. */
	(void)framework;
	(void)function;
	handle = NULL;

	return handle;
}
