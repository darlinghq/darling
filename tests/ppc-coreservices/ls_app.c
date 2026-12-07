/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The application that ppc_ls (ls.c) registers and opens documents with, built for ppc and for x86_64. Its bundle has
 * a document type of its own. It writes what happens to it to the file next to its bundle, <bundle>.events: a
 * "launched <architecture>" line when it starts, and an "odoc <URL>" line for each document of an open-documents event.
 * It quits after the first such event, or after 30 seconds.
 */
#if defined(__ppc__)
#include <AE/AE.h> // the headers of the tree
#include <CoreFoundation/CoreFoundation.h>
#else
#include <CoreServices/CoreServices.h> // the SDK's
#endif
#include <limits.h>
#include <stdio.h>
#include <string.h>

static char g_log[PATH_MAX];

static void logLine(const char* format, const char* value)
{
	FILE* file = fopen(g_log, "a");
	if (file == NULL)
		return;
	fprintf(file, format, value);
	fputc('\n', file);
	fclose(file);
}

static OSErr openDocuments(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	AEDescList list;
	if (AEGetParamDesc(event, keyDirectObject, typeAEList, &list) == noErr)
	{
		long count = 0;
		AECountItems(&list, &count);
		for (long i = 1; i <= count; i++)
		{
			char url[PATH_MAX + 16];
			AEKeyword keyword;
			DescType type;
			Size size = 0;
			if (AEGetNthPtr(&list, i, typeFileURL, &keyword, &type, url, sizeof(url) - 1, &size) == noErr)
			{
				url[size < (Size) sizeof(url) ? size : (Size) sizeof(url) - 1] = 0;
				logLine("odoc %s", url);
			}
		}
		AEDisposeDesc(&list);
	}
	CFRunLoopStop(CFRunLoopGetMain());
	return noErr;
}

int main(void)
{
	CFURLRef bundle = CFBundleCopyBundleURL(CFBundleGetMainBundle());
	char path[PATH_MAX];
	if (bundle == NULL || !CFURLGetFileSystemRepresentation(bundle, true, (UInt8*) path, sizeof(path)))
		return 1;
	CFRelease(bundle);
	snprintf(g_log, sizeof(g_log), "%s.events", path);

#if defined(__ppc__)
	logLine("launched %s", "ppc");
#else
	logLine("launched %s", "x86_64");
#endif
	AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(openDocuments), 0, false);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 30, false);
	return 0;
}
