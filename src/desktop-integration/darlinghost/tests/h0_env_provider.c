// SPDX-License-Identifier: GPL-3.0-only
// h0_env_provider: stands in for the provider to show what environment dh-run gives it: prints every variable as "ENV name=value" on stdout,
// also "FD n" for every open descriptor above 2, "CWD path" and "STDIN eof" (/dev/null), then becomes the real dh-provider in its own directory.
#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <unistd.h>
extern char **environ;

int main(int argc, char **argv)
{
	char path[1024], self[1024];
	(void)argc;
	for (char **e = environ; *e; e++) printf("ENV %s\n", *e);
	for (int fd = 3; fd < 256; fd++) if (fcntl(fd, F_GETFD) != -1) printf("FD %d\n", fd);
	char cwd[1024], c;
	printf("CWD %s\nSTDIN %s\n", getcwd(cwd, sizeof cwd) ? cwd : "?", read(0, &c, 1) == 0 ? "eof" : "data");
	fflush(stdout);
	snprintf(self, sizeof self, "%s", argv[0]);
	snprintf(path, sizeof path, "%s/dh-provider", dirname(self));
	argv[0] = path;
	execv(path, argv);
	return 2;
}
