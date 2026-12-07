// Copyright (C) 2026 Lubos Dolezel
//
// The folder type constants of Folders.h (documented values) and the folders they select in the user domain.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void folderEndsWith(OSType type, const char* suffix, const char* alternative)
{
	FSRef ref;
	char path[1024];
	OSStatus e = FSFindFolder(kUserDomain, type, false, &ref);

	if (e != noErr || FSRefMakePath(&ref, (UInt8*) path, sizeof(path)) != noErr)
	{
		printf("FAIL folder 0x%08x in the user domain: %d\n", (unsigned) type, (int) e);
		g_failures++;
		return;
	}
	size_t n = strlen(path), m = strlen(suffix);
	size_t k = alternative ? strlen(alternative) : 0;
	if ((n < m || strcmp(path + n - m, suffix) != 0) && !(k && n >= k && strcmp(path + n - k, alternative) == 0))
	{
		printf("FAIL folder 0x%08x is %s, expected to end with %s\n", (unsigned) type, path, suffix);
		g_failures++;
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	CHECK(kApplicationSupportFolderType == 'asup');
	CHECK(kDocumentsFolderType == 'docs');
	CHECK(kPictureDocumentsFolderType == 'pdoc');
	CHECK(kMovieDocumentsFolderType == 'mdoc');
	CHECK(kMusicDocumentsFolderType == 0xB5646F63);
	CHECK(kApplicationsFolderType == 'apps');
	CHECK(kPreferencesFolderType == 'pref');
	CHECK(kCachedDataFolderType == 'cach');
	CHECK(kDomainLibraryFolderType == 'dlib');
	CHECK(kVolumeRootFolderType == 'root');

	folderEndsWith(kApplicationSupportFolderType, "/Library/Application Support", NULL);
	folderEndsWith(kDocumentsFolderType, "/Documents", NULL);
	folderEndsWith(kPictureDocumentsFolderType, "/Pictures", NULL);
	// the Movies folder of a Darling home can be the host's Videos folder
	folderEndsWith(kMovieDocumentsFolderType, "/Movies", "/Videos");
	folderEndsWith(kMusicDocumentsFolderType, "/Music", NULL);
	folderEndsWith(kCachedDataFolderType, "/Library/Caches", NULL);
	folderEndsWith(kPreferencesFolderType, "/Library/Preferences", NULL);
	folderEndsWith(kDomainLibraryFolderType, "/Library", NULL);

	printf(g_failures ? "FAILED %d checks\n" : "PASS folder_type_constants\n", g_failures);
	return g_failures != 0;
}
