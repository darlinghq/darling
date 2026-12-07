/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * LaunchServices from ppc code (Mac OS X 10.5's API), through launchservicesd's Mach transport:
 * - Uniform Type Identifiers: the preferred type of a name extension, conformance, a declaration, a preferred tag;
 * - the running applications (_LSCopyApplicationArray, the ASN of a process);
 * - registering an application bundle, finding it by bundle identifier and as the handler of its document type;
 * - opening a document with it (LSOpenCFURLRef): the application is launched and gets the open-documents event, for
 *   an x86_64 application and for a ppc one.
 *
 *   ppc_ls <ls_app built for x86_64> <ls_app built for ppc>
 *
 * Prints a line for each check and a PASS line at the end. Contracts: Launch Services Reference, Uniform Type
 * Identifiers Reference.
 */
#if defined(__ppc__)
#include <LaunchServices/LaunchServices.h> // the headers of the tree
#include <CoreFoundation/CoreFoundation.h>
#else
#include <CoreServices/CoreServices.h> // the SDK's
#endif
#include <fcntl.h>
#include <stdarg.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Private, as the Process Manager uses them
extern CFArrayRef _LSCopyApplicationArray(int sessionID);
extern Boolean _LSASNExtractHighAndLowParts(CFTypeRef asn, UInt32* outHigh, UInt32* outLow);

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

static Boolean stringIs(CFStringRef string, const char* expected)
{
	char buffer[256];
	return string != NULL && CFStringGetCString(string, buffer, sizeof(buffer), kCFStringEncodingUTF8)
		&& strcmp(buffer, expected) == 0;
}

static Boolean writeFile(const char* path, const char* text, mode_t mode)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
	if (fd < 0)
		return false;
	Boolean ok = write(fd, text, strlen(text)) == (ssize_t) strlen(text);
	close(fd);
	return ok;
}

static Boolean copyFile(const char* from, const char* to)
{
	char buffer[65536];
	ssize_t got;
	int in = open(from, O_RDONLY);
	int out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	Boolean ok = in >= 0 && out >= 0;
	while (ok && (got = read(in, buffer, sizeof(buffer))) > 0)
		ok = write(out, buffer, got) == got;
	if (in >= 0)
		close(in);
	if (out >= 0)
		close(out);
	return ok;
}

// An application bundle with the executable and a document type for the extension
static Boolean makeApp(const char* app, const char* executable, const char* identifier, const char* extension)
{
	char path[PATH_MAX], plist[4096];
	snprintf(path, sizeof(path), "%s/Contents/MacOS", app);
	char contents[PATH_MAX];
	snprintf(contents, sizeof(contents), "%s/Contents", app);
	if (mkdir(app, 0755) != 0 || mkdir(contents, 0755) != 0 || mkdir(path, 0755) != 0)
		return false;
	snprintf(path, sizeof(path), "%s/Contents/MacOS/ls_app", app);
	if (!copyFile(executable, path))
		return false;
	snprintf(plist, sizeof(plist),
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
		"<plist version=\"1.0\"><dict>\n"
		"<key>CFBundleIdentifier</key><string>%s</string>\n"
		"<key>CFBundleExecutable</key><string>ls_app</string>\n"
		"<key>CFBundlePackageType</key><string>APPL</string>\n"
		"<key>CFBundleName</key><string>ls_app</string>\n"
		"<key>CFBundleDocumentTypes</key><array><dict>\n"
		"<key>CFBundleTypeExtensions</key><array><string>%s</string></array>\n"
		"<key>CFBundleTypeRole</key><string>Viewer</string>\n"
		"</dict></array>\n"
		"</dict></plist>\n", identifier, extension);
	snprintf(path, sizeof(path), "%s/Contents/Info.plist", app);
	return writeFile(path, plist, 0644);
}

static CFURLRef createURL(const char* path, Boolean directory)
{
	return CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), directory);
}

// Waits up to 30 seconds for a line of the application's events file that starts with the prefix
static Boolean waitForLine(const char* app, const char* prefix, char* line, size_t size)
{
	char path[PATH_MAX];
	snprintf(path, sizeof(path), "%s.events", app);
	for (int i = 0; i < 300; i++)
	{
		FILE* file = fopen(path, "r");
		if (file != NULL)
		{
			while (fgets(line, size, file) != NULL)
			{
				line[strcspn(line, "\n")] = 0;
				if (strncmp(line, prefix, strlen(prefix)) == 0)
				{
					fclose(file);
					return true;
				}
			}
			fclose(file);
		}
		usleep(100000);
	}
	line[0] = 0;
	return false;
}

