/*
 This file is part of Darling.

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling. If not, see <http://www.gnu.org/licenses/>.
*/

/* Linux host adapter for sudo-cli.sh, run by the sudo_cli CTest test.
 * Identity calls are inert. execvpe supplies host command lookup and execution;
 * this does not test Darling's guest identity semantics or its libc execvP.
 * Run standalone from the source root: sh tests/sudo-host.sh . cli
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

static int host_setuid(uid_t uid)
{
	(void)uid;
	return 0;
}

static int host_setgid(gid_t gid)
{
	(void)gid;
	return 0;
}

static int host_execvP(const char *file, const char *path, char *const argv[])
{
	extern char **environ;
	size_t count = 0, i;
	int saved_errno;
	char **child_environment;

	while (environ[count])
		count++;
	child_environment = calloc(count + 1, sizeof(*child_environment));
	if (!child_environment)
		return -1;
	for (i = 0; i < count; i++)
	{
		child_environment[i] = strdup(environ[i]);
		if (!child_environment[i])
		{
			while (i)
				free(child_environment[--i]);
			free(child_environment);
			errno = ENOMEM;
			return -1;
		}
	}

	/* execvpe searches the process PATH but passes envp to the child.
	 * Snapshot assignments first so changing the lookup PATH cannot change
	 * the environment observed by the command. */
	if (setenv("PATH", path, 1) == 0)
		execvpe(file, argv, child_environment);
	saved_errno = errno;
	for (i = 0; i < count; i++)
		free(child_environment[i]);
	free(child_environment);
	errno = saved_errno;
	return -1;
}

#define setuid host_setuid
#define setgid host_setgid
#define execvP host_execvP
#include "../../src/tools/sudo.c"
