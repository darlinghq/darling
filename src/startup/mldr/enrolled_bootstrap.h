/* Copyright (C) 2026 Lubos Dolezel */
#ifndef MLDR_ENROLLED_BOOTSTRAP_H
#define MLDR_ENROLLED_BOOTSTRAP_H

#include <stdbool.h>

// Private handoff from the administrator's isolated supervisor. The kernel
// root and check-in authority are established by that supervisor and server.
#define MLDR_ENROLLED_ARGV0 "darling-enrolled-loader"
#define MLDR_ENROLLED_IMAGE_FD 3
#define MLDR_ENROLLED_SOCKET "/private/var/run/darling-container/server.sock"
#define MLDR_ENROLLED_APP_PREFIX "/Applications/Enrolled.app/Contents/MacOS/"
#define MLDR_ENROLLED_DYLD "/usr/lib/dyld"

bool mldr_enrolled_path(const char* path);
bool mldr_enrolled_image(int fd);
bool mldr_enrolled_isolate_descriptors(void);

#endif
