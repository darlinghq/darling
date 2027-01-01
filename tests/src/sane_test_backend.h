// Copyright (C) 2027 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keeps the scanner tests away from real scanners and cameras (SANE lists webcams too). ctest sets SANE_CONFIG_DIR for every
// test to a folder whose dll.conf names only SANE's "test" backend (tests/src/CMakeLists.txt). Link with Carbon and ImageCapture.

#ifndef SANE_TEST_BACKEND_H
#define SANE_TEST_BACKEND_H

#include <Carbon/Carbon.h>
#include <ImageCapture/ImageCapture.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SANE_TEST_SKIP 77

static int sane_real_scanner;

// Whether the arguments have --real-scanner, for runs by hand. Takes the option out of them.
static int sane_real_scanner_allowed(int *argc, char **argv)
{
    int allowed = 0, kept = 1;
    for (int i = 1; i < *argc; i++) {
        if (!strcmp(argv[i], "--real-scanner")) {
            allowed = 1;
        } else {
            argv[kept++] = argv[i];
        }
    }
    argv[kept] = NULL;
    *argc = kept;
    return allowed;
}

// Whether SANE_CONFIG_DIR is one folder, and its dll.conf names the backend "test" and no other. Asks nothing of SANE.
static int sane_configured_for_tests(void)
{
    // SANE takes a list, and adds its own folders to one that ends with a colon
    const char *folder = getenv("SANE_CONFIG_DIR");
    if (!folder || folder[0] != '/' || strchr(folder, ':')) {
        return 0;
    }
    char path[2048], line[256], word[256];
    if (snprintf(path, sizeof(path), "/Volumes/SystemRoot%s/dll.conf", folder) >= (int)sizeof(path)) {
        return 0;
    }
    FILE *file = fopen(path, "r");
    if (!file) {
        return 0;
    }
    int tests = 0, others = 0;
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%255s", word) == 1 && word[0] != '#') {
            if (!strcmp(word, "test")) {
                tests++;
            } else {
                others++;
            }
        }
    }
    fclose(file);
    return tests && !others;
}

// Call it first and leave with the result unless it is 0: 77 when SANE is not set up for the tests. Asks nothing of SANE.
static int sane_test_config_guard(int *argc, char **argv)
{
    sane_real_scanner = sane_real_scanner_allowed(argc, argv);
    if (sane_real_scanner || sane_configured_for_tests()) {
        return 0;
    }
    printf("SKIP: SANE_CONFIG_DIR does not name a folder with only the test backend (--real-scanner for a real one)\n");
    return SANE_TEST_SKIP;
}

// Call it before a device is opened: 77 when there is none, and 1 when one is not of the backend "test", because then the host's
// libsane does not use SANE_CONFIG_DIR. Lists the devices, which opens none.
static int sane_test_device_guard(void)
{
    if (sane_real_scanner) {
        return 0;
    }
    ICAGetDeviceListPB list;
    ICACopyObjectPropertyDictionaryPB copy;
    CFDictionaryRef dictionary = NULL;
    memset(&list, 0, sizeof(list));
    memset(&copy, 0, sizeof(copy));
    copy.theDict = &dictionary;
    if (ICAGetDeviceList(&list, NULL) == noErr) {
        copy.object = list.object;
        ICACopyObjectPropertyDictionary(&copy, NULL);
    }
    CFArrayRef devices = dictionary ? (CFArrayRef)CFDictionaryGetValue(dictionary, kICADevicesArrayKey) : NULL;
    const CFIndex count = devices ? CFArrayGetCount(devices) : 0;
    int result = count ? 0 : SANE_TEST_SKIP;
    if (!count) {
        printf("SKIP: no device of SANE's test backend\n");
    }
    for (CFIndex i = 0; i < count; i++) {
        CFDictionaryRef device = (CFDictionaryRef)CFArrayGetValueAtIndex(devices, i);
        CFStringRef name = (CFStringRef)CFDictionaryGetValue(device, kICAObjectNameKey);
        if (!name || !CFEqual(name, CFSTR("Noname frontend-tester"))) {
            printf("FAIL: a device that is not of the test backend, although SANE_CONFIG_DIR names only that one\n");
            result = 1;
        }
    }
    if (dictionary) {
        CFRelease(dictionary);
    }
    return result;
}

#endif
