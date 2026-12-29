// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Controls.h>

#if !__LP64__
#include <CarbonCore/Files.h>
#include <CarbonCore/MacErrors.h>
#include <stdio.h>

static void appendControl(ControlRef control, CFMutableStringRef text, unsigned level)
{
	ControlKind kind = { 0 };
	ControlID identifier = { 0 };
	Rect bounds;
	UInt16 count = 0;
	CFStringRef title = NULL;

	GetControlKind(control, &kind);
	GetControlID(control, &identifier);
	GetControlBounds(control, &bounds);
	CopyControlTitleAsCFString(control, &title);
	char signature[5], controlKind[5];

	// Four-character codes are stored as numbers in host order.
	for (int i = 0; i < 4; i++)
	{
		signature[i] = kind.signature >> (24 - 8 * i);
		controlKind[i] = kind.kind >> (24 - 8 * i);
	}
	signature[4] = controlKind[4] = 0;
	for (unsigned i = 0; i < level; i++)
		CFStringAppend(text, CFSTR("  "));
	CFStringAppendFormat(text, NULL, CFSTR("%s/%s ID %d bounds (%d,%d)-(%d,%d) %@\n"),
		signature, controlKind, (int) identifier.id, bounds.left, bounds.top, bounds.right, bounds.bottom,
		title ? title : CFSTR(""));
	if (title)
		CFRelease(title);
	if (CountSubControls(control, &count) == noErr)
	{
		for (unsigned i = 1; i <= count; i++)
		{
			ControlRef child;

			if (GetIndexedSubControl(control, i, &child) == noErr)
				appendControl(child, text, level + 1);
		}
	}
}

OSErr DumpControlHierarchy(WindowRef inWindow, const FSSpec* inDumpFile)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	ControlRef root = NULL;
	OSErr status = GetRootControl(inWindow, &root);

	if (status != noErr || !root)
		return status != noErr ? status : errNoRootControl;
	CFMutableStringRef contents = CFStringCreateMutable(NULL, 0);

	if (!contents)
		return memFullErr;

	// GUESS: the report is an indented UTF-8 listing of public control properties.
	appendControl(root, contents, 0);
	CFDataRef bytes = CFStringCreateExternalRepresentation(NULL, contents, kCFStringEncodingUTF8, 0);

	CFRelease(contents);
	if (!bytes)
		return memFullErr;
	long length = CFDataGetLength(bytes);

	if (inDumpFile)
	{
		FSIORefNum file;
		status = FSpOpenDF(inDumpFile, fsWrPerm, &file);
		if (status == fnfErr)
		{
			status = FSpCreate(inDumpFile, 0, 'TEXT', smSystemScript);
			if (status == noErr)
				status = FSpOpenDF(inDumpFile, fsWrPerm, &file);
		}
		if (status == noErr)
		{
			status = FSWrite(file, &length, CFDataGetBytePtr(bytes));
			if (status == noErr)
				status = SetEOF(file, length);
			OSErr closeStatus = FSClose(file);

			if (status == noErr)
				status = closeStatus;
		}
	}
	else if (fwrite(CFDataGetBytePtr(bytes), 1, length, stdout) != (size_t) length)
		status = ioErr;
	CFRelease(bytes);
	return status;
}
#endif
