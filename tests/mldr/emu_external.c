// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the external emulator backend's configuration (emu/emu_external.c): architecture names,
// the DARLING_EMULATOR_<ARCH> variables, the default loader, the selection rule and the emulator's arguments.
#include <stdio.h>
#include <string.h>
#include "emu/emu_external.h"

#define X86 7u
#define X86_64 0x01000007u
#define ARM 12u
#define ARM64 0x0100000cu
#define PPC 18u
#define PPC64 0x01000012u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// a fake environment for emu_external_config_get()
static const char* const* fake_env;
static const char* fake_getenv(const char* name)
{
	size_t len = strlen(name);
	for (const char* const* e = fake_env; e != NULL && *e != NULL; e++)
	{
		if (strncmp(*e, name, len) == 0 && (*e)[len] == '=')
			return *e + len + 1;
	}
	return NULL;
}

static enum emu_external_config_result config(const char* const* env, uint32_t cputype, const char* def,
		struct emu_external_config* out, char* err, size_t errlen)
{
	fake_env = env;
	memset(out, 0x55, sizeof(*out));
	return emu_external_config_get(cputype, fake_getenv, def, out, err, errlen);
}

int main(void)
{
	struct emu_external_config c;
	char err[256];
	char path[64];

	// names, both ways
	check(!strcmp(emu_external_arch_name(X86), "I386") && !strcmp(emu_external_arch_name(X86_64), "X86_64") &&
			!strcmp(emu_external_arch_name(ARM64), "ARM64") && !strcmp(emu_external_arch_name(ARM), "ARM") &&
			!strcmp(emu_external_arch_name(PPC), "PPC") && !strcmp(emu_external_arch_name(PPC64), "PPC64"),
			"configuration names of the guest architectures");
	check(emu_external_arch_name(0x0100000du) == NULL && emu_external_arch_name(0) == NULL,
			"no name for an unknown cputype");
	check(emu_external_arch_cputype("I386") == X86 && emu_external_arch_cputype("PPC") == PPC &&
			emu_external_arch_cputype("X86_64") == X86_64 && emu_external_arch_cputype("i386") == 0 &&
			emu_external_arch_cputype("") == 0 && emu_external_arch_cputype(NULL) == 0,
			"cputype of a name (exact, upper case)");
	{
		size_t n = 0, pos64 = 99, pos32 = 99;
		for (; emu_external_arch_order[n] != 0; n++)
		{
			if (emu_external_arch_order[n] == ARM64)
				pos64 = n;
			if (emu_external_arch_order[n] == X86)
				pos32 = n;
		}
		check(n == 6 && pos64 < pos32, "universal-file search order: six architectures, 64-bit first");
	}

	// the cheap check
	{
		const char* env[] = { "DARLING_EMULATOR_I386=/e", "DARLING_EMULATOR_PPC= \t", "DARLING_EMULATOR_ARM64_LOADER=/l", NULL };
		fake_env = env;
		check(emu_external_is_set(X86, fake_getenv) && !emu_external_is_set(PPC, fake_getenv) &&
				!emu_external_is_set(ARM64, fake_getenv) && !emu_external_is_set(X86_64, fake_getenv) &&
				!emu_external_is_set(0x0100000du, fake_getenv),
				"is-set: only a non-blank DARLING_EMULATOR_<ARCH> counts");
	}

	// configuration
	{
		const char* env[] = { NULL };
		check(config(env, X86, "/x/loader32", &c, err, sizeof err) == EMU_EXTERNAL_NOT_CONFIGURED && err[0] == '\0',
				"nothing set: not configured");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_I386=  ", NULL };
		check(config(env, X86, "/x/loader32", &c, err, sizeof err) == EMU_EXTERNAL_NOT_CONFIGURED,
				"blank value: not configured");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_I386=/usr/bin/qemu-i386 -L /i386", NULL };
		check(config(env, X86, "/x/loader32", &c, err, sizeof err) == EMU_EXTERNAL_CONFIGURED &&
				!strcmp(c.command, "/usr/bin/qemu-i386 -L /i386") && !strcmp(c.loader, "/x/loader32") &&
				!c.replace_native, "emulator with arguments, default loader, host route kept");
		check(config(env, X86_64, "/x/mldr", &c, err, sizeof err) == EMU_EXTERNAL_NOT_CONFIGURED,
				"another architecture's variable does not apply");
		check(config(env, 0x0100000du, "/x/mldr", &c, err, sizeof err) == EMU_EXTERNAL_NOT_CONFIGURED,
				"an unknown cputype is never configured");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_PPC=/opt/emu/qemu-ppc", "DARLING_EMULATOR_PPC_LOADER=/opt/ppc/mldr",
			"DARLING_EMULATOR_PPC_REPLACE_NATIVE=1", NULL };
		check(config(env, PPC, NULL, &c, err, sizeof err) == EMU_EXTERNAL_CONFIGURED &&
				!strcmp(c.loader, "/opt/ppc/mldr") && c.replace_native, "loader and replace-native variables");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_I386=/e", "DARLING_EMULATOR_I386_REPLACE_NATIVE=yes", NULL };
		check(config(env, X86, "/x/loader32", &c, err, sizeof err) == EMU_EXTERNAL_CONFIGURED && !c.replace_native,
				"replace-native only for the value 1");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_ARM64=qemu-aarch64", NULL };
		check(config(env, ARM64, "/x/mldr", &c, err, sizeof err) == EMU_EXTERNAL_INVALID &&
				strstr(err, "DARLING_EMULATOR_ARM64") && strstr(err, "absolute"),
				"relative emulator path: invalid, the message names the variable");
		check(!c.replace_native, "invalid configuration without replace-native reports it unset");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_X86_64=emu", "DARLING_EMULATOR_X86_64_REPLACE_NATIVE=1", NULL };
		check(config(env, X86_64, "/x/mldr", &c, err, sizeof err) == EMU_EXTERNAL_INVALID && c.replace_native,
				"invalid configuration still reports replace-native (the caller decides whether it matters)");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_PPC=/usr/bin/qemu-ppc", NULL };
		check(config(env, PPC, "", &c, err, sizeof err) == EMU_EXTERNAL_INVALID &&
				strstr(err, "DARLING_EMULATOR_PPC_LOADER"), "no loader and no default: invalid, names the loader variable");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_PPC=/usr/bin/qemu-ppc", "DARLING_EMULATOR_PPC_LOADER=mldr", NULL };
		check(config(env, PPC, NULL, &c, err, sizeof err) == EMU_EXTERNAL_INVALID && strstr(err, "absolute"),
				"relative loader path: invalid");
	}
	{
		static char longv[EMU_EXTERNAL_PATH_MAX + 64];
		const char* env[] = { longv, NULL };
		int n = snprintf(longv, sizeof longv, "DARLING_EMULATOR_I386=/");
		memset(longv + n, 'a', sizeof longv - n - 1);
		longv[sizeof longv - 1] = '\0';
		check(config(env, X86, "/x/loader32", &c, err, sizeof err) == EMU_EXTERNAL_INVALID && strstr(err, "too long"),
				"overlong value: invalid, not truncated");
	}

	// default loader
	check(!emu_external_default_loader("/l/bin/mldr", X86_64, X86, path, sizeof path) && path[0] == '\0',
			"i386 guest on an x86_64 host: no default");
	check(!emu_external_default_loader("/l/bin/mldr", ARM64, X86, path, sizeof path) && path[0] == '\0',
			"i386 guest on an arm64 host: no default");
	check(emu_external_default_loader("/l/bin/mldr", X86_64, X86_64, path, sizeof path) && !strcmp(path, "/l/bin/mldr"),
			"the loader's own architecture: itself");
	check(emu_external_default_loader("/l/bin/mldr-i386", X86, X86, path, sizeof path) &&
			!strcmp(path, "/l/bin/mldr-i386"), "an i386 loader for i386: itself");
	check(!emu_external_default_loader("/l/bin/mldr", X86_64, ARM64, path, sizeof path) && path[0] == '\0',
			"arm64 guest on an x86_64 host: no default");
	check(!emu_external_default_loader("/l/bin/mldr", X86_64, PPC, path, sizeof path) && path[0] == '\0',
			"ppc guest: no default");
	check(!emu_external_default_loader("/l/bin/mldr-i386", X86, X86_64, path, sizeof path) && path[0] == '\0',
			"x86_64 guest next to an i386 loader: no default");
	check(!emu_external_default_loader("/a/very/long/path/to/mldr", X86_64, X86_64, path, 10) && path[0] == '\0',
			"default that does not fit: none");

	// selection: in-process wins, then the host's own route unless replaced, then the external backend
	check(!emu_external_wanted(false, true, true, true, false), "in-process backend wins over a configured emulator");
	check(emu_external_wanted(false, false, true, false, false), "not run here, configured: external");
	check(!emu_external_wanted(false, false, false, false, false), "not run here, not configured: the current error");
	check(!emu_external_wanted(true, false, true, false, false), "host runs it: host route kept by default");
	check(emu_external_wanted(true, false, true, true, false), "host runs it, replace-native: external");
	check(!emu_external_wanted(false, false, true, true, true), "under an external emulator: never handed on again");

	// the emulator's arguments
	{
		const char* env[] = { "DARLING_EMULATOR_I386=\t/usr/bin/qemu-i386  -L /i386\t-E X=1 ", NULL };
		char* argv[] = { "mldr!/host/App", "/App", "-x", "y z", NULL };
		char* out[16];
		int n;
		config(env, X86, "/x/loader32", &c, err, sizeof err);
		memset(out, 0xff, sizeof out);
		n = emu_external_argv(&c, 4, argv, out, 16);
		check(n == 9 && !strcmp(out[0], "/usr/bin/qemu-i386") && !strcmp(out[1], "-L") && !strcmp(out[2], "/i386") &&
				!strcmp(out[3], "-E") && !strcmp(out[4], "X=1") && !strcmp(out[5], "/x/loader32") &&
				!strcmp(out[6], "/App") && !strcmp(out[7], "-x") && !strcmp(out[8], "y z") && out[9] == NULL,
				"emulator words split on blanks, then the loader, then argv[1..]; mldr's argv[0] dropped");
	}
	{
		const char* env[] = { "DARLING_EMULATOR_I386=/e", NULL };
		char* argv[] = { "mldr!/host/App", NULL };
		char* out[4];
		config(env, X86, "/x/loader32", &c, err, sizeof err);
		check(emu_external_argv(&c, 1, argv, out, 4) == 2 && !strcmp(out[0], "/e") && !strcmp(out[1], "/x/loader32") &&
				out[2] == NULL, "only argv[0]: emulator and loader");
		config(env, X86, "/x/loader32", &c, err, sizeof err);
		check(emu_external_argv(&c, 1, argv, out, 2) == -1, "output too small: refused");
	}
	{
		static char many[EMU_EXTERNAL_MAX_WORDS * 3 + 32];
		const char* env[] = { many, NULL };
		char* argv[] = { "mldr", "/App", NULL };
		char* out[EMU_EXTERNAL_MAX_WORDS + 8];
		int n = snprintf(many, sizeof many, "DARLING_EMULATOR_I386=/e");
		for (int i = 0; i < EMU_EXTERNAL_MAX_WORDS; i++)
			n += snprintf(many + n, sizeof many - n, " a");
		config(env, X86, "/x/loader32", &c, err, sizeof err);
		check(emu_external_argv(&c, 2, argv, out, EMU_EXTERNAL_MAX_WORDS + 8) == -1, "too many emulator words: refused");
	}

	printf("%s\n", failures ? "FAILED" : "all passed");
	return failures != 0;
}
