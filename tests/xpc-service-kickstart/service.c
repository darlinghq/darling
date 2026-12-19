/* Copyright (C) 2026 Lubos Dolezel */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    const char *path = getenv("DARLING_KICKSTART_MARKER");
    if (!path)
        return 2;
    FILE *marker = fopen(path, "a");
    if (!marker)
        return 2;
    fprintf(marker, "%d\n", getpid());
    fclose(marker);
    alarm(25);
    for (;;)
        pause();
}
