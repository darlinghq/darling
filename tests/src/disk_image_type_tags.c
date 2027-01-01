/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The disk image types DiskImageMounter declares, looked up by the tags macOS 10.14.4 reports for them. HFS type
// codes are case sensitive: 'dImg' and 'dimg' are different images. .dsk, .image, .2mg, .hdv and .moof have no type on macOS; their
// type here is Darling's own.

#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;

static void checkTag(CFStringRef tagClass, const char *tag, const char *expected)
{
	CFStringRef string = CFStringCreateWithCString(NULL, tag, kCFStringEncodingUTF8);
	CFStringRef type = CFStringCreateWithCString(NULL, expected, kCFStringEncodingUTF8);
	CFStringRef found = UTTypeCreatePreferredIdentifierForTag(tagClass, string, NULL);
	int ok = found != NULL && CFEqual(found, type) && UTTypeConformsTo(found, CFSTR("public.disk-image"));

	printf("%s '%s' is %s\n", ok ? "PASS" : "FAIL", tag, expected);
	if (!ok)
		failures++;
	if (found != NULL)
		CFRelease(found);
	CFRelease(type);
	CFRelease(string);
}

int main(void)
{
	checkTag(kUTTagClassFilenameExtension, "dmg", "com.apple.disk-image-udif");
	checkTag(kUTTagClassFilenameExtension, "img", "com.apple.disk-image-ndif");
	checkTag(kUTTagClassFilenameExtension, "IMG", "com.apple.disk-image-ndif");
	checkTag(kUTTagClassFilenameExtension, "ndif", "com.apple.disk-image-ndif");
	checkTag(kUTTagClassFilenameExtension, "dc42", "com.apple.disk-image-dc42");
	checkTag(kUTTagClassFilenameExtension, "diskcopy42", "com.apple.disk-image-dc42");
	checkTag(kUTTagClassFilenameExtension, "dsk", "org.darlinghq.disk-image-classic");
	checkTag(kUTTagClassFilenameExtension, "image", "org.darlinghq.disk-image-classic");
	checkTag(kUTTagClassFilenameExtension, "2mg", "org.darlinghq.disk-image-classic");
	checkTag(kUTTagClassFilenameExtension, "hdv", "org.darlinghq.disk-image-classic");
	checkTag(kUTTagClassFilenameExtension, "moof", "org.darlinghq.disk-image-classic");
	checkTag(kUTTagClassOSType, "devi", "com.apple.disk-image-udif");
	checkTag(kUTTagClassOSType, "rohd", "com.apple.disk-image-ndif");
	checkTag(kUTTagClassOSType, "dimg", "com.apple.disk-image-ndif");
	checkTag(kUTTagClassOSType, "dImg", "com.apple.disk-image-dc42");
	checkTag(kUTTagClassOSType, "devr", "com.apple.disk-image-raw");

	printf(failures ? "failures=%d\n" : "PASS\n", failures);
	return failures != 0;
}
