// Copyright (C) 2027 Lubos Dolezel
//
// Users and groups that exist only as records of the local directory node are accounts for the C library. The test
// writes the records by hand, as property lists:
// - getpwnam() and getgrnam() find a record by each of its names, without regard to case, and return its first name;
//   getpwuid(), getgrgid() and the enumerations find it too;
// - getgrouplist() has the groups that list the user by name or by UUID, or that nest such a group;
// - the membership API translates the UUID of a record in both directions and knows the members;
// - an entry of /etc/passwd or /etc/group wins over a record with its name or number;
// - a file that is damaged or too large is skipped.
#include "local_directory_test.h"
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <membership.h>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <uuid/uuid.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define NODE "/private/var/db/dslocal/nodes/Default"
#define HEAD "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" \
	"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n" \
	"<plist version=\"1.0\">\n<dict>\n"
#define TAIL "</dict>\n</plist>\n"

int32_t getgrouplist_2(const char* name, gid_t basegid, gid_t** groups);

static char user[32], alias[32], uuid_text[40], group_uuid_text[40];

static void file_path(char* path, const char* kind, const char* name)
{
	snprintf(path, PATH_MAX, NODE "/%s/%s.plist", kind, name);
}

static void put(const char* kind, const char* name, const char* text, size_t length)
{
	char path[PATH_MAX];
	file_path(path, kind, name);
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	CHECK(write(fd, text, length) == (ssize_t) length);
	CHECK(fchmod(fd, 0644) == 0);
	close(fd);
}

static void discard(const char* kind, const char* name)
{
	char path[PATH_MAX];
	file_path(path, kind, name);
	unlink(path);
}

static void put_user(const char* file, const char* name, const char* other, int uid, const char* generated)
{
	char text[4096];
	snprintf(text, sizeof(text), HEAD
		"<key>name</key><array><string>%s</string><string>%s</string></array>\n"
		"<key>uid</key><array><string>%d</string></array>\n<key>gid</key><array><string>%d</string></array>\n"
		"<key>home</key><array><string>/var/empty</string></array>\n"
		"<key>shell</key><array><string>/usr/bin/false</string></array>\n"
		"<key>realname</key><array><string>A &amp; B</string></array>\n"
		"<key>passwd</key><array><string>*</string></array>\n"
		"<key>generateduid</key><array><string>%s</string></array>\n" TAIL, name, other, uid, uid, generated);
	put("users", file, text, strlen(text));
}

static void put_group(const char* name, int gid, const char* more)
{
	char text[4096];
	snprintf(text, sizeof(text), HEAD
		"<key>name</key><array><string>%s</string></array>\n<key>gid</key><array><string>%d</string></array>\n%s" TAIL,
		name, gid, more);
	put("groups", name, text, strlen(text));
}

static int in_list(const gid_t* list, int count, int gid)
{
	for (int i = 0; i < count; i++)
		if (list[i] == (gid_t) gid)
			return 1;
	return 0;
}

