// Copyright (C) 2026 Lubos Dolezel

#import "manifest.h"
#import "operations.h"
#import <Foundation/NSError.h>
#import <Foundation/NSString.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void writeFixture(int directory, const char *name, const char *text)
{
    int descriptor = openat(directory, name, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(descriptor >= 0);
    assert(write(descriptor, text, strlen(text)) == (ssize_t)strlen(text));
    assert(close(descriptor) == 0);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;

    @autoreleasepool {
        int directory = open(argv[1], O_RDONLY | O_DIRECTORY);
        assert(directory >= 0 && mkdirat(directory, "Restore", 0700) == 0);
        int restore = openat(directory, "Restore", O_RDONLY | O_DIRECTORY);
        assert(restore >= 0);
        writeFixture(restore, "BuildManifest.plist",
            "<plist version=\"1.0\"><dict><key>BuildIdentities</key><array><dict>"
            "<key>Info</key><dict><key>Variant</key><string>Fixture Variant</string></dict>"
            "<key>Cryptex1,ChipID</key><string>0xff11</string>"
            "<key>Cryptex1,ProductClass</key><string>0xf0</string>"
            "<key>Manifest</key><dict><key>Cryptex1,GenericDmg</key><dict>"
            "<key>Info</key><dict><key>Path</key><string>fixture.dmg</string></dict>"
            "</dict></dict></dict></array></dict></plist>");
        CryptexBundle *bundle = cryptex_bundle_create_with_directory(&directory, 0);
        assert(bundle && directory == -1);

        struct img4_chip_instance chip = {
            .version = 6, .cryptex_chip = 0xff11, .product_class = 0xf0,
        };
        CryptexImage *image = nil;
        assert(cryptex_bundle_copy_cryptex_for_chip(bundle, &chip, "Fixture Variant", &image) == ENOENT && !image);
        writeFixture(restore, "fixture.dmg", "metadata fixture payload");
        assert(cryptex_bundle_copy_cryptex_for_chip(bundle, &chip, "Wrong Variant", &image) == ESRCH && !image);
        assert(cryptex_bundle_copy_cryptex_for_chip(bundle, &chip, "Fixture Variant", &image) == 0 && image);
        struct stat expected, actual;
        assert(fstatat(restore, "fixture.dmg", &expected, 0) == 0);
        assert(fstat(image.imageDescriptor, &actual) == 0);
        assert(expected.st_dev == actual.st_dev && expected.st_ino == actual.st_ino);

        CryptexAttributes *attributes = cryptex_attr_create();
        assert(attributes);
        cryptex_attr_set_authentication(attributes, 1);
        cryptex_attr_set_mount_flags(attributes, 2);
        cryptex_attr_set_personalization_flags(attributes, 3);
        assert(attributes.authentication == 1 && attributes.mountFlags == 2 && attributes.personalizationFlags == 3);

        NSError *error = nil;
        const char *mountPoint = "must be cleared";
        assert(cryptex_mount(image, attributes, &mountPoint, &error) == 0);
        assert(!mountPoint && [error.domain isEqualToString:@"com.apple.security.cryptex"] && error.code == ENOENT);

        writeFixture(restore, "manifest", "unverified descriptor data");
        int descriptor = openat(restore, "manifest", O_RDONLY);
        assert(descriptor >= 0 && lseek(descriptor, 11, SEEK_SET) == 11);
        assert(cryptex_attach_personalized_manifest(image, descriptor) == 0);
        close(descriptor);
        int output = openat(restore, "copied", O_CREAT | O_EXCL | O_RDWR, 0600);
        char bytes[16] = {0};
        assert(output >= 0 && cryptex_fcopy_personalized_manifest(image, output) == 0);
        assert(pread(output, bytes, 15, 0) == 15 && !strcmp(bytes, "descriptor data"));
        close(output);
        close(restore);

        error = nil;
        mountPoint = "must be cleared";
        assert(cryptex_mount(image, attributes, &mountPoint, &error) == 0);
        assert(!mountPoint && [error.domain isEqualToString:@"com.apple.security.cryptex"] && error.code == ENOTSUP);
        assert(cryptex_personalize2(image, attributes) == ENOTSUP);
        error = nil;
        assert(cryptex_unmount(image, attributes, &error) == ENOTSUP && error.code == ENOTSUP);
        puts("PASS Cryptex metadata selection, manifest ownership and mount refusal");
    }
    return 0;
}
