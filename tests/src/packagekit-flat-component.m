// Copyright (C) 2026 Lubos Dolezel
// Package behavior reference: Intel macOS 26.7.3, using generated flat packages.

#import <Foundation/Foundation.h>
#import <PackageKit/PKLeopardPackage.h>
#import <PackageKit/PKPackageInfo.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xar/xar.h>

static BOOL WriteArchive(NSString *path, const char *entryName, const char *contents, BOOL nested)
{
    xar_t archive = xar_open(path.fileSystemRepresentation, WRITE);
    if (!archive)
        return NO;

    xar_file_t parent = nested ? xar_add_folder(archive, NULL, "nested", NULL) : NULL;
    char *buffer = strdup(contents);
    BOOL wrote = buffer && (!nested || parent) &&
        xar_add_frombuffer(archive, parent, entryName, buffer, strlen(contents)) != NULL;
    free(buffer);
    return xar_close(archive) == 0 && wrote;
}

static BOOL MatchesPackage(NSString *path, NSString *identifier, NSString *version)
{
    PKPackage *package = [PKPackage packageWithPath:path];
    if (!identifier)
        return package == nil;

    PKPackageInfo *info = package.packageInfo;
    BOOL validVersion = version ?
        [package.packageVersion isEqualToString:version] && [info.version isEqualToString:version] :
        package.packageVersion == nil && info.version == nil;
    return [package isKindOfClass:[PKLeopardPackage class]] &&
        [info isKindOfClass:[PKPackageInfo class]] &&
        [package.packageIdentifier isEqualToString:identifier] &&
        [info.identifier isEqualToString:identifier] && validVersion;
}

int main(void)
{
    @autoreleasepool {
        char path[] = "/tmp/packagekit-test.XXXXXX";
        if (!mkdtemp(path))
            return 2;
        NSString *directory = [NSString stringWithUTF8String:path];
        const struct {
            __unsafe_unretained NSString *filename;
            const char *entry;
            const char *xml;
            __unsafe_unretained NSString *identifier;
            __unsafe_unretained NSString *version;
            BOOL nested;
        } cases[] = {
            {@"component.pkg", "PackageInfo", "<pkg-info identifier=\"test.component\" version=\"1.2.3\"/>", @"test.component", @"1.2.3", NO},
            {@"no-extension", "PackageInfo", "<pkg-info identifier=\"test.no-version\"/>", @"test.no-version", nil, NO},
            {@"blank.pkg", "PackageInfo", "<pkg-info identifier=\"\" version=\"\"/>", @"", @"", NO},
            {@"no-identifier.pkg", "PackageInfo", "<pkg-info version=\"1\"/>", nil, nil, NO},
            {@"malformed.pkg", "PackageInfo", "<pkg-info identifier=\"test.invalid\">", nil, nil, NO},
            {@"wrong-root.pkg", "PackageInfo", "<other identifier=\"test.invalid\"/>", nil, nil, NO},
            {@"nested.pkg", "PackageInfo", "<pkg-info identifier=\"test.invalid\"/>", nil, nil, YES},
            {@"product.pkg", "Distribution", "<installer-gui-script/>", nil, nil, NO},
        };
        BOOL passed = YES;
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            NSString *file = [directory stringByAppendingPathComponent:cases[i].filename];
            BOOL result = WriteArchive(file, cases[i].entry, cases[i].xml, cases[i].nested) &&
                MatchesPackage(file, cases[i].identifier, cases[i].version);
            printf("%s %s\n", result ? "PASS" : "FAIL", cases[i].filename.UTF8String);
            passed &= result;
        }

        NSString *alias = [directory stringByAppendingPathComponent:@"alias.pkg"];
        NSString *target = [directory stringByAppendingPathComponent:@"component.pkg"];
        BOOL linked = [[NSFileManager defaultManager] createSymbolicLinkAtPath:alias
            withDestinationPath:target error:NULL];
        BOOL opensAlias = linked && MatchesPackage(alias, @"test.component", @"1.2.3");
        printf("%s symlink\n", opensAlias ? "PASS" : "FAIL");
        passed &= opensAlias;

        NSString *missing = [directory stringByAppendingPathComponent:@"missing.pkg"];
        BOOL rejectsMissing = MatchesPackage(missing, nil, nil);
        printf("%s missing path\n", rejectsMissing ? "PASS" : "FAIL");
        passed &= rejectsMissing;

        BOOL nilRaises = NO;
        @try {
            [PKPackage packageWithPath:nil];
        } @catch (NSException *exception) {
            nilRaises = [exception.name isEqualToString:NSInvalidArgumentException];
        }
        printf("%s nil path\n", nilRaises ? "PASS" : "FAIL");
        passed &= nilRaises;
        [[NSFileManager defaultManager] removeItemAtPath:directory error:NULL];
        return passed ? 0 : 1;
    }
}
