// Copyright (C) 2026 Lubos Dolezel
//
// LaunchApplication() of the Process Manager (Inside Macintosh: Processes, "LaunchApplication"): the extended launch parameter block names the
// application file by an FSSpec; the call starts it and puts the new process in launchProcessSN. A block that is not the extended one, one of
// the wrong length or one with no file is paramErr, a file that is not there is fnfErr. An application that has only a resource fork, unpacked
// as its "._name" sidecar, is a file with an empty data fork: the launch makes the data file (the File Manager's rule for such a file) and
// then fails as an empty file does (it cannot be started). 32-bit only (FSSpec). Build for i386 with -fpascal-strings.
#include <CoreServices/CoreServices.h>
#include <ApplicationServices/ApplicationServices.h>
#include <HIServices/Processes.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int writeFile(const char* path, const char* text, int mode)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
	if (fd < 0)
		return -1;
	if (write(fd, text, strlen(text)) != (ssize_t) strlen(text))
		return -1;
	close(fd);
	return 0;
}

static OSErr specOf(SInt32 dirID, const char* name, FSSpec* spec)
{
	Str255 pname;
	pname[0] = (unsigned char) strlen(name);
	memcpy(pname + 1, name, pname[0]);
	return FSMakeFSSpec(-100, dirID, pname, spec);
}

static void initBlock(LaunchParamBlockRec* block, FSSpec* spec)
{
	memset(block, 0, sizeof(*block));
	block->launchBlockID = extendedBlock;
	block->launchEPBLength = extendedBlockLen;
	block->launchControlFlags = launchContinue | launchNoFileFlags;
	block->launchAppSpec = spec;
}

int main(void)
{
#ifdef __LP64__
	printf("SKIP hiservices_launch_application (32-bit only)\n");
	return 0;
#else
	char dir[] = "/tmp/hi_launch_app.XXXXXX";
	char app[300], marker[300], script[600], side[300];
	FSRef dirRef;
	FSCatalogInfo catalog;
	FSSpec spec;
	LaunchParamBlockRec block;
	Boolean isDirectory;
	struct stat st;
	int i;
	const unsigned char head[26 + 12] = {
		0x00, 0x05, 0x16, 0x07, 0x00, 0x02, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
		0, 0, 0, 9, 0, 0, 0, 38, 0, 0, 0, 0
	};

	CHECK(sizeof(LaunchParamBlockRec) == 44);
	CHECK(mkdtemp(dir) != NULL);
	CHECK(FSPathMakeRef((const UInt8*) dir, &dirRef, &isDirectory) == noErr && isDirectory);
	CHECK(FSGetCatalogInfo(&dirRef, kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);

	// an application file: a script that leaves a marker, so the launch can be seen
	snprintf(app, sizeof(app), "%s/app", dir);
	snprintf(marker, sizeof(marker), "%s/started", dir);
	snprintf(script, sizeof(script), "#!/bin/sh\necho started:$HI_LAUNCH_ENV > '%s'\n", marker);
	setenv("HI_LAUNCH_ENV", "inherited", 1);
	CHECK(writeFile(app, script, 0755) == 0);
	CHECK(specOf(catalog.nodeID, "app", &spec) == noErr);

	// the extended block starts it and reports the new process
	initBlock(&block, &spec);
	CHECK(LaunchApplication(&block) == noErr);
	CHECK(block.launchProcessSN.lowLongOfPSN != 0);
	for (i = 0; i < 100 && stat(marker, &st) != 0; i++)
		usleep(100000);
	CHECK(stat(marker, &st) == 0);
	// the new process has the environment of the caller (nothing is asked to be set, so nothing is taken away)
	{
		char text[64] = "";
		FILE* f;
		usleep(200000);
		f = fopen(marker, "r");
		if (f)
		{
			fgets(text, sizeof(text), f);
			fclose(f);
		}
		CHECK(strcmp(text, "started:inherited\n") == 0);
	}

	// a block that is not the extended one, one of the wrong length and one with no file
	initBlock(&block, &spec);
	block.launchBlockID = 0;
	CHECK(LaunchApplication(&block) == paramErr);
	initBlock(&block, &spec);
	block.launchEPBLength = extendedBlockLen - 2;
	CHECK(LaunchApplication(&block) == paramErr);
	initBlock(&block, NULL);
	CHECK(LaunchApplication(&block) == paramErr);
	CHECK(LaunchApplication(NULL) == paramErr);

	// a file that is not there
	CHECK(specOf(catalog.nodeID, "missing", &spec) == fnfErr);
	initBlock(&block, &spec);
	CHECK(LaunchApplication(&block) == fnfErr);

	// an application that is only its sidecar: a file with an empty data fork, which the launch makes, and which then cannot start
	snprintf(side, sizeof(side), "%s/._resonly", dir);
	{
		int fd = open(side, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		CHECK(fd >= 0 && write(fd, head, sizeof(head)) == (ssize_t) sizeof(head));
		close(fd);
	}
	CHECK(specOf(catalog.nodeID, "resonly", &spec) == noErr);
	snprintf(app, sizeof(app), "%s/resonly", dir);
	CHECK(stat(app, &st) != 0);
	initBlock(&block, &spec);
	{
		OSErr error = LaunchApplication(&block);
		CHECK(error != noErr);
	}
	CHECK(stat(app, &st) == 0 && st.st_size == 0);

	if (g_failures == 0)
		printf("PASS hiservices_launch_application\n");
	return g_failures != 0;
#endif
}
