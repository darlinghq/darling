// Copyright (C) 2026 Lubos Dolezel
//
// Host test of the passwd/master.passwd rewriting the CFOpenDirectory local
// node uses to store account changes (od_passwd_file.c).
//
// Pinned behavior: only the named user's shell and gecos fields change; every
// other line and field, comments, blank lines and a missing final newline
// stay as they were; the file keeps its mode; no temporary file is left; a
// missing user or file or an unusable value changes nothing.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>

#include "od_passwd_file.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static char dir[] = "/tmp/odpw-test.XXXXXX";
static char path[256];

static void put(const char* text, mode_t mode)
{
	FILE* f = fopen(path, "w");
	fputs(text, f);
	fclose(f);
	chmod(path, mode);
}

static char* get(void)
{
	static char buffer[4096];
	FILE* f = fopen(path, "r");
	size_t n = f ? fread(buffer, 1, sizeof(buffer) - 1, f) : 0;
	buffer[n] = '\0';
	if (f)
		fclose(f);
	return buffer;
}

static int entries(void)
{
	int n = 0;
	DIR* d = opendir(dir);
	struct dirent* e;
	while ((e = readdir(d)) != NULL)
		if (e->d_name[0] != '.')
			n++;
	closedir(d);
	return n;
}

int main(void)
{
	bool found;
	int err;

	if (mkdtemp(dir) == NULL)
		return 2;
	snprintf(path, sizeof(path), "%s/passwd", dir);

	// passwd format: shell and gecos change, the rest is kept
	put("# a comment\n\nroot:*:0:0:System Administrator:/var/root:/bin/sh\n"
		"joe:*:501:20:Joe:/Users/joe:/bin/zsh\n"
		"joey:*:502:20:Joey:/Users/joey:/bin/zsh\n", 0640);
	struct odpw_changes shell = { NULL, "/bin/bash" };
	err = odpw_update_user(path, ODPW_PASSWD, "joe", &shell, &found);
	CHECK(err == 0 && found);
	CHECK(strcmp(get(), "# a comment\n\nroot:*:0:0:System Administrator:/var/root:/bin/sh\n"
		"joe:*:501:20:Joe:/Users/joe:/bin/bash\n"
		"joey:*:502:20:Joey:/Users/joey:/bin/zsh\n") == 0);
	struct stat st;
	CHECK(stat(path, &st) == 0 && (st.st_mode & 07777) == 0640);
	CHECK(entries() == 1);

	struct odpw_changes both = { "Joe Doe,Room 1,555-1,555-2", "/bin/sh" };
	err = odpw_update_user(path, ODPW_PASSWD, "joe", &both, &found);
	CHECK(err == 0 && found);
	CHECK(strstr(get(), "joe:*:501:20:Joe Doe,Room 1,555-1,555-2:/Users/joe:/bin/sh\n") != NULL);
	struct odpw_changes empty = { "", NULL };
	err = odpw_update_user(path, ODPW_PASSWD, "joe", &empty, &found);
	CHECK(err == 0 && found);
	CHECK(strstr(get(), "joe:*:501:20::/Users/joe:/bin/sh\n") != NULL);

	// master.passwd format, last line without a newline
	put("root:*:0:0::0:0:System Administrator:/var/root:/bin/sh\n"
		"joe:$1$x:501:20::0:0:Joe:/Users/joe:/bin/zsh", 0600);
	err = odpw_update_user(path, ODPW_MASTER, "joe", &both, &found);
	CHECK(err == 0 && found);
	CHECK(strcmp(get(), "root:*:0:0::0:0:System Administrator:/var/root:/bin/sh\n"
		"joe:$1$x:501:20::0:0:Joe Doe,Room 1,555-1,555-2:/Users/joe:/bin/sh") == 0);
	CHECK(stat(path, &st) == 0 && (st.st_mode & 07777) == 0600);

	// a passwd-format line in a master-format file is not an entry
	char before[4096];
	strcpy(before, get());
	err = odpw_update_user(path, ODPW_PASSWD, "joe", &shell, &found);
	CHECK(err == 0 && !found && strcmp(get(), before) == 0);

	// unknown user: untouched, no error
	err = odpw_update_user(path, ODPW_MASTER, "nobody", &shell, &found);
	CHECK(err == 0 && !found && strcmp(get(), before) == 0 && entries() == 1);

	// values that would corrupt the file
	struct odpw_changes colon = { NULL, "/bin/sh:x" };
	err = odpw_update_user(path, ODPW_MASTER, "joe", &colon, &found);
	CHECK(err == EINVAL && !found && strcmp(get(), before) == 0);
	struct odpw_changes newline = { "a\nb", NULL };
	err = odpw_update_user(path, ODPW_MASTER, "joe", &newline, &found);
	CHECK(err == EINVAL && !found && strcmp(get(), before) == 0);

	// name lookup: the same entry rules, read only
	bool exists;
	put("# joe:*:7:7:x:/:/bin/sh\n\nroot:*:0:0::0:0:Root:/var/root:/bin/sh\n"
		"joe:*:501:20:Joe:/h/joe:/bin/zsh\n"
		"short:*:5\n"
		"last:*:502:20::0:0:Last:/h/last:/bin/sh", 0600);
	strcpy(before, get());
	CHECK(odpw_name_exists(path, ODPW_MASTER, "root", &exists) == 0 && exists);
	CHECK(odpw_name_exists(path, ODPW_MASTER, "last", &exists) == 0 && exists); /* no final newline */
	CHECK(odpw_name_exists(path, ODPW_MASTER, "joe", &exists) == 0 && !exists); /* wrong field count for the format */
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "joe", &exists) == 0 && exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "joey", &exists) == 0 && !exists); /* whole name, not a prefix */
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "jo", &exists) == 0 && !exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "short", &exists) == 0 && !exists); /* malformed */
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "# joe", &exists) == 0 && !exists); /* a comment is not an entry */
	CHECK(strcmp(get(), before) == 0 && entries() == 1);
	put("# groups\nwheel:*:0:root,joe\nstaff:*:20:\nbad:*:1\n", 0644);
	CHECK(odpw_name_exists(path, ODPW_GROUP, "wheel", &exists) == 0 && exists);
	CHECK(odpw_name_exists(path, ODPW_GROUP, "staff", &exists) == 0 && exists); /* no members */
	CHECK(odpw_name_exists(path, ODPW_GROUP, "bad", &exists) == 0 && !exists);
	CHECK(odpw_name_exists(path, ODPW_GROUP, "root", &exists) == 0 && !exists); /* a member is not a group */
	err = odpw_update_user(path, ODPW_GROUP, "wheel", &shell, &found);
	CHECK(err == EINVAL && !found);

	// Libinfo trims whitespace around a field, not inside it
	put(" \talice \t:*:501:20:A:/h/alice:/bin/sh\n\tal ice:*:502:20:B:/h/b:/bin/sh\n", 0644);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "alice", &exists) == 0 && exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "al ice", &exists) == 0 && exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "alice ", &exists) == 0 && !exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "al", &exists) == 0 && !exists);
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "ice", &exists) == 0 && !exists);

	// a read error is returned, not "no such name"
	exists = true;
	CHECK(odpw_name_exists(dir, ODPW_PASSWD, "alice", &exists) == EISDIR && !exists);

	// missing file
	unlink(path);
	exists = true;
	CHECK(odpw_name_exists(path, ODPW_PASSWD, "joe", &exists) == ENOENT && !exists);
	err = odpw_update_user(path, ODPW_MASTER, "joe", &shell, &found);
	CHECK(err == ENOENT && !found && entries() == 0);

	rmdir(dir);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