static void testApplication(const char* dir, const char* name, const char* executable, const char* arch)
{
	char app[PATH_MAX], identifier[128], extension[32], document[PATH_MAX], line[PATH_MAX + 32];
	snprintf(app, sizeof(app), "%s/%s.app", dir, name);
	snprintf(identifier, sizeof(identifier), "org.darlinghq.test.ppcls.%s.%d", arch, (int) getpid());
	snprintf(extension, sizeof(extension), "ppcls%s%d", arch, (int) getpid());
	snprintf(document, sizeof(document), "%s/document.%s", dir, extension);
	expect(makeApp(app, executable, identifier, extension) && writeFile(document, "text\n", 0644),
		"an %s application bundle and a document of its type", arch);

	CFURLRef appURL = createURL(app, true);
	OSStatus status = LSRegisterURL(appURL, true);
	expect(status == noErr, "LSRegisterURL(%s.app): %d", name, (int) status);

	CFStringRef bundleID = CFStringCreateWithCString(NULL, identifier, kCFStringEncodingUTF8);
	CFURLRef found = NULL;
	status = LSFindApplicationForInfo(kLSUnknownCreator, bundleID, NULL, NULL, &found);
	expect(status == noErr && found != NULL && CFEqual(CFURLCopyFileSystemPath(found, kCFURLPOSIXPathStyle),
		CFURLCopyFileSystemPath(appURL, kCFURLPOSIXPathStyle)), "LSFindApplicationForInfo by bundle identifier: %d",
		(int) status);
	if (found != NULL)
		CFRelease(found);

	CFURLRef documentURL = createURL(document, false);
	CFURLRef handler = NULL;
	status = LSGetApplicationForURL(documentURL, kLSRolesAll, NULL, &handler);
	expect(status == noErr && handler != NULL, "LSGetApplicationForURL for the document type: %d", (int) status);
	if (handler != NULL)
		CFRelease(handler);

	status = LSOpenCFURLRef(documentURL, NULL);
	expect(status == noErr, "LSOpenCFURLRef(document): %d", (int) status);
	expect(waitForLine(app, "launched ", line, sizeof(line)) && strstr(line, arch) != NULL,
		"the %s application was launched: \"%s\"", arch, line);
	Boolean opened = waitForLine(app, "odoc ", line, sizeof(line));
	expect(opened && strstr(line, document) != NULL && strstr(line, "file://") == line + 5,
		"it got the open-documents event for the document: \"%s\"", line);

	CFRelease(documentURL);
	CFRelease(bundleID);
	CFRelease(appURL);
}

static void absolutePath(const char* path, char* out)
{
	char cwd[PATH_MAX];
	if (path[0] == '/' || getcwd(cwd, sizeof(cwd)) == NULL)
		snprintf(out, PATH_MAX, "%s", path);
	else
		snprintf(out, PATH_MAX, "%s/%s", cwd, path);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 3)
	{
		fprintf(stderr, "usage: %s <ls_app x86_64> <ls_app ppc>\n", argv[0]);
		return 2;
	}
	char x86App[PATH_MAX], ppcApp[PATH_MAX];
	absolutePath(argv[1], x86App);
	absolutePath(argv[2], ppcApp);

	// Uniform Type Identifiers
	CFStringRef type = UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, CFSTR("txt"), NULL);
	expect(stringIs(type, "public.plain-text"), "UTTypeCreatePreferredIdentifierForTag(txt) is public.plain-text");
	expect(type != NULL && UTTypeConformsTo(type, CFSTR("public.text")), "public.plain-text conforms to public.text");
	expect(!UTTypeConformsTo(CFSTR("public.text"), CFSTR("public.image")), "public.text does not conform to public.image");
	CFDictionaryRef declaration = type != NULL ? UTTypeCopyDeclaration(type) : NULL;
	expect(declaration != NULL && stringIs(CFDictionaryGetValue(declaration, kUTTypeIdentifierKey), "public.plain-text"),
		"UTTypeCopyDeclaration(public.plain-text)");
	if (declaration != NULL)
		CFRelease(declaration);
	if (type != NULL)
		CFRelease(type);
	CFStringRef tag = UTTypeCopyPreferredTagWithClass(CFSTR("public.jpeg"), kUTTagClassFilenameExtension);
	expect(stringIs(tag, "jpeg"), "the preferred extension of public.jpeg is jpeg");
	if (tag != NULL)
		CFRelease(tag);

	// The running applications
	CFArrayRef running = _LSCopyApplicationArray(-2);
	Boolean self = false;
	for (CFIndex i = 0; running != NULL && i < CFArrayGetCount(running); i++)
	{
		UInt32 high, low;
		if (_LSASNExtractHighAndLowParts(CFArrayGetValueAtIndex(running, i), &high, &low) && low == (UInt32) getpid())
			self = true;
	}
	expect(running != NULL && self, "_LSCopyApplicationArray has this process");
	if (running != NULL)
		CFRelease(running);

	// Registering, finding and opening, with an x86_64 and a ppc application
	char dir[] = "/tmp/ppc-ls.XXXXXX";
	expect(mkdtemp(dir) != NULL, "a directory for the bundles");
	testApplication(dir, "X86", x86App, "x86_64");
	testApplication(dir, "PPC", ppcApp, "ppc");

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
