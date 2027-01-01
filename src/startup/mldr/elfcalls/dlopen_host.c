/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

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

#include "dlopen_host.h"

#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define OWN_PREFIX "libdarling-"

void* dlopen_host_from(const char* name, const char* exe_dir)
{
	void* handle = dlopen(name, RTLD_LAZY);
	if (handle != NULL || name == NULL)
		return handle;

#ifdef __ANDROID__
	/* Android APK native lib directories (lib/arm64/) only accept unversioned
	 * lib*.so filenames (e.g. libfontconfig.so, libfreetype.so, libpng.so).
	 * Strip Linux SONAME versions (".so.N") and trailing ABI digits
	 * (e.g. "libpng16.so.16" -> "libpng.so") when the exact name is absent. */
	if (strchr(name, '/') == NULL) {
		const char* so = strstr(name, ".so.");
		if (so != NULL) {
			size_t stem = (size_t)(so - name);
			char alt[PATH_MAX];
			if (stem + 4 < sizeof(alt)) {
				memcpy(alt, name, stem);
				memcpy(alt + stem, ".so", 4);
				handle = dlopen(alt, RTLD_LAZY);
				if (handle != NULL)
					return handle;
				if (exe_dir != NULL) {
					char path[PATH_MAX];
					int n = snprintf(path, sizeof(path), "%s/%s", exe_dir, alt);
					if (n >= 0 && n < (int)sizeof(path) && access(path, R_OK) == 0) {
						handle = dlopen(path, RTLD_LAZY);
						if (handle != NULL)
							return handle;
					}
				}
				size_t base = stem;
				while (base > 3 && alt[base - 1] >= '0' && alt[base - 1] <= '9')
					base--;
				if (base > 3 && alt[base - 1] == '-')
					base--;
				if (base < stem && base + 4 < sizeof(alt)) {
					memcpy(alt + base, ".so", 4);
					handle = dlopen(alt, RTLD_LAZY);
					if (handle != NULL)
						return handle;
					if (exe_dir != NULL) {
						char path[PATH_MAX];
						int n = snprintf(path, sizeof(path), "%s/%s", exe_dir, alt);
						if (n >= 0 && n < (int)sizeof(path) && access(path, R_OK) == 0) {
							handle = dlopen(path, RTLD_LAZY);
							if (handle != NULL)
								return handle;
						}
					}
				}
			}
		}
		if (exe_dir != NULL) {
			char path[PATH_MAX];
			int n = snprintf(path, sizeof(path), "%s/%s", exe_dir, name);
			if (n >= 0 && n < (int)sizeof(path) && access(path, R_OK) == 0) {
				handle = dlopen(path, RTLD_LAZY);
				if (handle != NULL)
					return handle;
			}
		}
	}
#endif

	if (strncmp(name, OWN_PREFIX, sizeof(OWN_PREFIX) - 1) != 0 ||
	    strchr(name, '/') != NULL || exe_dir == NULL)
		return NULL;

	static const char* const relative[] = { "/../lib/", "/../../../lib/" };
	for (size_t i = 0; i < sizeof(relative) / sizeof(relative[0]); i++) {
		char path[PATH_MAX];
		int n = snprintf(path, sizeof(path), "%s%s%s", exe_dir, relative[i], name);
		if (n >= 0 && n < (int)sizeof(path) && access(path, R_OK) == 0)
			return dlopen(path, RTLD_LAZY);
	}
	return NULL;
}

void* dlopen_host(const char* name)
{
	char self[PATH_MAX];
	ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
	char* slash;
	if (len <= 0)
		return dlopen_host_from(name, NULL);
	self[len] = '\0';
	slash = strrchr(self, '/');
	if (slash == NULL)
		return dlopen_host_from(name, NULL);
	*slash = '\0';
	return dlopen_host_from(name, self);
}
