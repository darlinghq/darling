/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xpc/xpc.h>

static pid_t read_latest_pid(const char *marker)
{
    FILE *stream = fopen(marker, "r");
    if (!stream)
        return 0;

    pid_t pid = 0;
    int sample;
    while (fscanf(stream, "%d", &sample) == 1)
        pid = (pid_t)sample;
    fclose(stream);
    return pid;
}

static pid_t await_pid(const char *marker, pid_t previous)
{
    for (unsigned attempt = 0; attempt < 160; attempt++) {
        pid_t pid = read_latest_pid(marker);
        if (pid > 0 && pid != previous)
            return pid;
        usleep(25000);
    }
    return 0;
}

int main(int argc, char **argv)
{
    alarm(20);
    if (argc != 2)
        return 2;

    xpc_object_t (*parse)(const char *, void *) =
        dlsym(RTLD_DEFAULT, "xpc_service_create_from_specifier");
    int (*kick)(xpc_object_t, uint64_t) =
        dlsym(RTLD_DEFAULT, "xpc_service_kickstart_with_flags");
    if (!parse || !kick) {
        fputs("Missing XPC service kickstart API\n", stderr);
        return 2;
    }

    if (parse("user/not-an-id/org.darling.probe.kickstart", NULL) ||
        parse("org.darling.probe.kickstart", NULL)) {
        fputs("Invalid service specifier was accepted\n", stderr);
        return 1;
    }

    char specifier[256];
    snprintf(specifier, sizeof(specifier), "pid/%d/org.darling.probe.kickstart", getpid());
    xpc_object_t service = parse(specifier, NULL);
    if (!service)
        return 2;

    // First request starts the app's own, inactive XPC service.
    int status = kick(service, 0);
    pid_t first = status ? 0 : await_pid(argv[1], 0);
    if (!first) {
        fprintf(stderr, "Initial kickstart failed: %d\n", status);
        xpc_release(service);
        return 1;
    }

    // Repeating the request without the replace flag keeps that instance.
    status = kick(service, 0);
    if (status || read_latest_pid(argv[1]) != first) {
        fprintf(stderr, "Repeated kickstart changed the running instance: %d\n", status);
        xpc_release(service);
        return 1;
    }

    status = kick(service, 2);
    pid_t replacement = status ? 0 : await_pid(argv[1], first);
    xpc_release(service);
    if (!replacement) {
        fprintf(stderr, "Replacement did not start: %d\n", status);
        return 1;
    }

    snprintf(specifier, sizeof(specifier), "pid/%d/org.darling.probe.kickstart.absent", getpid());
    xpc_object_t absent = parse(specifier, NULL);
    if (!absent)
        return 2;
    status = kick(absent, 0);
    xpc_release(absent);
    if (status != 113) {
        fprintf(stderr, "Unexpected absent-service status: %d\n", status);
        return 1;
    }

    puts("PASS: kickstart launches and replaces a private service");
    return 0;
}