// What any user sees
static void look(void)
{
	int id = ARCH_ID(430), type = -1, member = -1;
	char name[64];
	struct passwd* pw;
	struct group* gr;

	pw = getpwnam(user);
	CHECK(pw != NULL);
	if (pw == NULL)
		return;
	CHECK(strcmp(pw->pw_name, user) == 0 && pw->pw_uid == (uid_t) id && pw->pw_gid == (gid_t) id);
	CHECK(strcmp(pw->pw_dir, "/var/empty") == 0 && strcmp(pw->pw_shell, "/usr/bin/false") == 0);
	CHECK(strcmp(pw->pw_gecos, "A & B") == 0 && strcmp(pw->pw_passwd, "*") == 0);
	pw = getpwnam(alias);
	CHECK(pw != NULL && strcmp(pw->pw_name, user) == 0);
	snprintf(name, sizeof(name), "_NODETEST%s", ARCH_NAME);
	pw = getpwnam(name);
	CHECK(pw != NULL && strcmp(pw->pw_name, user) == 0);
	pw = getpwuid(id);
	CHECK(pw != NULL && strcmp(pw->pw_name, user) == 0);

	struct passwd entry, *found = NULL;
	char buffer[4096];
	CHECK(getpwnam_r(alias, &entry, buffer, sizeof(buffer), &found) == 0 && found == &entry && entry.pw_uid == (uid_t) id);
	CHECK(getpwnam_r(alias, &entry, buffer, 4, &found) == ERANGE && found == NULL);

	gr = getgrgid(id);
	CHECK(gr != NULL && strcmp(gr->gr_name, user) == 0);
	snprintf(name, sizeof(name), "_nodetest_names%s", ARCH_NAME);
	gr = getgrnam(name);
	CHECK(gr != NULL && gr->gr_gid == (gid_t) id + 1 && gr->gr_mem[0] != NULL && strcmp(gr->gr_mem[0], user) == 0
		&& gr->gr_mem[1] == NULL);

	int users = 0, roots = 0, groups = 0;
	setpwent();
	while ((pw = getpwent()) != NULL)
	{
		users += strcmp(pw->pw_name, user) == 0;
		roots += pw->pw_uid == 0 && strcmp(pw->pw_name, "root") == 0;
	}
	endpwent();
	setgrent();
	while ((gr = getgrent()) != NULL)
		groups += strcmp(gr->gr_name, user) == 0;
	endgrent();
	CHECK(users == 1 && roots == 1 && groups == 1);

	// The groups, for the name and for the alias
	for (int i = 0; i < 2; i++)
	{
		gid_t list[64];
		int count = 64;
		CHECK(getgrouplist(i == 0 ? user : alias, id, (int*) list, &count) == 0);
		CHECK(in_list(list, count, id) && in_list(list, count, id + 1) && in_list(list, count, id + 2)
			&& in_list(list, count, id + 3));
		CHECK(!in_list(list, count, id + 4) && !in_list(list, count, 0));
	}

	// A user in no group but its primary one
	gid_t* all = NULL;
	snprintf(name, sizeof(name), "_nodetest_alone%s", ARCH_NAME);
	CHECK(getgrouplist_2(name, id + 7, &all) == 1 && all != NULL && all[0] == (gid_t) id + 7);
	free(all);

	// Membership API
	uuid_t uuid, expected;
	uid_t translated = 0;
	uuid_parse(uuid_text, expected);
	CHECK(mbr_uid_to_uuid(id, uuid) == 0 && uuid_compare(uuid, expected) == 0);
	CHECK(mbr_uuid_to_id(expected, &translated, &type) == 0 && translated == (uid_t) id && type == ID_TYPE_UID);
	uuid_t group;
	uuid_parse(group_uuid_text, group);
	CHECK(mbr_uuid_to_id(group, &translated, &type) == 0 && translated == (uid_t) id + 1 && type == ID_TYPE_GID);
	CHECK(mbr_check_membership(expected, group, &member) == 0 && member == 1);
	CHECK(mbr_gid_to_uuid(id + 4, group) == 0);

	// Entries of the flat files win: the record "root" and the one with uid 0 are never seen.
	pw = getpwnam("root");
	CHECK(pw != NULL && pw->pw_uid == 0);
	pw = getpwuid(0);
	CHECK(pw != NULL && strcmp(pw->pw_name, "root") == 0);

	// Damaged and oversized files
	snprintf(name, sizeof(name), "_nodetest_broken%s", ARCH_NAME);
	CHECK(getpwnam(name) == NULL);
	CHECK(getpwuid(id + 5) == NULL);
	snprintf(name, sizeof(name), "_nodetest_large%s", ARCH_NAME);
	CHECK(getpwnam(name) == NULL);
}

