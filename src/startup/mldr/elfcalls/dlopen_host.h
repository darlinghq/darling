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

#ifndef _MLDR_DLOPEN_HOST_H_
#define _MLDR_DLOPEN_HOST_H_

#ifdef __cplusplus
extern "C" {
#endif

// dlopen(name, RTLD_LAZY) for the host libraries that the wrappers of src/native load by their soname.
//
// A library that Darling builds for its own use (the name starts with "libdarling-": libdarling-m68k.so) is installed in
// libexec/darling/lib, next to mldr's other libraries. The host's dlopen does not search there: the build sets
// CMAKE_SKIP_RPATH and LD_LIBRARY_PATH is stripped from the guest's environment. So when dlopen of such a name, which has
// no directory, fails, it is tried at <mldr's directory>/../lib/<name> and <mldr's directory>/../../../lib/<name> (mldr
// is both <prefix>/libexec/darling/bin/mldr and <prefix>/libexec/darling/usr/libexec/darling/mldr), if the file is there,
// as emu/ppc/emu_ppc.c does for libdarling-ppc.so. Any other name, and any other failure, keeps the host's own result
// and dlerror().
void* dlopen_host(const char* name);

// The same, with the directory of the executable given (for tests)
void* dlopen_host_from(const char* name, const char* exe_dir);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_DLOPEN_HOST_H_
