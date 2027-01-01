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

// Processes that rename files onto the same name at once: the name a rename targets can be replaced while it is being
// looked up, and nothing but the named files may appear in the directory.

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { kWriters = 4, kRounds = 3000 };

int main(void)
{
	char directory[] = "/tmp/rename-replaced.XXXXXX";
	if (!mkdtemp(directory) || chdir(directory))
		return 2;

	for (int writer = 0; writer < kWriters; writer++) {
		if (fork())
			continue;
		char own[32];
		snprintf(own, sizeof(own), "own%d", writer);
		for (int i = 0; i < kRounds; i++) {
			int fd = open(own, O_WRONLY | O_CREAT | O_EXCL, 0644);
			if (fd < 0)
				_exit(1);
			close(fd);
			if (rename(own, "shared"))
				_exit(1);
		}
		_exit(0);
	}

	int failed = 0, status;
	while (wait(&status) > 0)
		failed |= !WIFEXITED(status) || WEXITSTATUS(status);

	DIR* dir = opendir(".");
	for (struct dirent* e; (e = readdir(dir));) {
		if (e->d_name[0] == '.' || strcmp(e->d_name, "shared") == 0)
			continue;
		printf("FAIL unexpected file \"%s\"\n", e->d_name);
		failed = 1;
		unlink(e->d_name);
	}
	closedir(dir);
	unlink("shared");
	if (chdir("/") == 0)
		rmdir(directory);
	puts(failed ? "FAIL" : "PASS");
	return failed;
}
