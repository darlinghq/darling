// SPDX-License-Identifier: GPL-3.0-only
// LSRegisterURL of the stub library CoreServices. There is no launchservicesd here, so nothing can be registered: the call says so with kLSServerCommunicationErr
// (-10822) and registers nothing. It is the only LaunchServices function that answers; every other one ends the program with its name. AppKit calls it when its
// bundle path ends in .app and ignores the result.
typedef int OSStatus; typedef unsigned char Boolean;
__attribute__((visibility("default"))) OSStatus LSRegisterURL(const void *url, Boolean update) { (void)url; (void)update; return -10822; }
