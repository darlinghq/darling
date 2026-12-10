#include "emu_dlsym32.h"
#include <stdlib.h>
#include <string.h>

static const struct emu_dlsym32_sig g_base_sigs[] = {
	{ "XInitThreads", "i:" }, { "abs", "i:i" }, { "access", "i:pi" }, { "acos", "d:d" }, { "acosf", "f:f" }, { "acosh", "d:d" }, { "acoshf", "f:f" }, { "asin", "d:d" }, { "asinf", "f:f" },
	{ "asinh", "d:d" }, { "asinhf", "f:f" }, { "atan", "d:d" }, { "atan2", "d:dd" }, { "atan2f", "f:ff" }, { "atanf", "f:f" }, { "atanh", "d:d" },
	{ "atanhf", "f:f" }, { "atof", "d:p" }, { "atoi", "i:p" }, { "atoll", "q:p" }, { "bcmp", "i:ppU" }, { "bzero", "v:pU" }, { "calloc", "p:UU" }, { "cbrt", "d:d" },
	{ "cbrtf", "f:f" }, { "ceil", "d:d" }, { "ceilf", "f:f" }, { "copysign", "d:dd" }, { "copysignf", "f:ff" }, { "cos", "d:d" }, { "cosf", "f:f" },
	{ "cosh", "d:d" }, { "coshf", "f:f" }, { "eglGetProcAddress", "P:p" }, { "erf", "d:d" }, { "erfc", "d:d" }, { "erfcf", "f:f" }, { "erff", "f:f" },
	{ "exp", "d:d" }, { "exp2", "d:d" }, { "exp2f", "f:f" }, { "expf", "f:f" }, { "expm1", "d:d" }, { "expm1f", "f:f" }, { "fabs", "d:d" },
	{ "fabsf", "f:f" }, { "fcntl", "i:iiU" }, { "fdim", "d:dd" }, { "fdimf", "f:ff" }, { "floor", "d:d" }, { "floorf", "f:f" }, { "fma", "d:ddd" }, { "fmaf", "f:fff" },
	{ "fmax", "d:dd" }, { "fmaxf", "f:ff" }, { "fmin", "d:dd" }, { "fminf", "f:ff" }, { "fmod", "d:dd" }, { "fmodf", "f:ff" }, { "free", "v:p" }, { "frexp", "d:dp" },
	{ "frexpf", "f:fp" }, { "glXGetProcAddress", "P:p" }, { "glXGetProcAddressARB", "P:p" }, { "hypot", "d:dd" }, { "hypotf", "f:ff" }, { "ilogb", "i:d" }, { "ilogbf", "i:f" },
	{ "ioctl", "i:iUp" }, { "isalnum", "i:i" }, { "isalpha", "i:i" }, { "isascii", "i:i" }, { "isblank", "i:i" }, { "iscntrl", "i:i" }, { "isdigit", "i:i" }, { "isgraph", "i:i" },
	{ "islower", "i:i" }, { "isprint", "i:i" }, { "ispunct", "i:i" }, { "isspace", "i:i" }, { "isupper", "i:i" }, { "isxdigit", "i:i" }, { "j0", "d:d" },
	{ "j0f", "f:f" }, { "j1", "d:d" }, { "j1f", "f:f" }, { "jn", "d:id" }, { "jnf", "f:if" }, { "ldexp", "d:di" }, { "ldexpf", "f:fi" },
	{ "lgamma", "d:d" }, { "lgamma_r", "d:dp" }, { "lgammaf", "f:f" }, { "lgammaf_r", "f:fp" }, { "llabs", "q:q" }, { "llrint", "q:d" }, { "llrintf", "q:f" },
	{ "llround", "q:d" }, { "llroundf", "q:f" }, { "log", "d:d" }, { "log10", "d:d" }, { "log10f", "f:f" }, { "log1p", "d:d" }, { "log1pf", "f:f" },
	{ "log2", "d:d" }, { "log2f", "f:f" }, { "logb", "d:d" }, { "logbf", "f:f" }, { "logf", "f:f" }, { "lrint", "L:d" }, { "lrintf", "L:f" },
	{ "lround", "L:d" }, { "lroundf", "L:f" }, { "malloc", "p:U" }, { "memchr", "p:piU" }, { "memcmp", "i:ppU" }, { "memcpy", "p:ppU" }, { "memfd_create", "i:pu" }, { "memmem", "p:pUpU" }, { "memmove", "p:ppU" },
	{ "memrchr", "p:piU" }, { "memset", "p:piU" }, { "modf", "d:dp" }, { "modff", "f:fp" }, { "nearbyint", "d:d" }, { "nearbyintf", "f:f" }, { "nextafter", "d:dd" },
	{ "nextafterf", "f:ff" }, { "open", "i:piu" }, { "pow", "d:dd" }, { "powf", "f:ff" }, { "realloc", "p:pU" }, { "remainder", "d:dd" }, { "remainderf", "f:ff" }, { "remquo", "d:ddp" }, { "remquof", "f:ffp" },
	{ "rint", "d:d" }, { "rintf", "f:f" }, { "round", "d:d" }, { "roundf", "f:f" }, { "scalbln", "d:dL" }, { "scalblnf", "f:fL" }, { "scalbn", "d:di" },
	{ "scalbnf", "f:fi" }, { "setenv", "i:ppi" }, { "setlocale", "S:ip" }, { "sin", "d:d" }, { "sincos", "v:dpp" }, { "sincosf", "v:fpp" }, { "sinf", "f:f" }, { "sinh", "d:d" }, { "sinhf", "f:f" },
	{ "sqrt", "d:d" }, { "sqrtf", "f:f" }, { "strcasecmp", "i:pp" }, { "strcasestr", "p:pp" }, { "strcat", "p:pp" }, { "strchr", "p:pi" }, { "strchrnul", "p:pi" },
	{ "strcmp", "i:pp" }, { "strcpy", "p:pp" }, { "strcspn", "U:pp" }, { "strlen", "U:p" }, { "strncasecmp", "i:ppU" }, { "strncat", "p:ppU" }, { "strncmp", "i:ppU" },
	{ "strncpy", "p:ppU" }, { "strnlen", "U:pU" }, { "strpbrk", "p:pp" }, { "strrchr", "p:pi" }, { "strspn", "U:pp" }, { "strstr", "p:pp" }, { "tan", "d:d" },
	{ "tanf", "f:f" }, { "tanh", "d:d" }, { "tanhf", "f:f" }, { "tgamma", "d:d" }, { "tgammaf", "f:f" }, { "tolower", "i:i" }, { "toupper", "i:i" },
	{ "trunc", "d:d" }, { "truncf", "f:f" }, { "unsetenv", "i:p" }, { "y0", "d:d" }, { "y0f", "f:f" }, { "y1", "d:d" }, { "y1f", "f:f" }, { "yn", "d:id" },
	{ "ynf", "f:if" },
};

