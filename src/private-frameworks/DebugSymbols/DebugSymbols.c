#include <DebugSymbols/DebugSymbols.h>
#include <limits.h>

const char* SYSTEM_DSYMS_DIR = "/System/Library/Caches/dsym/uuid";

// Takes over path. Returns its URL if there is something at it, NULL otherwise.
static CFURLRef existingPathURL(CFStringRef path)
{
	CFURLRef url = CFURLCreateWithFileSystemPath(NULL, path, kCFURLPOSIXPathStyle, false);
	char buffer[PATH_MAX];

	CFRelease(path);
	if (url != NULL && (!CFURLGetFileSystemRepresentation(url, true, (UInt8*) buffer, sizeof(buffer)) || access(buffer, F_OK) != 0))
	{
		CFRelease(url);
		url = NULL;
	}
	return url;
}

CFURLRef DBGCopyFullDSYMURLForUUID(CFUUIDRef uuid, CFURLRef exec_url)
{
	CFURLRef url = NULL;

	// Look up by UUID
	if (uuid != NULL)
	{
		CFStringRef uuidString = CFUUIDCreateString(NULL, uuid);
		url = existingPathURL(CFStringCreateWithFormat(NULL, NULL, CFSTR("%s/%@.dSYM"), SYSTEM_DSYMS_DIR, uuidString));
		CFRelease(uuidString);
	}

	// Try looking next to the executable
	if (url == NULL && exec_url != NULL)
	{
		CFStringRef exec_path = CFURLCopyFileSystemPath(exec_url, kCFURLPOSIXPathStyle);
		url = existingPathURL(CFStringCreateWithFormat(NULL, NULL, CFSTR("%@.dSYM"), exec_path));
		CFRelease(exec_path);
	}

	return url;
}

CFDictionaryRef DBGCopyDSYMPropertyLists(CFURLRef dsym_url)
{
    return NULL;
}
