// Copyright (C) 2027 Lubos Dolezel
//
// A launchd job whose UserName and GroupName are records of the local directory node runs with the ids of the records.
// The job is this program: it writes its ids to a file.
#include "local_directory_test.h"
#include <errno.h>
#include <fcntl.h>
#include <launch.h>
#include <sys/stat.h>

static int errno_request(const char* key, launch_data_t value)
{
	launch_data_t msg = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
	launch_data_dict_insert(msg, value, key);
	launch_data_t reply = launch_msg(msg);
	launch_data_free(msg);
	if (reply == NULL)
		return errno ? errno : -1;
	int rc = launch_data_get_type(reply) == LAUNCH_DATA_ERRNO ? launch_data_get_errno(reply) : -1;
	launch_data_free(reply);
	return rc;
}

int main(int argc, char** argv)
{
	signal(SIGALRM, on_alarm);
	alarm(120);

	if (argc == 3 && strcmp(argv[1], "--job") == 0)
	{
		FILE* f = fopen(argv[2], "w");
		if (f == NULL)
			return 1;
		fprintf(f, "%d %d %d %d\n", getuid(), geteuid(), getgid(), getegid());
		return fclose(f) == 0 ? 0 : 1;
	}
	if (argc < 2)
		return restart_as_root();

	int id = ARCH_ID(410);
	const char* a = ARCH_NAME;
	char name[64], label[128], file[64], expected[64], text[128] = "";

	CHECK_RUN(0, "", "/usr/bin/dscl . -create /Groups/_jobtest%s PrimaryGroupID %d", a, id + 1);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create /Users/_jobtest%s UniqueID %d", a, id);
	CHECK_RUN(0, "", "/usr/bin/dscl . -create /Users/_jobtest%s PrimaryGroupID 20", a);

	snprintf(name, sizeof(name), "_jobtest%s", a);
	snprintf(label, sizeof(label), "org.darlinghq.tests.service-account.%d", (int) getpid());
	snprintf(file, sizeof(file), "/tmp/service-account.%d", (int) getpid());
	int fd = open(file, O_WRONLY | O_CREAT | O_EXCL, 0600);
	CHECK(fd >= 0 && fchown(fd, id, id + 1) == 0);
	close(fd);

	launch_data_t job = launch_data_alloc(LAUNCH_DATA_DICTIONARY);
	launch_data_t args = launch_data_alloc(LAUNCH_DATA_ARRAY);
	launch_data_array_set_index(args, launch_data_new_string(self()), 0);
	launch_data_array_set_index(args, launch_data_new_string("--job"), 1);
	launch_data_array_set_index(args, launch_data_new_string(file), 2);
	launch_data_dict_insert(job, launch_data_new_string(label), LAUNCH_JOBKEY_LABEL);
	launch_data_dict_insert(job, args, LAUNCH_JOBKEY_PROGRAMARGUMENTS);
	launch_data_dict_insert(job, launch_data_new_string(name), LAUNCH_JOBKEY_USERNAME);
	launch_data_dict_insert(job, launch_data_new_string(name), LAUNCH_JOBKEY_GROUPNAME);
	launch_data_dict_insert(job, launch_data_new_bool(true), LAUNCH_JOBKEY_RUNATLOAD);
	CHECK(errno_request(LAUNCH_KEY_SUBMITJOB, job) == 0);

	for (int i = 0; i < 300 && strchr(text, '\n') == NULL; i++)
	{
		usleep(100000);
		FILE* f = fopen(file, "r");
		if (f != NULL)
		{
			if (fgets(text, sizeof(text), f) == NULL)
				text[0] = '\0';
			fclose(f);
		}
	}
	snprintf(expected, sizeof(expected), "%d %d %d %d\n", id, id, id + 1, id + 1);
	if (strcmp(text, expected) != 0)
	{
		printf("FAIL: the job's ids are \"%s\"\n", text);
		g_failures++;
	}

	int rc = errno_request(LAUNCH_KEY_REMOVEJOB, launch_data_new_string(label));
	CHECK(rc == 0 || rc == EINPROGRESS);
	unlink(file);
	CHECK_RUN(0, "", "/usr/bin/dscl . -delete /Users/_jobtest%s", a);
	CHECK_RUN(0, "", "/usr/bin/dscl . -delete /Groups/_jobtest%s", a);

	return finish();
}
