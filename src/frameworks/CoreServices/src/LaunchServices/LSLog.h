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

#ifndef _LS_LOG_H
#define _LS_LOG_H

/*
 * The error messages of LaunchServices: to the unified log (os_log), or to the system log (asl) where there is no
 * os_log (the ppc slice, for Mac OS X 10.4 and 10.5, whose logging API was asl). The format is a printf one.
 */
#ifndef DARLING_NO_OS_LOG
#include <os/log.h>
#define LS_LOG_ERROR(...) os_log_error(OS_LOG_DEFAULT, __VA_ARGS__)
#else
#include <asl.h>
#define LS_LOG_ERROR(...) asl_log(NULL, NULL, ASL_LEVEL_ERR, __VA_ARGS__)
#endif

#endif
