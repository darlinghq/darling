#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>

static int tryTool(const char* path, char** arguments, int findOnly, int searchPath)
{
	if (!findOnly)
	{
		arguments[0] = (char*) path;
		if (searchPath)
			execvp(path, arguments);
		else if (access(path, X_OK) == 0)
			execv(path, arguments);
		return 0;
	}

	struct stat info;
	char resolved[PATH_MAX];
	if (stat(path, &info) != 0 || !S_ISREG(info.st_mode) ||
	    access(path, X_OK) != 0 || realpath(path, resolved) == NULL)
		return 0;

	puts(resolved);
	return 1;
}

int main(int argc, char** argv)
{
	int toolIndex = 1;
	int findOnly = argc > 1 && (strcmp(argv[1], "--find") == 0 ||
	                            strcmp(argv[1], "-f") == 0);
	if (findOnly)
	{
		if (argc != 3)
		{
			fprintf(stderr, "usage: xcrun --find tool\n");
			return 1;
		}
		toolIndex++;
	}
	else if (argc < 2)
	{
		fprintf(stderr, "xcrun: error: no tool specified\n");
		return 1;
	}

#if DEBUG
	if (!findOnly)
	{
		printf("Invoked with:");
		for (int i = 0; i < argc; i++)
			printf(" %s", argv[i]);
		printf("\n");
	}
#endif

	const char* toolName = argv[toolIndex];
	char** arguments = &argv[toolIndex];

	int prefixLength = 0;
	char* lastSlash = strrchr(argv[0], '/');
	if (lastSlash != NULL)
	{
		prefixLength = (int)(lastSlash - argv[0] + 1);
	}

	char *toolPath = calloc(prefixLength + strlen(toolName) + 1, sizeof(char));
	if (!toolPath)
	{
		fprintf(stderr, "xcrun: error: out of memory\n");
		return 1;
	}
	if (prefixLength > 0)
	{
		strncpy(toolPath, argv[0], prefixLength);
	}
	strcpy(toolPath + prefixLength, toolName);

#if DEBUG
	if (!findOnly)
		printf("Executing %s\n", toolPath);
#endif
	if ((!findOnly || prefixLength > 0) && tryTool(toolPath, arguments, findOnly, 1))
	{
		free(toolPath);
		return 0;
	}
	free(toolPath);

	// Lookups never enter a tool or a shim, so only execution needs the
	// recursion guard when falling back from the active tool directory.
	if (!findOnly)
	{
		if (getenv("__XCRUN_FALLBACK") != NULL)
		{
			fprintf(stderr, "xcrun: error: tool '%s' not found (recursion prevented)\n", toolName);
			return 1;
		}
		setenv("__XCRUN_FALLBACK", "1", 1);
	}

	if (strchr(toolName, '/') != NULL && tryTool(toolName, arguments, findOnly, 0))
		return 0;

	const char* pathEnv = getenv("PATH");
	if (pathEnv != NULL)
	{
		char* pathCopy = strdup(pathEnv);
		if (pathCopy != NULL)
		{
			char* dir = strtok(pathCopy, ":");
			while (dir != NULL)
			{
				// Skip directories that contain xcrun-shims or recursion targets
				if (strcmp(dir, "/usr/bin") != 0 &&
				    strcmp(dir, "/bin") != 0 &&
				    strcmp(dir, "/usr/sbin") != 0 &&
				    strcmp(dir, "/sbin") != 0 &&
				    strncmp(dir, "/Library/Developer", 18) != 0)
				{
					char candidate[PATH_MAX];
					int written = snprintf(candidate, sizeof(candidate), "%s/%s", dir, toolName);
					if (written > 0 && (size_t)written < sizeof(candidate))
					{
						if (tryTool(candidate, arguments, findOnly, 0))
						{
							free(pathCopy);
							return 0;
						}
					}
				}
				dir = strtok(NULL, ":");
			}
			free(pathCopy);
		}
	}

	// Also check /usr/libexec/DeveloperTools if available
	char devToolsPath[PATH_MAX];
	int written = snprintf(devToolsPath, sizeof(devToolsPath), "/usr/libexec/DeveloperTools/%s", toolName);
	if (written > 0 && (size_t)written < sizeof(devToolsPath) &&
	    tryTool(devToolsPath, arguments, findOnly, 0))
		return 0;

	fprintf(stderr, "xcrun: error: cannot find tool '%s'\n", toolName);
	return 1;
}