static int cmp_sig(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_dlsym32_sig*)elem)->name);
}

__attribute__((weak)) const char* emu_dlsym32_gl_lookup_sig(const char* name) { (void)name; return NULL; }
__attribute__((weak)) const struct emu_dlsym32_thunk* emu_dlsym32_gl_thunk_find(const char* name) { (void)name; return NULL; }
__attribute__((weak)) const struct emu_dlsym32_thunk* emu_dlsym32_gl_be_thunk_find(const char* name) { (void)name; return NULL; }
__attribute__((weak)) const struct emu_dlsym32_thunk* emu_dlsym32_gl_map_thunk_find(const char* name) { (void)name; return NULL; }

const struct emu_dlsym32_sig* emu_dlsym32_base_sigs(size_t* count)
{
	if (count) *count = sizeof(g_base_sigs) / sizeof(g_base_sigs[0]);
	return g_base_sigs;
}

const char* emu_dlsym32_lookup_sig(const char* name)
{
	if (!name || !name[0]) return NULL;
	const struct emu_dlsym32_sig* hit = bsearch(
		name, g_base_sigs, sizeof(g_base_sigs) / sizeof(g_base_sigs[0]), sizeof(g_base_sigs[0]), cmp_sig);
	return hit ? hit->sig : emu_dlsym32_gl_lookup_sig(name);
}
