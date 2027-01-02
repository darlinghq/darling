/* Copyright (C) 2026 Lubos Dolezel
 *
 * The installer engine library installs a package onto a target directory, and reports failures through the
 * error buffer. Usage: installer_engine OWNED-PACKAGE PBZX-STORED-PACKAGE (flat packages: the first installs
 * owned.txt, "owned\n"; the second installs big.bin, 200000 bytes with byte i = (i*7+i/251)&255, from a pbzx
 * payload with a compressed chunk and a stored chunk) */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef int (*InstallFn)(const char *, const char *, void (*)(const char *, void *), void *, char *, size_t);

static int failures;

static void check(int condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(int argc, char **argv)
{
    void *library = dlopen("/usr/lib/libdarling-installer.dylib", RTLD_NOW);
    InstallFn install = library ? (InstallFn)dlsym(library, "DarlingInstallerInstall") : NULL;
    char target[] = "/tmp/installer-engine.XXXXXX", error[256], path[512], data[16] = "";
    struct stat st;
    FILE *file;

    if (argc != 3 || !install) {
        fputs("usage: installer_engine OWNED-PACKAGE PBZX-STORED-PACKAGE (and the library must export DarlingInstallerInstall)\n", stderr);
        return 2;
    }
    if (!mkdtemp(target))
        return 2;

    check(install(argv[1], target, NULL, NULL, error, sizeof error) == 0, "the package installs");
    snprintf(path, sizeof path, "%s/owned.txt", target);
    check(stat(path, &st) == 0 && (st.st_mode & 0777) == 0644, "the file exists with its mode");
    file = fopen(path, "r");
    check(file && fgets(data, sizeof data, file) && strcmp(data, "owned\n") == 0, "the file has its content");
    if (file)
        fclose(file);

    error[0] = 'x';
    check(install("/nonexistent.pkg", target, NULL, NULL, error, sizeof error) == 1 && error[0] != '\0',
          "a missing package fails with a message");
    check(install(NULL, target, NULL, NULL, error, sizeof error) == 1, "no package fails");
    check(install(argv[1], NULL, NULL, NULL, NULL, 0) == 1, "no target fails without an error buffer");

    {
        char big[512];
        long i, size = 0, wrong = 0;
        int c;

        check(install(argv[2], target, NULL, NULL, error, sizeof error) == 0, "the package with a stored pbzx chunk installs");
        snprintf(big, sizeof big, "%s/big.bin", target);
        file = fopen(big, "rb");
        for (i = 0; file && (c = fgetc(file)) != EOF; i++, size++)
            wrong += c != (int)((i * 7 + i / 251) & 255);
        check(file && size == 200000 && wrong == 0, "big.bin has all of its bytes");
        if (file)
            fclose(file);
        unlink(big);
    }
    unlink(path);
    rmdir(target);
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
