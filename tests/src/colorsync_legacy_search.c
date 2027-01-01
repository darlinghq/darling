// Copyright (C) 2026 Lubos Dolezel
//
// The legacy profile search (ColorSync Manager Reference: CMNewProfileSearch, CMSearchGetIndProfile, numbered from 1).
// QUIRK (Mac OS X 10.14.4 i386): an index of 0 or past the last gives -4201.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static Boolean rejectAll(CMProfileRef prof, void* refCon)
{
	++*(int*) refCon;
	return true;
}

static UInt32 search(UInt32 mask, OSType value, CMProfileSearchRef* ref)
{
	CMSearchRecord spec;
	UInt32 count = 12345;

	memset(&spec, 0, sizeof(spec));
	spec.searchMask = mask;
	spec.profileClass = value;
	spec.dataColorSpace = value;
	CHECK(CMNewProfileSearch(&spec, NULL, &count, ref) == noErr);
	return count;
}

static void test_quirk_profile_search_index(void)
{
	CMProfileSearchRef ref = NULL;
	CMProfileRef prof = NULL;
	UInt32 all = search(cmMatchAnyProfile, 0, &ref);

	CHECK(all > 0);
	CHECK(CMSearchGetIndProfile(ref, 1, &prof) == noErr && prof != NULL);
	CHECK(CMCloseProfile(prof) == noErr);
	CHECK(CMSearchGetIndProfile(ref, all, &prof) == noErr && CMCloseProfile(prof) == noErr);
	CHECK(CMSearchGetIndProfile(ref, 0, &prof) == -4201 && prof == NULL);
	CHECK(CMSearchGetIndProfile(ref, all + 1, &prof) == -4201 && prof == NULL);
	CMDisposeProfileSearch(ref);

	UInt32 monitors = search(cmMatchProfileClass, 'mntr', &ref);

	CHECK(monitors > 0 && monitors <= all);
	CMDisposeProfileSearch(ref);
	CHECK(search(cmMatchDataColorSpace, 'zzzz', &ref) == 0);
	CMDisposeProfileSearch(ref);

	CMSearchRecord spec;
	UInt32 count = 1;
	int asked = 0;

	memset(&spec, 0, sizeof(spec));
	spec.filter = rejectAll;
	CHECK(CMNewProfileSearch(&spec, &asked, &count, &ref) == noErr && count == 0 && asked == (int) all);
	CMDisposeProfileSearch(ref);
	CHECK(CMNewProfileSearch(NULL, NULL, &count, &ref) == paramErr);
}

static SInt32 g_commands[8], g_written;
static int g_count;

static OSErr spool(SInt32 command, SInt32* size, void* data, void* refCon)
{
	if (g_count < 8)
		g_commands[g_count++] = command;
	if (command == cmWriteSpool)
	{
		g_written = *size;
		CHECK(memcmp((char*) data + 36, "acsp", 4) == 0);
	}
	return noErr;
}

static void test_description_and_flatten(void)
{
	CMProfileSearchRef ref = NULL;
	CMProfileRef prof = NULL;
	Str255 name;
	ScriptCode script = -1;
	Boolean missing = true;

	search(cmMatchAnyProfile, 0, &ref);
	CHECK(CMSearchGetIndProfile(ref, 1, &prof) == noErr);
	name[0] = 0;
	CHECK(CMGetScriptProfileDescription(prof, name, &script) == noErr && name[0] > 0 && script == 0);
	CHECK(CMFlattenProfile(prof, 0, spool, NULL, &missing) == noErr && !missing);
	CHECK(g_count == 3 && g_commands[0] == cmOpenWriteSpool && g_commands[1] == cmWriteSpool && g_commands[2] == cmCloseSpool);
	CHECK(g_written >= 128);
	CMCloseProfile(prof);
	CMDisposeProfileSearch(ref);
}

int main(void)
{
	test_description_and_flatten();
	test_quirk_profile_search_index();
	puts(g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
