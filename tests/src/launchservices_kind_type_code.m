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

// The kind of a file without an extension follows its Finder type; an extension goes before the type. Expected values
// observed on macOS 10.14 and 26.

#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

static const struct
{
	const char* name;
	const char* type; // NULL: no Finder information
	const char* kind;
} cases[] = {
	{"program", "APPL", "Application"},
	{"accessory", "dfil", "Application"},
	{"text", "TEXT", "SimpleText Document"},
	{"plain", NULL, "Document"},
};

int main(void)
{
	@autoreleasepool {
		char directory[] = "/tmp/kind.XXXXXX";
		int failures = 0;

		if (!mkdtemp(directory))
			return 1;
		for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
			NSString* path = [NSString stringWithFormat: @"%s/%s", directory, cases[i].name];
			[@"x" writeToFile: path atomically: NO encoding: NSASCIIStringEncoding error: NULL];
			if (cases[i].type) {
				char info[32] = {0};
				memcpy(info, cases[i].type, 4);
				setxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof(info), 0, 0);
			}

			NSURL* url = [NSURL fileURLWithPath: path];
			CFStringRef kind = NULL;
			NSString* description = nil;
			OSStatus status = LSCopyKindStringForURL((__bridge CFURLRef) url, &kind);
			[url getResourceValue: &description forKey: NSURLLocalizedTypeDescriptionKey error: NULL];
			BOOL ok = status == noErr && [(__bridge NSString*) kind isEqualToString: @(cases[i].kind)] &&
				[description isEqualToString: @(cases[i].kind)];
			printf("%s %s: '%s' '%s', wanted '%s'\n", ok ? "PASS" : "FAIL", cases[i].name,
				kind ? [(__bridge NSString*) kind UTF8String] : "", [description UTF8String] ?: "", cases[i].kind);
			failures += !ok;
			if (kind)
				CFRelease(kind);
			unlink([path fileSystemRepresentation]);
		}
		rmdir(directory);
		return failures != 0;
	}
}
