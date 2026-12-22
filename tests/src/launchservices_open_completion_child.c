// Copyright (C) 2026 Lubos Dolezel
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
#if defined(__x86_64__)
    const char *architecture = "x86_64";
#elif defined(__i386__)
    const char *architecture = "i386";
#elif defined(__aarch64__)
    const char *architecture = "arm64";
#else
#error Unsupported LaunchServices fixture architecture
#endif
    if (argc != 2)
        return 2;

    char marker[64];
    int length = snprintf(marker, sizeof(marker), "%ld %s\n", (long)getpid(), architecture);
    if (length <= 0 || (size_t)length >= sizeof(marker))
        return 1;
    int fd = open(argv[1], O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0)
        return 1;
    ssize_t written = write(fd, marker, (size_t)length);
    return close(fd) == 0 && written == length ? 0 : 1;
}
