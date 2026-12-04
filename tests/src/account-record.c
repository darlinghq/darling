// Copyright (C) 2026 Lubos Dolezel
//
// The record of the account that runs the session, and its groups, as macOS has them for an administrator
// account created at setup (observed on macOS 26.7.3 and 10.14.4): the login shell is zsh or bash (macOS 10.15+
// zsh), the full name is in the GECOS field, the user is a member of staff, everyone, localaccounts and admin
// (gids 20, 12, 61, 80) and not of wheel. This test runs as
// the logged-in administrator on macOS and as the guest user in Darling.
#include <grp.h>
#include <limits.h>
#include <sys/syslimits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static int member(const struct group *g, const char *name)
{
	for (char **m = g->gr_mem; m && *m; m++)
		if (strcmp(*m, name) == 0)
			return 1;
	return 0;
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	struct passwd *pw = getpwuid(getuid());
	CHECK(pw != NULL, "no passwd entry for uid %u", getuid());
	if (!pw)
		return 1;
	char name[256];
	strncpy(name, pw->pw_name, sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;

	CHECK(pw->pw_shell && (strcmp(pw->pw_shell, "/bin/zsh") == 0 || strcmp(pw->pw_shell, "/bin/bash") == 0), "login shell '%s'", pw->pw_shell ? pw->pw_shell : "(null)");
	CHECK(pw->pw_gecos && pw->pw_gecos[0], "empty full name");
	CHECK(!pw->pw_gecos || strcmp(pw->pw_gecos, "Darling User") != 0, "the full name is the placeholder 'Darling User'");

	static const struct { const char *name; gid_t gid; } groups[] = {
		{ "staff", 20 }, { "everyone", 12 }, { "localaccounts", 61 }, { "admin", 80 }, { "_lpadmin", 98 }, { "_developer", 204 },
	};
	for (unsigned i = 0; i < sizeof(groups) / sizeof(groups[0]); i++) {
		struct group *g = getgrnam(groups[i].name);
		CHECK(g != NULL && g->gr_gid == groups[i].gid, "group %s: %s gid %d, want %d", groups[i].name, g ? "found with" : "missing, was", g ? (int)g->gr_gid : -1, groups[i].gid);
	}
	struct group *admin = getgrnam("admin");
	CHECK(admin && member(admin, name), "%s is not listed in admin", name);
	struct group *wheel = getgrnam("wheel");
	CHECK(wheel && !member(wheel, name), "%s is listed in wheel", name);

	// The groups the user belongs to, as getgrouplist() (the lookup login uses) answers them.
	int list[NGROUPS_MAX + 1];
	int n = NGROUPS_MAX;
	CHECK(getgrouplist(name, (int)pw->pw_gid, list, &n) >= 0, "getgrouplist failed");
	int have_staff = 0, have_admin = 0, have_wheel = 0;
	for (int i = 0; i < n; i++) {
		have_staff |= list[i] == 20;
		have_admin |= list[i] == 80;
		have_wheel |= list[i] == 0;
	}
	CHECK(have_staff && have_admin, "getgrouplist() has %sstaff and %sadmin", have_staff ? "" : "no ", have_admin ? "" : "no ");
	CHECK(!have_wheel, "getgrouplist() has wheel");

	printf(failures ? "FAILED\n" : "PASS\n");
	return failures ? 1 : 0;
}
