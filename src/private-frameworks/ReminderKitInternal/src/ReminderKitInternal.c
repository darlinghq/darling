/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <stdio.h>
#include <stdlib.h>

__attribute__((visibility("default"), noreturn))
void rdi_os_crash(const char *message) {
    if (message != NULL && message[0] != '\0') {
        fprintf(stderr, "ReminderKitInternal fatal error: %s\n", message);
    } else {
        fprintf(stderr, "ReminderKitInternal fatal error\n");
    }
    fflush(stderr);
    abort();
}
