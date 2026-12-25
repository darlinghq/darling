/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <paths.h>
#include <pwd.h>
#include <grp.h>

struct sudo_request
{
	unsigned int target_uid;
	unsigned int target_gid;
	int list_mode;
	char **command_argv;
	char **env_assignments;
};

static int parse_arguments(int argc, char **argv, char **env_assignments,
	struct sudo_request *request);
static int print_usage(void);

static int parse_numeric_id(const char *value, unsigned int *id)
{
	char *end;
	unsigned long number;

	if (*value < '0' || *value > '9')
		return 1;
	errno = 0;
	number = strtoul(value, &end, 10);
	if (errno == ERANGE || *end != '\0' || number > UINT_MAX)
		return 1;
	*id = (unsigned int)number;
	return 0;
}

/* sudo(8) names the target user or group by name, or by numeric ID after '#'.
 * A bare number is accepted as an ID too, as Darling's sudo always did. */
static int parse_account(const char *value, int is_user, unsigned int *id)
{
	if (value[0] == '#')
		return parse_numeric_id(value + 1, id);
	if (!parse_numeric_id(value, id))
		return 0;
	if (!value[0])
		return 1;
	if (is_user)
	{
		struct passwd *user = getpwnam(value);
		if (!user)
			return 1;
		*id = user->pw_uid;
	}
	else
	{
		struct group *group = getgrnam(value);
		if (!group)
			return 1;
		*id = group->gr_gid;
	}
	return 0;
}

static int apply_env_assignments(char **env_assignments)
{
	for (; *env_assignments; env_assignments++)
	{
		char *equals = strchr(*env_assignments, '=');
		int result;

		*equals = '\0';
		result = setenv(*env_assignments, equals + 1, 1);
		*equals = '=';
		if (result != 0)
		{
			perror("Setting sudo environment failed");
			return 1;
		}
	}
	return 0;
}

static int is_executable_file(const char *path)
{
	struct stat status;

	/* Directories can pass access(X_OK), but cannot be listed as commands. */
	return stat(path, &status) == 0 && S_ISREG(status.st_mode) &&
		access(path, X_OK) == 0;
}

/*
 * Find an accessible command path for listing. PATH component handling
 * follows Darling libc's execvPe().
 *
 * TODO: Move PATH iteration and candidate construction into a shared Darling
 * libc component used by execvPe() and sudo -l. Keep access checks here and
 * execution/error handling in execvPe().
 * Reference:
 * https://github.com/darlinghq/darling-Libc/blob/9f761b94f48513692bb0dd7c30b948ceb7bd6843/gen/FreeBSD/exec.c
 *
 * Returns 0 when resolved, 1 when not found, and -1 on allocation failure.
 */
static int find_command_path(const char *command, const char *lookup_path,
	char *resolved_path, size_t resolved_path_size)
{
	char *path_copy, *path_entry, *directory;
	size_t command_len;

	if (!command[0])
		return 1;

	command_len = strlen(command);
	if (strchr(command, '/'))
	{
		if (command_len >= resolved_path_size)
			return 1;
		memcpy(resolved_path, command, command_len + 1);
		return is_executable_file(resolved_path) ? 0 : 1;
	}

	path_copy = strdup(lookup_path);
	if (!path_copy)
		return -1;

	path_entry = path_copy;
	while ((directory = strsep(&path_entry, ":")) != NULL)
	{
		size_t directory_len, prefix_len;
		int add_slash;

		/* Match execvPe(): an empty component means the current directory. */
		if (!directory[0])
			directory = ".";
		directory_len = strlen(directory);
		add_slash = directory[directory_len - 1] != '/';

		if (directory_len >= resolved_path_size ||
			(add_slash && directory_len == resolved_path_size - 1))
			continue;
		prefix_len = directory_len + add_slash;
		if (command_len >= resolved_path_size - prefix_len)
			continue;

		memcpy(resolved_path, directory, directory_len);
		if (add_slash)
			resolved_path[directory_len] = '/';
		memcpy(resolved_path + prefix_len, command, command_len + 1);

		if (is_executable_file(resolved_path))
		{
			free(path_copy);
			return 0;
		}
	}

	free(path_copy);
	return 1;
}

static int print_command_listing(const char *program_name, char **command_argv,
	const char *lookup_path)
{
	char command_path[MAXPATHLEN];
	int result, i;

	if (!command_argv[0])
	{
		printf("List mode without command not supported yet.\n");
		return EXIT_SUCCESS;
	}

	/* Resolve the command without modifying the saved lookup PATH. */
	result = find_command_path(command_argv[0], lookup_path,
		command_path, sizeof(command_path));
	if (result < 0)
	{
		perror("Resolving sudo command failed");
		return EXIT_FAILURE;
	}
	if (result > 0)
	{
		fprintf(stderr, "%s: %s: command not found\n", program_name, command_argv[0]);
		return EXIT_FAILURE;
	}

	printf("%s", command_path);
	for (i = 1; command_argv[i]; i++)
		printf(" %s", command_argv[i]);
	putchar('\n');
	return EXIT_SUCCESS;
}