int main(int argc, char** argv)
{
	signal(SIGALRM, on_alarm);
	alarm(120);

	if (argc < 2)
		return restart_as_root();

	int id = ARCH_ID(430);
	char name[64], text[1024];
	uuid_t uuid;

	snprintf(user, sizeof(user), "_nodetest%s", ARCH_NAME);
	snprintf(alias, sizeof(alias), "nodetest%s", ARCH_NAME);
	uuid_generate_random(uuid);
	uuid_unparse_upper(uuid, uuid_text);
	uuid_generate_random(uuid);
	uuid_unparse_upper(uuid, group_uuid_text);

	CHECK(getpwnam(user) == NULL && getpwuid(id) == NULL);

	static const char* dirs[] = { "/private/var/db/dslocal", "/private/var/db/dslocal/nodes", NODE, NODE "/users", NODE "/groups" };
	for (int i = 0; i < 5; i++)
		CHECK(mkdir(dirs[i], 0755) == 0 || errno == EEXIST);

	put_user(user, user, alias, id, uuid_text);
	put_group(user, id, "");
	snprintf(text, sizeof(text), "<key>users</key><array><string>%s</string></array>"
		"<key>generateduid</key><array><string>%s</string></array>", user, group_uuid_text);
	snprintf(name, sizeof(name), "_nodetest_names%s", ARCH_NAME);
	put_group(name, id + 1, text);
	snprintf(text, sizeof(text), "<key>groupmembers</key><array><string>%s</string></array>", uuid_text);
	snprintf(name, sizeof(name), "_nodetest_uuids%s", ARCH_NAME);
	put_group(name, id + 2, text);
	snprintf(text, sizeof(text), "<key>nestedgroups</key><array><string>%s</string></array>", group_uuid_text);
	snprintf(name, sizeof(name), "_nodetest_nests%s", ARCH_NAME);
	put_group(name, id + 3, text);
	snprintf(name, sizeof(name), "_nodetest_others%s", ARCH_NAME);
	put_group(name, id + 4, "<key>users</key><array><string>root</string></array>");

	char root_file[32], zero_file[32];
	snprintf(root_file, sizeof(root_file), "_nodetest_root%s", ARCH_NAME);
	put_user(root_file, "root", "root", id + 6, uuid_text);
	snprintf(zero_file, sizeof(zero_file), "_nodetest_zero%s", ARCH_NAME);
	put_user(zero_file, zero_file, zero_file, 0, uuid_text);
	snprintf(name, sizeof(name), "_nodetest_alone%s", ARCH_NAME);
	uuid_generate_random(uuid);
	uuid_unparse_upper(uuid, text);
	put_user(name, name, name, id + 7, text);
	snprintf(name, sizeof(name), "_nodetest_broken%s", ARCH_NAME);
	snprintf(text, sizeof(text), HEAD "<key>name</key><array><string>%s</string></array><key>uid</key><array><string>%d",
		name, id + 5);
	put("users", name, text, strlen(text));
	char* large = malloc(2 << 20);
	memset(large, ' ', 2 << 20);
	memcpy(large, text, strlen(text));
	snprintf(name, sizeof(name), "_nodetest_large%s", ARCH_NAME);
	put("users", name, large, 2 << 20);
	free(large);

	look();

	// The same as a user without rights, whose groups initgroups() sets
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0)
	{
		gid_t list[64];
		g_failures = 0;
		CHECK(initgroups(user, id) == 0);
		// What the process has; getgroups() looks up the groups of the user instead.
		int count = syscall(SYS_getgroups, 16, list);
		CHECK(in_list(list, count, id + 1) && in_list(list, count, id + 2) && in_list(list, count, id + 3));
		CHECK(setgid(id) == 0 && setuid(id) == 0 && geteuid() == (uid_t) id);
		count = getgroups(64, list);
		CHECK(in_list(list, count, id + 1) && in_list(list, count, id + 2) && in_list(list, count, id + 3));
		look();
		fflush(stdout);
		_exit(g_failures ? 1 : 0);
	}
	int status = -1;
	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);

	// Changes and deletions are noticed by a process that has looked before.
	put_user(user, user, user, id + 8, uuid_text);
	struct passwd* pw = getpwnam(user);
	CHECK(pw != NULL && pw->pw_uid == (uid_t) id + 8);
	CHECK(getpwnam(alias) == NULL && getpwuid(id) == NULL);

	static const char* users[] = { "", "_root", "_zero", "_broken", "_large", "_alone" };
	for (int i = 0; i < 6; i++)
	{
		snprintf(name, sizeof(name), "_nodetest%s%s", users[i], ARCH_NAME);
		discard("users", name);
	}
	static const char* groups[] = { "", "_names", "_uuids", "_nests", "_others" };
	for (int i = 0; i < 5; i++)
	{
		snprintf(name, sizeof(name), "_nodetest%s%s", groups[i], ARCH_NAME);
		discard("groups", name);
	}
	CHECK(getpwnam(user) == NULL && getgrnam(user) == NULL);

	return finish();
}
