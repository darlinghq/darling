// ARGS: /Volumes/SystemRoot$PWD/tests/fixtures/apfs-sidecar-test.dmg
// Copyright (C) 2026 Lubos Dolezel
//
// An APFS volume has extended attributes of its own, so an AppleDouble file "._<name>" on it is a file like any other and
// gives <name> no attributes: getxattr fails with ENOATTR, listxattr and the Finder Info of getattrlist are empty.
// apfs-sidecar-test.dmg (made on macOS with hdiutil, the "._" files written by a script as RFC 1740 describes them) has
// "note.txt" and "folder" with such a file each (the Finder's invisible flag and a resource fork) and "tagged.txt" with
// the attribute com.example.native. The test attaches the image and detaches it. Passes unchanged on macOS 26.7.3 and
// 10.14.4. Usage: apfs_sidecar <apfs-sidecar-test.dmg>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

extern char** environ;
static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)

#define VOLUME "/Volumes/Sidecar Test"

static int hdiutil(const char* const* args)
{
	pid_t pid;
	int status;
	if (posix_spawn(&pid, "/usr/bin/hdiutil", NULL, NULL, (char* const*) args, environ) != 0)
		return -1;
	return waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void check_no_attributes(const char* path)
{
	char value[64];
	CHECK(getxattr(path, "com.apple.FinderInfo", value, sizeof value, 0, 0) == -1 && errno == ENOATTR);
	CHECK(getxattr(path, "com.apple.FinderInfo", NULL, 0, 0, XATTR_NOFOLLOW) == -1 && errno == ENOATTR);
	CHECK(getxattr(path, "com.apple.ResourceFork", value, sizeof value, 0, 0) == -1 && errno == ENOATTR);
	CHECK(listxattr(path, NULL, 0, 0) == 0);

	int fd = open(path, O_RDONLY);
	CHECK(fd >= 0);
	CHECK(fgetxattr(fd, "com.apple.FinderInfo", value, sizeof value, 0, 0) == -1 && errno == ENOATTR);
	CHECK(flistxattr(fd, NULL, 0, 0) == 0);
	close(fd);

	struct attrlist list = { .bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_FNDRINFO };
	struct { uint32_t length; char info[32]; } __attribute__((packed)) attributes;
	static const char zero[32];
	memset(&attributes, 0xAA, sizeof attributes);
	CHECK(getattrlist(path, &list, &attributes, sizeof attributes, 0) == 0);
	CHECK(attributes.length == sizeof attributes && memcmp(attributes.info, zero, sizeof zero) == 0);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc != 2)
	{
		fprintf(stderr, "usage: %s <apfs-sidecar-test.dmg>\n", argv[0]);
		return 2;
	}
	const char* const attach[] = { "hdiutil", "attach", "-nobrowse", "-readonly", "-quiet", argv[1], NULL };
	const char* const detach[] = { "hdiutil", "detach", "-quiet", VOLUME, NULL };
	if (hdiutil(attach) != 0)
	{
		printf("FAIL cannot attach the image\n");
		return 1;
	}

	struct stat st;
	CHECK(stat(VOLUME "/._note.txt", &st) == 0 && st.st_size == 86);
	CHECK(stat(VOLUME "/._folder", &st) == 0 && st.st_size == 86);
	for (int i = 0; i < 2; i++) // the second time the answer may be a remembered one
	{
		char value[64];
		check_no_attributes(VOLUME "/note.txt");
		check_no_attributes(VOLUME "/folder");
		CHECK(getxattr(VOLUME "/tagged.txt", "com.example.native", value, sizeof value, 0, 0) == 3 && !memcmp(value, "yes", 3));
		CHECK(listxattr(VOLUME "/tagged.txt", value, sizeof value, 0) == sizeof "com.example.native" &&
			!strcmp(value, "com.example.native"));
	}

	CHECK(hdiutil(detach) == 0);
	printf("%d failures\n", failures);
	return failures != 0;
}
