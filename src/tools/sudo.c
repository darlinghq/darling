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
#include <paths.h>

struct sudo_command
{
	unsigned int uid, gid;
	int list_mode;
	char **argv;
	char **assignments;
};

static int parse_arguments(int, char**, char**, struct sudo_command*);
static int usage(void);

static int parse_id(const char *value, unsigned int *id)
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

static int apply_environment(char **assignments)
{
	for (; *assignments; assignments++)
	{
		char *equals = strchr(*assignments, '=');
		int result;

		*equals = '\0';
		result = setenv(*assignments, equals + 1, 1);
		*equals = '=';
		if (result != 0)
		{
			perror("Setting sudo environment failed");
			return 1;
		}
	}
	return 0;
}

static int list_command(const char *program, char **argv, char *path_orig)
{
	char *path = path_orig, *fullpath = NULL;
	int i, len;

	if (!argv[0])
	{
		printf("List mode without command not supported yet.\n");
		return EXIT_SUCCESS;
	}

	/* Print full path to command, then args if present. */
	len = strlen(path_orig);
	for (i = 0; i < len; i++)
	{
		if (path_orig[i] == ':' || path_orig[i] == '\0')
		{
			path_orig[i] = '\0';
			fullpath = malloc(strlen(argv[0])+strlen(path)+2);
			strcpy(fullpath, path);
			fullpath[strlen(path)] = '/';
			strcpy(fullpath+strlen(path)+1, argv[0]);
			if (access(fullpath, X_OK) == 0)
				break;
			free(fullpath);
			fullpath = NULL;
			path = path_orig+i+1;
		}
	}
	if (!fullpath)
	{
		fprintf(stderr, "%s: %s: command not found\n", program, argv[0]);
		return EXIT_FAILURE;
	}
	printf("%s", fullpath);
	for (i = 1; argv[i]; i++)
	{
		printf(" %s", argv[i]);
	}
	putchar('\n');
	free(fullpath);
	return EXIT_SUCCESS;
}

static int run_sudo(const char *program, const struct sudo_command *command, char *path)
{
	if (!command->list_mode && apply_environment(command->assignments))
		return EXIT_FAILURE;

	setuid(command->uid);
	setgid(command->gid);

	if (command->list_mode)
		return list_command(program, command->argv, path);
	if (!command->argv[0])
		return EXIT_SUCCESS;

	/* Command assignments change the child environment, not lookup. */
	execvP(command->argv[0], path, command->argv);
	perror("Running sudo failed");
	return EXIT_FAILURE;
}

int main(int argc, char **argv)
{
	const char *inherited_path = getenv("PATH");
	char *path = strdup(inherited_path ? inherited_path : _PATH_DEFPATH);
	char **assignments = calloc(argc, sizeof(*assignments));
	struct sudo_command command;
	int status = EXIT_FAILURE;

	if (!path || !assignments)
		perror("Preparing sudo environment failed");
	else if (!parse_arguments(argc, argv, assignments, &command))
		status = run_sudo(argv[0], &command, path);

	free(assignments);
	free(path);
	return status;
}

/* The result borrows argv and the caller's argc-sized assignment buffer.
 * Parsing does not change the arguments, environment, or process identity.
 * The assignment buffer is scratch until parsing succeeds; only a successful
 * parse publishes the result. */
static int parse_arguments(int argc, char **argv, char **assignments, struct sudo_command *command)
{
	struct sudo_command parsed = {0};
	unsigned int env_vars = 0;
	int firstarg;

	for (firstarg = 1; firstarg < argc; firstarg++)
	{
		if (!strcmp(argv[firstarg], "-g") || !strcmp(argv[firstarg], "-u"))
		{
			const char *option = argv[firstarg];
			unsigned int *id = option[1] == 'u' ? &parsed.uid : &parsed.gid;

			if (++firstarg == argc || parse_id(argv[firstarg], id))
			{
				fprintf(stderr, "%s requires a numeric ID\n", option);
				return 1;
			}
		}
		else if (!strcmp(argv[firstarg], "-A"))
		{
		}
		else if (!strcmp(argv[firstarg], "-n"))
		{
		}
		else if (!strcmp(argv[firstarg], "-v"))
		{
		}
		else if(!strcmp(argv[firstarg], "--"))
		{
			firstarg++;
			break;
		}
		else if(!strcmp(argv[firstarg], "-k"))
		{
		}
		else if(!strcmp(argv[firstarg], "--help"))
		{
			return usage();
		}
		else if (!strcmp(argv[firstarg], "-l"))
		{
			parsed.list_mode = 1;
		}
		else
		{
			char *equals = strchr(argv[firstarg], '=');
			char *slash = strchr(argv[firstarg], '/');

			/* An '=' in a command path is part of the command. */
			if (argv[firstarg][0] == '-' || !equals || (slash && slash < equals))
				break;

			if (equals == argv[firstarg])
			{
				fprintf(stderr, "Environment assignment requires a name\n");
				return 1;
			}
			assignments[env_vars++] = argv[firstarg];
		}
	}
	if (env_vars && firstarg == argc)
		return usage();
	assignments[env_vars] = NULL;
	parsed.assignments = assignments;
	parsed.argv = &argv[firstarg];
	*command = parsed;
	return 0;
}

static int usage(void)
{
	fprintf(stderr, "This is a fake 'sudo' implementation, intended for use in Darling.\n"
				"Processes will think they are run as UID/GID 0, but they are still run as your original UID/GID.\n"
				"One purpose of this program is to convince some tools that they can write into '/'.\n"
				"Another is to enable you to talk to certain system daemons.\n"
				"\nUsage:\n"
				"  sudo [-g GID] [-u UID] [-k] [NAME=value ...] [--] COMMAND [ARG ...]\n");
	return 1;
}
