// A program started through the loader must not inherit a descriptor of its own executable.
// The loader opens the Mach-O file to read its header; when it re-executes itself (a 32-bit image started
// from the 64-bit loader) the descriptor has to be close-on-exec.
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <mach-o/dyld.h>
#include <limits.h>

int main(void)
{
	char path[PATH_MAX * 2];
	uint32_t size = sizeof(path);
	struct stat self, st;
	if (_NSGetExecutablePath(path, &size) != 0 || stat(path, &self) != 0) {
		printf("FAIL: cannot stat own executable\n");
		return 1;
	}
	int leaked = 0;
	for (int fd = 3; fd < 64; fd++) {
		if (fstat(fd, &st) == 0 && st.st_ino == self.st_ino && st.st_dev == self.st_dev) {
			printf("FAIL: fd %d refers to the program's own executable\n", fd);
			leaked++;
		}
	}
	if (!leaked)
		printf("PASS\n");
	return leaked != 0;
}
