/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "emu_external.h"
#include <stdio.h>
#include <string.h>

// Mach-O cputypes (<mach/machine.h>), spelled out so that this file also builds for host-side tests
#define EXT_CPU_ARCH_ABI64 0x01000000u
#define EXT_CPU_TYPE_X86 7u
#define EXT_CPU_TYPE_ARM 12u
#define EXT_CPU_TYPE_POWERPC 18u

static const struct
{
	uint32_t cputype;
	const char* name;
} arch_names[] = {
	{ EXT_CPU_TYPE_X86 | EXT_CPU_ARCH_ABI64, "X86_64" },
	{ EXT_CPU_TYPE_X86, "I386" },
	{ EXT_CPU_TYPE_ARM | EXT_CPU_ARCH_ABI64, "ARM64" },
	{ EXT_CPU_TYPE_ARM, "ARM" },
	{ EXT_CPU_TYPE_POWERPC | EXT_CPU_ARCH_ABI64, "PPC64" },
	{ EXT_CPU_TYPE_POWERPC, "PPC" },
};

const uint32_t emu_external_arch_order[] = {
	EXT_CPU_TYPE_X86 | EXT_CPU_ARCH_ABI64,
	EXT_CPU_TYPE_ARM | EXT_CPU_ARCH_ABI64,
	EXT_CPU_TYPE_POWERPC | EXT_CPU_ARCH_ABI64,
	EXT_CPU_TYPE_X86,
	EXT_CPU_TYPE_ARM,
	EXT_CPU_TYPE_POWERPC,
	0
};

const char* emu_external_arch_name(uint32_t cputype)
{
	for (size_t i = 0; i < sizeof(arch_names) / sizeof(arch_names[0]); i++)
	{
		if (arch_names[i].cputype == cputype)
			return arch_names[i].name;
	}
	return NULL;
}

uint32_t emu_external_arch_cputype(const char* name)
{
	if (name == NULL)
		return 0;
	for (size_t i = 0; i < sizeof(arch_names) / sizeof(arch_names[0]); i++)
	{
		if (strcmp(arch_names[i].name, name) == 0)
			return arch_names[i].cputype;
	}
	return 0;
}

static const char* env_value(emu_external_getenv_fn get, const char* arch, const char* suffix,
		char* name, size_t name_size)
{
	int n = snprintf(name, name_size, EMU_EXTERNAL_ENV_PREFIX "%s%s", arch, suffix);
	if (n < 0 || (size_t) n >= name_size)
		return NULL;
	return get(name);
}

static bool copy_string(char* out, size_t out_size, const char* in)
{
	size_t len = strlen(in);
	if (len >= out_size)
		return false;
	memcpy(out, in, len + 1);
	return true;
}

static bool is_blank(char c)
{
	return c == ' ' || c == '\t';
}

bool emu_external_is_set(uint32_t cputype, emu_external_getenv_fn get)
{
	const char* arch = emu_external_arch_name(cputype);
	char name[64];
	const char* command;

	if (arch == NULL)
		return false;
	command = env_value(get, arch, "", name, sizeof(name));
	if (command == NULL)
		return false;
	while (is_blank(*command))
		command++;
	return *command != '\0';
}

enum emu_external_config_result emu_external_config_get(uint32_t cputype, emu_external_getenv_fn get,
		const char* default_loader, struct emu_external_config* out, char* error, size_t error_size)
{
	const char* arch = emu_external_arch_name(cputype);
	char name[64];
	const char* command;
	const char* loader;
	const char* replace;

	if (error_size > 0)
		error[0] = '\0';
	out->replace_native = false;
	if (arch == NULL)
		return EMU_EXTERNAL_NOT_CONFIGURED;

	// read first, so that the caller can tell whether an invalid configuration matters at all
	replace = env_value(get, arch, "_REPLACE_NATIVE", name, sizeof(name));
	out->replace_native = replace != NULL && strcmp(replace, "1") == 0;

	command = env_value(get, arch, "", name, sizeof(name));
	if (command == NULL)
		return EMU_EXTERNAL_NOT_CONFIGURED;
	while (is_blank(*command))
		command++;
	if (*command == '\0')
		return EMU_EXTERNAL_NOT_CONFIGURED;

	// execv() does not search PATH, and mldr's PATH is the guest's anyway
	if (command[0] != '/')
	{
		snprintf(error, error_size, "%s must start with the absolute path of the emulator", name);
		return EMU_EXTERNAL_INVALID;
	}
	if (!copy_string(out->command, sizeof(out->command), command))
	{
		snprintf(error, error_size, "%s is too long", name);
		return EMU_EXTERNAL_INVALID;
	}

	loader = env_value(get, arch, "_LOADER", name, sizeof(name));
	if (loader == NULL || loader[0] == '\0')
		loader = default_loader;
	if (loader == NULL || loader[0] == '\0')
	{
		snprintf(error, error_size, "%s is not set: there is no default Darling loader for %s guests", name, arch);
		return EMU_EXTERNAL_INVALID;
	}
	if (loader[0] != '/')
	{
		snprintf(error, error_size, "%s must be an absolute path", name);
		return EMU_EXTERNAL_INVALID;
	}
	if (!copy_string(out->loader, sizeof(out->loader), loader))
	{
		snprintf(error, error_size, "%s is too long", name);
		return EMU_EXTERNAL_INVALID;
	}

	return EMU_EXTERNAL_CONFIGURED;
}

bool emu_external_default_loader(const char* self, uint32_t self_cputype, uint32_t cputype, char* out,
		size_t out_size)
{
	if (out_size == 0)
		return false;
	out[0] = '\0';
	if (self == NULL || self[0] == '\0')
		return false;

	if (cputype == self_cputype)
		return copy_string(out, out_size, self);

	// mldr32 is installed next to a 64-bit mldr, under the same name with "32" appended
	if (cputype == EXT_CPU_TYPE_X86 && (self_cputype & EXT_CPU_ARCH_ABI64))
	{
		size_t len = strlen(self);
		if (len + 3 > out_size)
			return false;
		memcpy(out, self, len);
		memcpy(out + len, "32", 3);
		return true;
	}
	return false;
}

bool emu_external_wanted(bool native, bool in_process, bool configured, bool replace_native, bool under_emulator)
{
	if (under_emulator || !configured || in_process)
		return false;
	if (native)
		return replace_native;
	return true;
}

int emu_external_argv(struct emu_external_config* config, int argc, char* const* argv, char** out,
		size_t out_size)
{
	size_t n = 0;
	char* p = config->command;

	while (*p != '\0')
	{
		while (is_blank(*p))
			*p++ = '\0';
		if (*p == '\0')
			break;
		if (n >= EMU_EXTERNAL_MAX_WORDS || n + 1 >= out_size)
			return -1;
		out[n++] = p;
		while (*p != '\0' && !is_blank(*p))
			p++;
	}
	if (n == 0)
		return -1;

	// the loader, the program's arguments (from argv[1]: argv[0] is mldr's own), and the NULL
	if (argc < 1 || n + 1 + (size_t) (argc - 1) + 1 > out_size)
		return -1;
	out[n++] = config->loader;
	for (int i = 1; i < argc; i++)
		out[n++] = argv[i];
	out[n] = NULL;
	return (int) n;
}
