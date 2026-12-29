// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static OSErr copyText(ScrapType format, Handle data, void* context)
{
	return format == 'TEXT' ? PtrToXHand(context, data, 3) : noTranslationPathErr;
}

static void test_file_translation(void)
{
	TypesBlock types = { 'TEXT' };
	FileTranslationSpec spec = { 0 };
	DocOpenMethod method = domCannot;
	Str31 name;
	Boolean canceled = false;

	CHECK(GetFileTypesThatAppCanNativelyOpen(0, 'ZZZZ', NULL) != noErr);
	CHECK(CanDocBeOpened(NULL, 0, 0, types, true, &method, &spec) != noErr);
	CHECK(GetFileTranslationPaths(NULL, 'TEXT', 0, NULL) == 0);
	CHECK(GetPathFromTranslationDialog(NULL, NULL, types, &method, &spec) != noErr);
	CHECK(TranslateFile(NULL, NULL, &spec) != noErr);
	CHECK(GetTranslationExtensionName(&spec, name) != noErr);
	CHECK(SetTranslationAdvertisement(0, NULL) != noErr);
	CHECK(UpdateTranslationProgress(0, 101, &canceled) != noErr);
	CHECK(UpdateTranslationProgress(0, 50, &canceled) != noErr);

	char path[] = "/tmp/carbon-translation-XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	if (fd < 0)
		return;
	close(fd);
	FSRef ref;
	FSSpec file;
	OSStatus status = FSPathMakeRef((const UInt8*) path, &ref, NULL);
	if (status == noErr)
		status = FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &file, NULL);
	CHECK(status == noErr);
	if (status == noErr)
	{
		FInfo info;
		status = FSpGetFInfo(&file, &info);
		if (status == noErr)
		{
			info.fdType = 'TEXT';
			status = FSpSetFInfo(&file, &info);
		}
		CHECK(status == noErr);
		if (status == noErr)
		{
			CHECK(CanDocBeOpened(&file, 0, 0, types, true, &method, &spec) == noErr && method == domNative);
			CHECK(GetFileTranslationPaths(&file, 'TEXT', 0, NULL) == 0);
		}
	}
	unlink(path);
}

int main(void)
{
	const FileType native[] = { 'TEXT' };
	FileType extended[16] = { 0 };
	short count = 16;
	char text[] = "abc";
	GetScrapDataUPP get = NewGetScrapDataUPP(copyText);
	Handle data = NewHandle(0);
	Str63 kind;

	CHECK(ExtendFileTypeList(native, 1, extended, &count) == noErr);
	CHECK(count >= 1 && count <= 16 && extended[0] == native[0]);
	CHECK(GetDocumentKindString(0, 'TEXT', 0, NULL) != noErr);
	if (GetDocumentKindString(0, 'TEXT', 0, kind) == noErr)
		CHECK(kind[0] <= 63);
	CHECK(get && data);
	if (get && data)
	{
		CHECK(InvokeGetScrapDataUPP('TEXT', data, text, get) == noErr);
		CHECK(GetHandleSize(data) == 3 && memcmp(*data, text, 3) == 0);
		CHECK(TranslateScrap(get, text, 'TEXT', data, -1) == noErr);
		CHECK(GetHandleSize(data) == 3 && memcmp(*data, text, 3) == 0);
		CHECK(TranslateScrap(get, text, 'XYZ1', data, -1) != noErr);
	}
	if (data)
		DisposeHandle(data);
	DisposeGetScrapDataUPP(get);
	test_file_translation();
	if (!failures)
		puts("PASS carbon_cb_translation");
	return failures != 0;
}
