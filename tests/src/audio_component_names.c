// CFLAGS: -framework AudioToolbox -framework CoreFoundation
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
//
// Audio components registered under names that CFStringGetCStringPtr has no direct pointer for keep these names.

#include <AudioToolbox/AUComponent.h>
#include <AudioToolbox/AudioComponent.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static AudioComponentPlugInInterface *factory(const AudioComponentDescription *description)
{
	(void) description;
	return NULL;
}

int main(void)
{
	const char *names[] = {"Darling: Verz\xc3\xb6gerung", "Darling: \xe9\x9f\xb3\xe5\xa3\xb0", "Darling: plain"};
	int failures = 0;

	for (unsigned i = 0; i < sizeof(names) / sizeof(*names); i++) {
		AudioComponentDescription description = {kAudioUnitType_Effect, 'nam0' + i, 'Darl', 0, 0};
		CFStringRef name = CFStringCreateWithCString(NULL, names[i], kCFStringEncodingUTF8), found = NULL;
		AudioComponent component = AudioComponentRegister(&description, name, 1, factory);

		if (!component || AudioComponentCopyName(component, &found) != 0 || !found || !CFEqual(name, found)) {
			printf("FAIL: %s\n", names[i]);
			failures++;
		}
		if (found)
			CFRelease(found);
		CFRelease(name);
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