static int execute_sudo_request(const char *program_name,
	const struct sudo_request *request, char *lookup_path)
{
	if (!request->list_mode && apply_env_assignments(request->env_assignments))
		return EXIT_FAILURE;

	setuid(request->target_uid);
	setgid(request->target_gid);

	if (request->list_mode)
		return print_command_listing(program_name, request->command_argv, lookup_path);
	if (!request->command_argv[0])
		return EXIT_SUCCESS;

	/* Command assignments change the child environment, not lookup. */
	execvP(request->command_argv[0], lookup_path, request->command_argv);
	perror("Running sudo failed");
	return EXIT_FAILURE;
}

int main(int argc, char **argv)
{
	const char *inherited_path = getenv("PATH");
	char *lookup_path = strdup(inherited_path ? inherited_path : _PATH_DEFPATH);
	char **env_assignments = calloc(argc, sizeof(*env_assignments));
	struct sudo_request request;
	int status = EXIT_FAILURE;

	if (!lookup_path || !env_assignments)
		perror("Preparing sudo environment failed");
	else if (!parse_arguments(argc, argv, env_assignments, &request))
		status = execute_sudo_request(argv[0], &request, lookup_path);

	free(env_assignments);
	free(lookup_path);
	return status;
}

/* The request borrows argv and the caller's argc-sized env_assignments buffer.
 * Parsing does not change the arguments, environment, or process identity.
 * The assignment buffer is scratch until parsing succeeds; only a successful
 * parse writes the request. Errors and usage are printed to stderr. */
static int parse_arguments(int argc, char **argv, char **env_assignments,
	struct sudo_request *request)
{
	struct sudo_request parsed_request = {0};
	unsigned int assignment_count = 0;
	int uid_given = 0, gid_given = 0;
	int argument_index;

	for (argument_index = 1; argument_index < argc; argument_index++)
	{
		if (!strcmp(argv[argument_index], "-g") || !strcmp(argv[argument_index], "-u"))
		{
			const char *option = argv[argument_index];
			unsigned int *id = option[1] == 'u'
				? &parsed_request.target_uid : &parsed_request.target_gid;

			if (++argument_index == argc ||
				parse_account(argv[argument_index], option[1] == 'u', id))
			{
				fprintf(stderr, "%s requires a known %s name or a numeric ID\n", option,
					option[1] == 'u' ? "user" : "group");
				return 1;
			}
			if (option[1] == 'u')
				uid_given = 1;
			else
				gid_given = 1;
		}
		else if (!strcmp(argv[argument_index], "-A"))
		{
		}
		else if (!strcmp(argv[argument_index], "-n"))
		{
		}
		else if (!strcmp(argv[argument_index], "-v"))
		{
		}
		/* Darling's sudo already hands the caller's environment to the
		 * command, so asking to preserve all of it, or the named
		 * variables, changes nothing. The documented forms are accepted. */
		else if (!strcmp(argv[argument_index], "-E") ||
			!strcmp(argv[argument_index], "--preserve-env") ||
			!strncmp(argv[argument_index], "--preserve-env=", 15))
		{
		}
		else if (!strcmp(argv[argument_index], "--"))
		{
			argument_index++;
			break;
		}
		else if (!strcmp(argv[argument_index], "-k"))
		{
		}
		else if (!strcmp(argv[argument_index], "--help"))
		{
			return print_usage();
		}
		else if (!strcmp(argv[argument_index], "-l"))
		{
			parsed_request.list_mode = 1;
		}
		else
		{
			char *equals = strchr(argv[argument_index], '=');
			char *slash = strchr(argv[argument_index], '/');

			/* An '=' in a command path is part of the command. */
			if (argv[argument_index][0] == '-' || !equals || (slash && slash < equals))
				break;

			if (equals == argv[argument_index])
			{
				fprintf(stderr, "Environment assignment requires a name\n");
				return 1;
			}
			env_assignments[assignment_count++] = argv[argument_index];
		}
	}
	if (assignment_count && argument_index == argc)
		return print_usage();
	env_assignments[assignment_count] = NULL;
	/* Without -g the command runs with the target user's primary group. */
	if (uid_given && !gid_given)
	{
		struct passwd *user = getpwuid(parsed_request.target_uid);
		if (user)
			parsed_request.target_gid = user->pw_gid;
	}
	parsed_request.env_assignments = env_assignments;
	parsed_request.command_argv = &argv[argument_index];
	*request = parsed_request;
	return 0;
}

static int print_usage(void)
{
	fprintf(stderr, "This is a fake 'sudo' implementation, intended for use in Darling.\n"
				"Processes will think they are run as UID/GID 0, but they are still run as your original UID/GID.\n"
				"One purpose of this program is to convince some tools that they can write into '/'.\n"
				"Another is to enable you to talk to certain system daemons.\n"
				"\nUsage:\n"
				"  sudo [-g group|#GID] [-u user|#UID] [-k] [NAME=value ...] [--] COMMAND [ARG ...]\n");
	return 1;
}
