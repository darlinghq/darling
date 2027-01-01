// Copyright (C) 2027 Lubos Dolezel
//
// What an installer does with dscl(1) and dseditgroup(8) to make the account of a service: it looks for a free number,
// creates a group and a user attribute by attribute, gives both an alias, makes the user a member, removes attributes
// that may not be there, and reads the result. Afterwards id(1) knows the user.
#include "local_directory_test.h"

int main(int argc, char** argv)
{
	signal(SIGALRM, on_alarm);
	alarm(200);

	int id = ARCH_ID(470);
	const char* a = ARCH_NAME;
	char expected[1024];

	if (argc < 2)
	{
		// Without the rights
		if (geteuid() != 0)
			CHECK(run("/usr/bin/dscl . -create /Groups/_dscltest%s", a) != 0 && strstr(output, "eDSPermissionError") != NULL);
		if (g_failures)
		{
			printf("  (%s)\n", output);
			return finish();
		}
		return restart_as_root();
	}

	CHECK_RUN(0, NULL, "/usr/bin/dscl . -list Groups gid");
	CHECK(strstr(output, "wheel") != NULL);
	CHECK_RUN(56, NULL, "/usr/bin/dscl . -read Groups/_dscltest%s", a);
	CHECK(strstr(output, "eDSRecordNotFound") != NULL);

	// The nodes
	CHECK_RUN(0, "Groups\nUsers\n", "/usr/bin/dscl . -list /");
	CHECK_RUN(0, "Groups\nUsers\n", "/usr/bin/dscl /Search -list /");
	CHECK_RUN(0, "AttributeTypes\nPlugins\nRecordTypes\n", "/usr/bin/dscl /Configure -list /");
	CHECK_RUN(0, NULL, "/usr/bin/dscl localhost -list /");
	CHECK(strncmp(output, "Local\n", 6) == 0);
	CHECK_RUN(0, "Groups\nUsers\n", "/usr/bin/dscl localhost -list /Local/Default");
	CHECK_RUN(0, "Default\n", "/usr/bin/dscl localhost -list /Local");
	CHECK_RUN(0, "RecordName: wheel\n", "/usr/bin/dscl localhost -read /Local/Default/Groups/wheel RecordName");
	CHECK_RUN(0, "ReadOnlyNode: ReadWrite\n", "/usr/bin/dscl . -read / ReadOnlyNode");
	CHECK_RUN(69, NULL, "/usr/bin/dscl /NoSuchNode -list /");

	// The group
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Groups/_dscltest%s", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Groups/_dscltest%s Password '*'", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Groups/_dscltest%s PrimaryGroupID %d", a, id);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Groups/_dscltest%s RealName 'Test Service'", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Groups/_dscltest%s RecordName _dscltest%s dscltest%s", a, a, a);
	CHECK_RUN(0, NULL, "/usr/bin/dscl . -list Groups gid");
	snprintf(expected, sizeof(expected), " %d\n", id);
	CHECK(strstr(output, expected) != NULL);

	// The user
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s NFSHomeDirectory /var/empty", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s Password '*'", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s PrimaryGroupID %d", a, id);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s RealName 'Test Service'", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -append Users/_dscltest%s RecordName dscltest%s", a, a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s UniqueID %d", a, id);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s UserShell /usr/bin/true", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s UserShell /usr/bin/false", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -append Groups/_dscltest%s GroupMembership _dscltest%s", a, a);

	// Attributes that aren't there; the installers don't look at the result, but the record has to survive it.
	run("/usr/bin/dscl . -delete Users/_dscltest%s AuthenticationAuthority", a);
	run("/usr/bin/dscl . -delete Users/_dscltest%s PasswordPolicyOptions", a);

	// Reading
	snprintf(expected, sizeof(expected), "UniqueID: %d\n", id);
	CHECK_RUN(0, expected, "/usr/bin/dscl . -read Users/_dscltest%s UniqueID", a);
	snprintf(expected, sizeof(expected), "dsAttrTypeNative:uid: %d\n", id);
	CHECK_RUN(0, expected, "/usr/bin/dscl . -read Users/_dscltest%s uid", a);
	CHECK_RUN(0, "RealName:\n Test Service\n", "/usr/bin/dscl . -read Users/dscltest%s RealName", a);
	snprintf(expected, sizeof(expected), "RecordName: _dscltest%s dscltest%s\n", a, a);
	CHECK_RUN(0, expected, "/usr/bin/dscl /Search -read /Users/_dscltest%s RecordName", a);
	CHECK_RUN(0, expected, "/usr/bin/dscl . -read Groups/_dscltest%s RecordName", a);
	CHECK_RUN(0, "UserShell: /usr/bin/false\n", "/usr/bin/dscl . -read Users/_dscltest%s UserShell", a);
	CHECK_RUN(0, "No such key: AuthenticationAuthority\n", "/usr/bin/dscl . -read Users/_dscltest%s AuthenticationAuthority", a);
	CHECK_RUN(0, NULL, "/usr/bin/dscl . -read Users/_dscltest%s", a);
	CHECK(strstr(output, "GeneratedUID: ") != NULL && strstr(output, "NFSHomeDirectory: /var/empty\n") != NULL);
	snprintf(expected, sizeof(expected), "_dscltest%s\t\tUniqueID = (\n    %d\n)\n", a, id);
	CHECK_RUN(0, expected, "/usr/bin/dscl . -search /Users UniqueID %d", id);

	snprintf(expected, sizeof(expected), "uid=%d(_dscltest%s) gid=%d(_dscltest%s) ", id, a, id, a);
	CHECK_RUN(0, NULL, "/usr/bin/id _dscltest%s", a);
	CHECK(strncmp(output, expected, strlen(expected)) == 0);
	CHECK_RUN(0, NULL, "/usr/bin/id dscltest%s", a);
	CHECK(strncmp(output, expected, strlen(expected)) == 0);

	// Values of an attribute
	CHECK_RUN(0, "", "/usr/bin/dscl . -create Users/_dscltest%s Keywords one two three", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -change Users/_dscltest%s Keywords two zwei", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -delete Users/_dscltest%s Keywords one", a);
	CHECK_RUN(0, NULL, "/usr/bin/dscl . -read Users/_dscltest%s Keywords", a);
	CHECK(strstr(output, "zwei") != NULL && strstr(output, "three") != NULL && strstr(output, "two") == NULL
		&& strstr(output, "one") == NULL);
	CHECK_RUN(0, "", "/usr/bin/dscl . -merge Users/_dscltest%s Keywords three four", a);
	CHECK_RUN(0, NULL, "/usr/bin/dscl . -read Users/_dscltest%s Keywords", a);
	CHECK(strstr(output, "four") != NULL);

	// dseditgroup
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o create -n . -i %d -r 'Edited Group' _dsedit%s", id + 1, a);
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o edit -n . -a _dscltest%s -t user _dsedit%s", a, a);
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o checkmember -m _dscltest%s _dsedit%s", a, a);
	CHECK(strncmp(output, "yes ", 4) == 0);
	CHECK_RUN(0, NULL, "/usr/bin/id _dscltest%s", a);
	snprintf(expected, sizeof(expected), "%d(_dsedit%s)", id + 1, a);
	CHECK(strstr(output, expected) != NULL);
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o read _dsedit%s", a);
	CHECK(strstr(output, "Edited Group") != NULL);
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o edit -n . -d _dscltest%s -t user _dsedit%s", a, a);
	CHECK_RUN(67, NULL, "/usr/sbin/dseditgroup -o checkmember -m _dscltest%s _dsedit%s", a, a);
	CHECK(strncmp(output, "no ", 3) == 0);
	CHECK_RUN(0, NULL, "/usr/sbin/dseditgroup -o delete -n . _dsedit%s", a);

	// Deleting
	CHECK_RUN(0, "", "/usr/bin/dscl . -delete /Users/_dscltest%s", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -delete /Groups/_dscltest%s", a);
	CHECK_RUN(56, NULL, "/usr/bin/dscl . -read /Users/_dscltest%s", a);
	CHECK(run("/usr/bin/id _dscltest%s", a) != 0);

	return finish();
}
